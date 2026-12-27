# Workflow

`<ver>` is the Linux version, 7.4 today.

```
robustboot-mainline-<ver> ──┬──► robustboot-mainline ──► tag
                            │
                            └──► robustboot-mainline-<ver>-android ──► robustboot-mainline-android      (parked)
```

| Branch | For | Gets merges from |
|---|---|---|
| `robustboot-mainline-<ver>` | **every change is committed here** | nothing |
| `robustboot-mainline` | **the main branch**: tested; RobustBoot is released from it | `robustboot-mainline-<ver>` |
| `robustboot-mainline-<ver>-android` | the same kernel, and what only Android (GSI) needs | `robustboot-mainline-<ver>` |
| `robustboot-mainline-android` | the tested kernel for Android | `robustboot-mainline-<ver>-android` |
| `msm89x7/7.1.3` | the original project's, stays as it is | nothing |

1. Merges go in the direction of the arrows, never back, with `--no-ff`; fetch the target first. `robustboot-mainline` never goes into an Android branch directly.
2. A change is made once, where its arrow begins.
3. The main branch gets only what was built and tried on a phone; documents may go there at once.
4. Tags never move. No new branch names; a short trial is deleted once merged.
5. Commits are written as Linux does: `subsystem: driver: what changes`, then why, and on which phone it was tried. Authors of taken code are kept.
6. `changelog.txt` gets a line with each change a user or developer notices.

## A change
```sh
git switch robustboot-mainline-7.4 && git pull --ff-only
#   change it; build and try it: BRINGUP.md
git commit && git push
```
Then tell the projects that use it:

| Project | Where |
|---|---|
| RobustBoot | `MAINLINE_REV` in `families/xiaomi/mi8937/kernel-mainline/source.env`; its image build refuses any other commit |
| RobustOS-UbuntuTouch | build its zip with the new kernel folder; the release notes name the commit |

## Merge and tag
```sh
git switch robustboot-mainline && git pull --ff-only
git merge --no-ff robustboot-mainline-7.4 && git push
git tag -a v<RobustBoot's version>-mainline-7.4 -m "Kernel of RobustBoot <version>" && git push origin v<version>-mainline-7.4
git switch robustboot-mainline-7.4
```
A tag here names the source of a released RobustBoot image and is made together with RobustBoot's. There are no releases of files in this repository.

## A new Linux version
1. `robustboot-mainline-<new>` from the last version's branch, and Linus's tag `v<new>` merged into it.
2. Conflicts first in what is not ours: take Linux's way, drop our patch when Linux has the same.
3. Read again every place in f2fs and fscrypt that builds a bio (dm-default-key), and test with RobustBoot's `tools/device/fs-crypt-test`.
4. Build both configurations; try RobustBoot's kernel first, then the whole phone's.
