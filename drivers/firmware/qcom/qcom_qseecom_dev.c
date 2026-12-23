// SPDX-License-Identifier: GPL-2.0-only
/*
 * /dev/qseecom and /dev/ion for the user space of Android vendors (qseecomd,
 * libQSEEComAPI): only what loading no app, talking to one that is loaded
 * already (Keymaster, by the bootloader) and serving listeners needs.
 *
 * The calls and their order follow Qualcomm's Android 4.19 driver
 * (drivers/misc/qseecom.c, The Linux Foundation). RobustBoot, 2026.
 *
 * Not here: loading and unloading apps, commands with buffers inside
 * buffers, storage keys, 32-bit programs.
 */

#include <linux/anon_inodes.h>
#include <linux/clk.h>
#include <linux/dma-mapping.h>
#include <linux/file.h>
#include <linux/firmware/qcom/qcom_scm.h>
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/mm.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/wait.h>

#include "qcom_scm.h"

#define APP_NAME_LEN		64
#define MAX_FDS			4

/* results of a call (first return value) and the type of its data (second) */
#define RES_SUCCESS		0
#define RES_INCOMPLETE		1	/* a listener has to do something first */
#define RES_FAILURE		0xffffffff
#define TYPE_APP_ID		0xee01

#define OWNER_SIP		2
#define OWNER_TZ_APPS		48
#define OWNER_QSEE_OS		50
#define SVC_APP_MGR		1
#define SVC_LISTENER		2
#define SVC_INFO		6

#define FEATURE_WHITELIST	15
#define QSEOS_VERSION		0x14	/* what the 4.19 driver tells its users */

struct sg_info {			/* one per MAX_FDS; all zero here */
	u32 index_and_flags;
	u32 size_or_count;
};

/* ---- user space interface (uapi/linux/qseecom.h, 64-bit) ---- */
struct u_register_listener {
	u32 listener_id;
	s32 fd;
	u64 virt;
	u32 size;
};

struct u_send_cmd {
	u64 req;
	u32 req_len;
	u64 resp;
	u32 resp_len;
};

struct u_mem_param {
	s32 fd;
	u64 virt;
	u32 len;
};

struct u_app_query {
	char name[APP_NAME_LEN];
	u32 app_id;
	u32 app_arch;
};

#define QS_REGISTER_LISTENER	_IOWR(0x97, 1, struct u_register_listener)
#define QS_UNREGISTER_LISTENER	_IO(0x97, 2)
#define QS_SEND_CMD		_IOWR(0x97, 3, struct u_send_cmd)
#define QS_RECEIVE_REQ		_IO(0x97, 5)
#define QS_SEND_RESP		_IO(0x97, 6)
#define QS_SET_MEM_PARAM	_IOWR(0x97, 8, struct u_mem_param)
#define QS_GET_VERSION		_IOWR(0x97, 10, u32)
#define QS_PERF_ENABLE		_IO(0x97, 11)
#define QS_PERF_DISABLE		_IO(0x97, 12)
#define QS_APP_LOADED_QUERY	_IOWR(0x97, 15, struct u_app_query)
#define QS_SET_BUS_SCALING	_IOWR(0x97, 23, int)

struct u_ion_alloc {
	u64 len;
	u32 heap_mask;
	u32 flags;
	u32 fd;
	u32 unused;
};

#define ION_ALLOC		_IOWR('I', 0, struct u_ion_alloc)
#define ION_QSECOM_HEAPS	(BIT(27) | BIT(19))

/* ---- shared memory: physically contiguous, uncached, below 4 GiB ---- */
struct shared_buf {
	void *virt;
	dma_addr_t phys;
	size_t size;
};

static struct device *qs_dev;

static int buf_release(struct inode *inode, struct file *file)
{
	struct shared_buf *b = file->private_data;

	dma_free_coherent(qs_dev, b->size, b->virt, b->phys);
	kfree(b);
	return 0;
}

static int buf_mmap(struct file *file, struct vm_area_struct *vma)
{
	struct shared_buf *b = file->private_data;

	return dma_mmap_coherent(qs_dev, vma, b->virt, b->phys, b->size);
}

static long buf_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	/* DMA_BUF_IOCTL_SYNC: nothing to do for uncached memory */
	return _IOC_TYPE(cmd) == 'b' && _IOC_NR(cmd) == 0 ? 0 : -ENOTTY;
}

static const struct file_operations buf_fops = {
	.owner = THIS_MODULE,
	.release = buf_release,
	.mmap = buf_mmap,
	.unlocked_ioctl = buf_ioctl,
};

