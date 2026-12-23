// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2017 Google, Inc.
 *
 * Android's target for metadata encryption, from the Android common kernel,
 * for blk-crypto as it is since the file systems submit through
 * blk_crypto_submit_bio(): this target does so for what they left alone.
 * Without legacy tables and hardware-wrapped keys.
 */

#include <linux/blk-crypto.h>
#include <linux/device-mapper.h>
#include <linux/hex.h>
#include <linux/module.h>

#define DM_MSG_PREFIX		"default-key"

static const struct dm_default_key_cipher {
	const char *name;
	enum blk_crypto_mode_num mode_num;
	int key_size;
} dm_default_key_ciphers[] = {
	{
		.name = "aes-xts-plain64",
		.mode_num = BLK_ENCRYPTION_MODE_AES_256_XTS,
		.key_size = 64,
	}, {
		.name = "xchacha12,aes-adiantum-plain64",
		.mode_num = BLK_ENCRYPTION_MODE_ADIANTUM,
		.key_size = 32,
	},
};

/**
 * struct default_key_c - private data of a default-key target
 * @dev: the underlying device
 * @start: starting sector of the range of @dev which this target maps
 * @cipher: the encryption algorithm
 * @iv_offset: IVs are generated as if the target were preceded by this many
 *	       512-byte sectors
 * @sector_size: crypto sector size in bytes (usually 4096)
 * @sector_bits: log2(sector_size)
 * @key: the encryption key
 * @key_ready: @key is to be evicted
 * @max_dun: the maximum DUN that may be used
 */
struct default_key_c {
	struct dm_dev *dev;
	sector_t start;
	const struct dm_default_key_cipher *cipher;
	u64 iv_offset;
	unsigned int sector_size;
	unsigned int sector_bits;
	struct blk_crypto_key key;
	bool key_ready;
	u64 max_dun;
};

static const struct dm_default_key_cipher *lookup_cipher(const char *name)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(dm_default_key_ciphers); i++)
		if (!strcmp(name, dm_default_key_ciphers[i].name))
			return &dm_default_key_ciphers[i];
	return NULL;
}

static void default_key_dtr(struct dm_target *ti)
{
	struct default_key_c *dkc = ti->private;

	if (dkc->key_ready)
		blk_crypto_evict_key(dkc->dev->bdev, &dkc->key);
	if (dkc->dev)
		dm_put_device(ti, dkc->dev);
	kfree_sensitive(dkc);
}

static int default_key_ctr_optional(struct dm_target *ti,
				    unsigned int argc, char **argv)
{
	struct default_key_c *dkc = ti->private;
	static const struct dm_arg _args[] = {
		{0, 3, "Invalid number of feature args"},
	};
	struct dm_arg_set as = { .argc = argc, .argv = argv };
	unsigned int opt_params;
	const char *opt_string;
	bool iv_large_sectors = false;
	char dummy;
	int err;

	err = dm_read_arg_group(_args, &as, &opt_params, &ti->error);
	if (err)
		return err;

	while (opt_params--) {
		opt_string = dm_shift_arg(&as);
		if (!opt_string) {
			ti->error = "Not enough feature arguments";
			return -EINVAL;
		}
		if (!strcmp(opt_string, "allow_discards")) {
			ti->num_discard_bios = 1;
		} else if (sscanf(opt_string, "sector_size:%u%c",
				  &dkc->sector_size, &dummy) == 1) {
			if (dkc->sector_size < SECTOR_SIZE ||
			    dkc->sector_size > 4096 ||
			    !is_power_of_2(dkc->sector_size)) {
				ti->error = "Invalid sector_size";
				return -EINVAL;
			}
		} else if (!strcmp(opt_string, "iv_large_sectors")) {
			iv_large_sectors = true;
		} else {
			ti->error = "Invalid feature arguments";
			return -EINVAL;
		}
	}

	/* dm-default-key doesn't implement iv_large_sectors=false. */
	if (dkc->sector_size != SECTOR_SIZE && !iv_large_sectors) {
		ti->error = "iv_large_sectors must be specified";
		return -EINVAL;
	}
	return 0;
}