static long ion_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	struct u_ion_alloc a;
	struct shared_buf *b;
	int fd;

	/* any other command, the old ION_IOC_FREE above all: that is how libion tells the new interface */
	if (cmd != ION_ALLOC)
		return -ENOTTY;
	if (copy_from_user(&a, (void __user *)arg, sizeof(a)))
		return -EFAULT;
	if (!(a.heap_mask & ION_QSECOM_HEAPS))
		return -ENODEV;
	if (!a.len || a.len > SZ_8M)
		return -EINVAL;

	b = kzalloc(sizeof(*b), GFP_KERNEL);
	if (!b)
		return -ENOMEM;
	b->size = PAGE_ALIGN(a.len);
	b->virt = dma_alloc_coherent(qs_dev, b->size, &b->phys, GFP_KERNEL);
	if (!b->virt) {
		kfree(b);
		return -ENOMEM;
	}
	fd = anon_inode_getfd("qseecom-buf", &buf_fops, b, O_RDWR | O_CLOEXEC);
	if (fd < 0) {
		dma_free_coherent(qs_dev, b->size, b->virt, b->phys);
		kfree(b);
		return fd;
	}
	a.fd = fd;
	return copy_to_user((void __user *)arg, &a, sizeof(a)) ? -EFAULT : 0;
}

/* The buffer behind @fd, its file held; NULL when it is none of ours */
static struct file *buf_get(int fd)
{
	struct file *f = fget(fd);

	if (f && f->f_op != &buf_fops) {
		fput(f);
		f = NULL;
	}
	return f;
}

/* ---- TrustZone ---- */
struct listener {
	struct list_head node;
	u32 id;
	struct file *buf;
	bool request;		/* TrustZone asked something */
	bool answered;
	bool gone;		/* its program ended */
	int users;		/* a call waits for its answer, a thread for a request */
};

struct client {
	struct mutex lock;	/* one command at a time on one file */
	struct listener *listener;
	struct file *buf;
	u64 user_virt;
	size_t buf_len;
	u32 app_id;
};

static DEFINE_MUTEX(call_lock);		/* a command with all its listener rounds */
static DEFINE_MUTEX(listeners_lock);
static LIST_HEAD(listeners);
static DECLARE_WAIT_QUEUE_HEAD(request_wq);
static DECLARE_WAIT_QUEUE_HEAD(answer_wq);
static bool whitelist;
static struct sg_info *no_sg;		/* the table of buffers inside buffers: none */
static dma_addr_t no_sg_phys;
static struct clk_bulk_data *clks;
static int nclks;

static int tz_call(u32 owner, u32 svc, u32 cmd, u32 arginfo, const u64 *args,
		   u32 res[3])
{
	return qcom_scm_qseecom_raw(owner, svc, cmd, arginfo, args, res);
}

static struct listener *find_listener(u32 id)
{
	struct listener *l;

	lockdep_assert_held(&listeners_lock);
	list_for_each_entry(l, &listeners, node)
		if (l->id == id)
			return l;
	return NULL;
}

/* TrustZone stopped a command until a listener has done its part: until it is done, one round after the other */
static int serve_listeners(u32 res[3])
{
	int err = 0, ret;

	while (res[0] == RES_INCOMPLETE) {
		struct listener *l;
		u32 id = res[2];
		bool ok = false;

		mutex_lock(&listeners_lock);
		l = find_listener(id);
		if (l && !l->gone) {
			l->users++;
			l->answered = false;
			l->request = true;
			wake_up_all(&request_wq);
			mutex_unlock(&listeners_lock);
			/* not to be interrupted: TrustZone holds the command open */
			wait_event(answer_wq, READ_ONCE(l->answered) || READ_ONCE(l->gone));
			mutex_lock(&listeners_lock);
			ok = l->answered;
			l->request = false;
			l->users--;
			wake_up_all(&answer_wq);
		}
		mutex_unlock(&listeners_lock);
		if (!ok) {
			dev_err(qs_dev, "no listener %#x to answer TrustZone\n", id);
			err = -ENODEV;
		}

		if (whitelist) {
			u64 args[] = { id, ok ? RES_SUCCESS : RES_FAILURE, no_sg_phys,
				       MAX_FDS * sizeof(*no_sg) };

			ret = tz_call(OWNER_QSEE_OS, SVC_LISTENER, 5,
				      QCOM_SCM_ARGS(4, QCOM_SCM_VAL, QCOM_SCM_VAL,
						    QCOM_SCM_RW, QCOM_SCM_VAL), args, res);
		} else {
			u64 args[] = { id, ok ? RES_SUCCESS : RES_FAILURE };

			ret = tz_call(OWNER_QSEE_OS, SVC_LISTENER, 3,
				      QCOM_SCM_ARGS(2), args, res);
		}
		if (ret)
			return ret;
	}
	if (err)
		return err;
	return res[0] == RES_SUCCESS ? 0 : -EINVAL;
}

static int send_cmd(struct client *c, struct u_send_cmd __user *arg)
{
	struct shared_buf *b;
	struct u_send_cmd r;
	u64 req, resp;
	u32 res[3];
	int ret;

	if (copy_from_user(&r, arg, sizeof(r)))
		return -EFAULT;
	if (!c->buf || !c->app_id)
		return -EINVAL;
	b = c->buf->private_data;
	if (!r.req_len || r.req < c->user_virt || r.resp < c->user_virt)
		return -EINVAL;
	req = r.req - c->user_virt;
	resp = r.resp - c->user_virt;
	if (req >= c->buf_len || r.req_len > c->buf_len - req ||
	    resp >= c->buf_len || r.resp_len > c->buf_len - resp)
		return -EINVAL;

	mutex_lock(&call_lock);
	if (whitelist) {
		u64 args[] = { c->app_id, b->phys + req, r.req_len, b->phys + resp,
			       r.resp_len, no_sg_phys, MAX_FDS * sizeof(*no_sg) };

		ret = tz_call(OWNER_TZ_APPS, 0, 6,
			      QCOM_SCM_ARGS(7, QCOM_SCM_VAL, QCOM_SCM_RW, QCOM_SCM_VAL,
					    QCOM_SCM_RW, QCOM_SCM_VAL, QCOM_SCM_RW,
					    QCOM_SCM_VAL), args, res);
	} else {
		u64 args[] = { c->app_id, b->phys + req, r.req_len, b->phys + resp,
			       r.resp_len };

		ret = tz_call(OWNER_TZ_APPS, 0, 1,
			      QCOM_SCM_ARGS(5, QCOM_SCM_VAL, QCOM_SCM_RW, QCOM_SCM_VAL,
					    QCOM_SCM_RW, QCOM_SCM_VAL), args, res);
	}
	if (!ret) {
		if (res[0] == RES_INCOMPLETE)
			ret = serve_listeners(res);
		else if (res[0] != RES_SUCCESS)
			ret = -EINVAL;
	}
	mutex_unlock(&call_lock);
	if (ret)
		dev_err(qs_dev, "command to app %u failed: %d (result %#x)\n",
			c->app_id, ret, res[0]);
	return ret;
}

static int app_query(struct client *c, struct u_app_query __user *arg)
{
	struct u_app_query q;
	dma_addr_t phys;
	u32 res[3];
	u64 args[2];
	char *name;
	int ret;

	if (copy_from_user(&q, arg, sizeof(q)))
		return -EFAULT;
	q.name[APP_NAME_LEN - 1] = 0;
	name = dma_alloc_coherent(qs_dev, PAGE_SIZE, &phys, GFP_KERNEL);
	if (!name)
		return -ENOMEM;
	strscpy(name, q.name, APP_NAME_LEN);
	args[0] = phys;
	args[1] = strlen(q.name);
	mutex_lock(&call_lock);
	ret = tz_call(OWNER_QSEE_OS, SVC_APP_MGR, 3,
		      QCOM_SCM_ARGS(2, QCOM_SCM_RW, QCOM_SCM_VAL), args, res);
	mutex_unlock(&call_lock);
	dma_free_coherent(qs_dev, PAGE_SIZE, name, phys);
	if (ret)
		return ret;
	if (res[0] == RES_FAILURE)
		return 0;			/* not loaded */
	if (res[1] != TYPE_APP_ID)
		return -ENODEV;
	c->app_id = res[2];
	q.app_id = res[2];
	q.app_arch = 0;
	dev_info(qs_dev, "app %s is loaded (%u)\n", q.name, q.app_id);
	return copy_to_user(arg, &q, sizeof(q)) ? -EFAULT : -EEXIST;
}