/*
 * Construct a default-key mapping, dm-crypt's syntax:
 * <cipher> <key> <iv_offset> <dev_path> <start> [<#opt> <opt>...]
 */
static int default_key_ctr(struct dm_target *ti, unsigned int argc, char **argv)
{
	struct default_key_c *dkc;
	u8 raw_key[BLK_CRYPTO_MAX_RAW_KEY_SIZE];
	unsigned long long tmpll;
	unsigned int dun_bytes;
	char dummy;
	int err;

	if (argc < 5) {
		ti->error = "Not enough arguments";
		return -EINVAL;
	}

	dkc = kzalloc(sizeof(*dkc), GFP_KERNEL);
	if (!dkc) {
		ti->error = "Out of memory";
		return -ENOMEM;
	}
	ti->private = dkc;

	err = -EINVAL;
	dkc->cipher = lookup_cipher(argv[0]);
	if (!dkc->cipher) {
		ti->error = "Unsupported cipher";
		goto bad;
	}
	if (strlen(argv[1]) != 2 * dkc->cipher->key_size) {
		ti->error = "Invalid keysize";
		goto bad;
	}
	if (hex2bin(raw_key, argv[1], dkc->cipher->key_size)) {
		ti->error = "Malformed key string";
		goto bad;
	}
	if (sscanf(argv[2], "%llu%c", &dkc->iv_offset, &dummy) != 1) {
		ti->error = "Invalid iv_offset sector";
		goto bad;
	}
	err = dm_get_device(ti, argv[3], dm_table_get_mode(ti->table), &dkc->dev);
	if (err) {
		dkc->dev = NULL;
		ti->error = "Device lookup failed";
		goto bad;
	}
	err = -EINVAL;
	if (sscanf(argv[4], "%llu%c", &tmpll, &dummy) != 1 ||
	    tmpll != (sector_t)tmpll) {
		ti->error = "Invalid start sector";
		goto bad;
	}
	dkc->start = tmpll;

	dkc->sector_size = SECTOR_SIZE;
	if (argc > 5) {
		err = default_key_ctr_optional(ti, argc - 5, &argv[5]);
		if (err)
			goto bad;
	}
	dkc->sector_bits = ilog2(dkc->sector_size);
	if (ti->len & ((dkc->sector_size >> SECTOR_SHIFT) - 1)) {
		ti->error = "Device size is not a multiple of sector_size";
		err = -EINVAL;
		goto bad;
	}

	dkc->max_dun = (dkc->iv_offset + ti->len - 1) >>
		       (dkc->sector_bits - SECTOR_SHIFT);
	dun_bytes = DIV_ROUND_UP(fls64(dkc->max_dun), 8);

	err = blk_crypto_init_key(&dkc->key, raw_key, dkc->cipher->key_size,
				  BLK_CRYPTO_KEY_TYPE_RAW, dkc->cipher->mode_num,
				  dun_bytes, dkc->sector_size,
				  BLK_CRYPTO_CFG_ALLOW_HW);
	if (err) {
		ti->error = "Error initializing blk-crypto key";
		goto bad;
	}
	err = blk_crypto_start_using_key(dkc->dev->bdev, &dkc->key);
	if (err) {
		ti->error = "Error starting to use blk-crypto";
		goto bad;
	}
	dkc->key_ready = true;

	/*
	 * The software fallback turns a write into bios of BIO_MAX_VECS pages
	 * at most, all from one mempool: one per mapped bio, so that a write
	 * never waits for bios that wait behind it.
	 */
	err = dm_set_target_max_io_len(ti, BIO_MAX_VECS << (PAGE_SHIFT - SECTOR_SHIFT));
	if (err)
		goto bad;
	ti->num_flush_bios = 1;
	goto out;

bad:
	default_key_dtr(ti);
out:
	memzero_explicit(raw_key, sizeof(raw_key));
	return err;
}