static int register_listener(struct client *c, struct u_register_listener __user *arg)
{
	struct u_register_listener r;
	struct shared_buf *b;
	struct listener *l;
	u32 res[3];
	int ret;

	if (copy_from_user(&r, arg, sizeof(r)))
		return -EFAULT;
	if (c->listener)
		return -EINVAL;
	l = kzalloc(sizeof(*l), GFP_KERNEL);
	if (!l)
		return -ENOMEM;
	l->id = r.listener_id;
	l->buf = buf_get(r.fd);
	if (!l->buf) {
		ret = -EINVAL;
		goto err;
	}
	b = l->buf->private_data;

	mutex_lock(&call_lock);
	mutex_lock(&listeners_lock);
	ret = find_listener(l->id) ? -EBUSY : 0;
	mutex_unlock(&listeners_lock);
	if (!ret) {
		u64 args[] = { l->id, b->phys, b->size };
		u32 info = QCOM_SCM_ARGS(3, QCOM_SCM_VAL, QCOM_SCM_RW, QCOM_SCM_VAL);

		ret = tz_call(OWNER_QSEE_OS, SVC_LISTENER, 6, info, args, res);
		/* a TrustZone without smcinvoke says "error" (-1), not "not supported" (-4) */
		if (ret == -EIO || ret == -EOPNOTSUPP)
			ret = tz_call(OWNER_QSEE_OS, SVC_LISTENER, 1, info, args, res);
		if (!ret && res[0] != RES_SUCCESS)
			ret = -EPERM;
	}
	if (!ret) {
		mutex_lock(&listeners_lock);
		list_add_tail(&l->node, &listeners);
		c->listener = l;
		mutex_unlock(&listeners_lock);
	}
	mutex_unlock(&call_lock);
	if (!ret)
		return 0;
	dev_err(qs_dev, "listener %#x not registered: %d\n", l->id, ret);
	fput(l->buf);
err:
	kfree(l);
	return ret;
}

static int unregister_listener(struct client *c)
{
	struct listener *l = c->listener;
	u32 res[3];
	u64 args[1];
	int ret;

	if (!l)
		return -ENODATA;
	/* a call that waits for it gives up first: call_lock is free then */
	mutex_lock(&listeners_lock);
	l->gone = true;
	wake_up_all(&answer_wq);
	wake_up_all(&request_wq);
	mutex_unlock(&listeners_lock);

	mutex_lock(&call_lock);
	args[0] = l->id;
	ret = tz_call(OWNER_QSEE_OS, SVC_LISTENER, 2, QCOM_SCM_ARGS(1), args, res);
	if (!ret && res[0] != RES_SUCCESS)
		ret = -EPERM;
	mutex_lock(&listeners_lock);
	list_del(&l->node);
	c->listener = NULL;
	mutex_unlock(&listeners_lock);
	mutex_unlock(&call_lock);
	wait_event(answer_wq, !READ_ONCE(l->users));
	if (ret)	/* TrustZone may still write to its buffer: never given back */
		dev_err(qs_dev, "listener %#x not unregistered: %d\n", l->id, ret);
	else
		fput(l->buf);
	kfree(l);
	return ret;
}

static int receive_req(struct client *c)
{
	struct listener *l;
	int ret;

	mutex_lock(&listeners_lock);
	l = c->listener;
	if (l)
		l->users++;
	mutex_unlock(&listeners_lock);
	if (!l)
		return -ENODATA;
	ret = wait_event_interruptible(request_wq, READ_ONCE(l->request) || READ_ONCE(l->gone));
	mutex_lock(&listeners_lock);
	if (l->gone)
		ret = -ENODEV;
	else if (!ret)
		l->request = false;
	l->users--;
	wake_up_all(&answer_wq);
	mutex_unlock(&listeners_lock);
	return ret;
}

static int send_resp(struct client *c)
{
	int ret = -ENODATA;

	mutex_lock(&listeners_lock);
	if (c->listener) {
		c->listener->answered = true;
		wake_up_all(&answer_wq);
		ret = 0;
	}
	mutex_unlock(&listeners_lock);
	return ret;
}

static int set_mem(struct client *c, struct u_mem_param __user *arg)
{
	struct u_mem_param m;
	struct file *f;

	if (copy_from_user(&m, arg, sizeof(m)))
		return -EFAULT;
	if (!m.virt || !m.len)
		return -EINVAL;
	f = buf_get(m.fd);
	if (!f)
		return -EINVAL;
	if (m.len > ((struct shared_buf *)f->private_data)->size) {
		fput(f);
		return -EINVAL;
	}
	if (c->buf)
		fput(c->buf);
	c->buf = f;
	c->user_virt = m.virt;
	c->buf_len = m.len;
	return 0;
}