static int default_key_map(struct dm_target *ti, struct bio *bio)
{
	const struct default_key_c *dkc = ti->private;
	u64 dun[BLK_CRYPTO_DUN_ARRAY_SIZE] = { 0 };
	sector_t sector_in_target;

	bio_set_dev(bio, dkc->dev->bdev);

	/* A device-level request without a sector */
	if (bio_sectors(bio) == 0)
		return DM_MAPIO_REMAPPED;

	sector_in_target = dm_target_offset(ti, bio->bi_iter.bi_sector);
	bio->bi_iter.bi_sector = dkc->start + sector_in_target;

	/*
	 * The contents of an encrypted file have their own key (the file
	 * system has dealt with it), and discards have no data.
	 */
	if (bio_flagged(bio, BIO_SKIP_DEFAULT_KEY) || !bio_has_data(bio))
		return DM_MAPIO_REMAPPED;

	/* Encrypted already, but not marked: a file system that does not know this target */
	if (WARN_ON_ONCE(bio_has_crypt_ctx(bio)))
		return DM_MAPIO_KILL;

	dun[0] = dkc->iv_offset + sector_in_target;	/* 512-byte sectors */
	if (dun[0] & ((dkc->sector_size >> SECTOR_SHIFT) - 1))
		return DM_MAPIO_KILL;
	dun[0] >>= dkc->sector_bits - SECTOR_SHIFT;	/* crypto sectors */
	if (WARN_ON_ONCE(dun[0] > dkc->max_dun))
		return DM_MAPIO_KILL;

	bio_crypt_set_ctx(bio, &dkc->key, dun, GFP_NOIO);
	blk_crypto_submit_bio(bio);
	return DM_MAPIO_SUBMITTED;
}

static void default_key_status(struct dm_target *ti, status_type_t type,
			       unsigned int status_flags, char *result,
			       unsigned int maxlen)
{
	const struct default_key_c *dkc = ti->private;
	unsigned int sz = 0;
	int n;

	if (type != STATUSTYPE_TABLE) {
		result[0] = '\0';
		return;
	}
	/* never the key */
	DMEMIT("%s - %llu %s %llu", dkc->cipher->name, dkc->iv_offset,
	       dkc->dev->name, (unsigned long long)dkc->start);
	n = !!ti->num_discard_bios + (dkc->sector_size != SECTOR_SIZE ? 2 : 0);
	if (n)
		DMEMIT(" %d", n);
	if (ti->num_discard_bios)
		DMEMIT(" allow_discards");
	if (dkc->sector_size != SECTOR_SIZE)
		DMEMIT(" sector_size:%u iv_large_sectors", dkc->sector_size);
}

static int default_key_iterate_devices(struct dm_target *ti,
				       iterate_devices_callout_fn fn, void *data)
{
	const struct default_key_c *dkc = ti->private;

	return fn(ti, dkc->dev, dkc->start, ti->len, data);
}

static void default_key_io_hints(struct dm_target *ti, struct queue_limits *limits)
{
	const struct default_key_c *dkc = ti->private;

	limits->logical_block_size =
		max_t(unsigned int, limits->logical_block_size, dkc->sector_size);
	limits->physical_block_size =
		max_t(unsigned int, limits->physical_block_size, dkc->sector_size);
	limits->io_min = max_t(unsigned int, limits->io_min, dkc->sector_size);
	limits->dma_alignment = limits->logical_block_size - 1;
}

static struct target_type default_key_target = {
	.name			= "default-key",
	.version		= {2, 1, 0},
	.module			= THIS_MODULE,
	.ctr			= default_key_ctr,
	.dtr			= default_key_dtr,
	.map			= default_key_map,
	.status			= default_key_status,
	.iterate_devices	= default_key_iterate_devices,
	.io_hints		= default_key_io_hints,
};
module_dm(default_key);

MODULE_AUTHOR("Paul Lawrence <paullawrence@google.com>");
MODULE_AUTHOR("Paul Crowley <paulcrowley@google.com>");
MODULE_AUTHOR("Eric Biggers <ebiggers@google.com>");
MODULE_DESCRIPTION(DM_NAME " target for encrypting filesystem metadata");
MODULE_LICENSE("GPL");