static long qs_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	struct client *c = file->private_data;
	void __user *p = (void __user *)arg;
	long ret;

	/* these wait, or end a wait: without the lock */
	if (cmd == QS_RECEIVE_REQ)
		return receive_req(c);
	if (cmd == QS_SEND_RESP)
		return send_resp(c);

	mutex_lock(&c->lock);
	switch (cmd) {
	case QS_GET_VERSION:
		ret = put_user(QSEOS_VERSION, (u32 __user *)p);
		break;
	case QS_APP_LOADED_QUERY:
		ret = app_query(c, p);
		break;
	case QS_SET_MEM_PARAM:
		ret = set_mem(c, p);
		break;
	case QS_SEND_CMD:
		ret = send_cmd(c, p);
		break;
	case QS_REGISTER_LISTENER:
		ret = register_listener(c, p);
		break;
	case QS_UNREGISTER_LISTENER:
		ret = unregister_listener(c);
		break;
	case QS_SET_BUS_SCALING:	/* the clocks are on as long as the device is open */
	case QS_PERF_ENABLE:
	case QS_PERF_DISABLE:
		ret = 0;
		break;
	default:
		dev_warn(qs_dev, "%s: command %u is not supported\n", current->comm, _IOC_NR(cmd));
		ret = -EINVAL;
	}
	mutex_unlock(&c->lock);
	return ret;
}

static int qs_open(struct inode *inode, struct file *file)
{
	struct client *c = kzalloc(sizeof(*c), GFP_KERNEL);
	int ret;

	if (!c)
		return -ENOMEM;
	/* TrustZone's secure storage uses the crypto engine */
	ret = clk_bulk_prepare_enable(nclks, clks);
	if (ret) {
		kfree(c);
		return ret;
	}
	mutex_init(&c->lock);
	file->private_data = c;
	return 0;
}

static int qs_release(struct inode *inode, struct file *file)
{
	struct client *c = file->private_data;

	if (c->listener)
		unregister_listener(c);
	/* the app stays loaded: it was there before us, and some cannot be loaded twice */
	if (c->buf)
		fput(c->buf);
	clk_bulk_disable_unprepare(nclks, clks);
	kfree(c);
	return 0;
}

static const struct file_operations qs_fops = {
	.owner = THIS_MODULE,
	.open = qs_open,
	.release = qs_release,
	.unlocked_ioctl = qs_ioctl,
};

static const struct file_operations ion_fops = {
	.owner = THIS_MODULE,
	.unlocked_ioctl = ion_ioctl,
};

static struct miscdevice qs_misc = {
	.minor = MISC_DYNAMIC_MINOR, .name = "qseecom", .fops = &qs_fops, .mode = 0600,
};

static struct miscdevice ion_misc = {
	.minor = MISC_DYNAMIC_MINOR, .name = "ion", .fops = &ion_fops, .mode = 0600,
};

static int qs_probe(struct platform_device *pdev)
{
	u64 feature = FEATURE_WHITELIST;
	u32 res[3];
	int ret;

	if (!qcom_scm_is_available())
		return -EPROBE_DEFER;
	qs_dev = &pdev->dev;
	ret = dma_set_mask_and_coherent(qs_dev, DMA_BIT_MASK(32));
	if (ret)
		return ret;
	nclks = devm_clk_bulk_get_all(qs_dev, &clks);
	if (nclks < 0)
		return nclks;
	no_sg = dmam_alloc_coherent(qs_dev, PAGE_SIZE, &no_sg_phys, GFP_KERNEL);
	if (!no_sg)
		return -ENOMEM;

	ret = tz_call(OWNER_SIP, SVC_INFO, 3, QCOM_SCM_ARGS(1), &feature, res);
	whitelist = !ret && res[0] >= (1 << 22);
	dev_info(qs_dev, "%d clocks, whitelist %s (%d, %#x)\n", nclks,
		 whitelist ? "yes" : "no", ret, res[0]);

	ret = misc_register(&qs_misc);
	if (ret)
		return ret;
	ret = misc_register(&ion_misc);
	if (ret)
		misc_deregister(&qs_misc);
	return ret;
}

static const struct of_device_id qs_match[] = {
	{ .compatible = "robustboot,qseecom" },
	{ }
};

static struct platform_driver qs_driver = {
	.probe = qs_probe,
	.driver = {
		.name = "qseecom-dev",
		.of_match_table = qs_match,
		.suppress_bind_attrs = true,
	},
};
builtin_platform_driver(qs_driver);
