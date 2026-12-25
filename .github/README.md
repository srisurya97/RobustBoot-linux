# RobustBoot-linux

Linux 7.4 for phones with Qualcomm's MSM8917, MSM8937 and MSM8940, first of all the Xiaomi Redmi 4X (santoni). It is the kernel
of [RobustBoot](https://github.com/srisurya97/RobustBoot), and the ground for whole systems on these phones.

It is Linus's v7.4, the work of [msm89x7-mainline](https://github.com/msm89x7-mainline/linux), and our changes on top.
Linux's own introduction is in [README](../README).

| Phone | State |
|---|---|
| Xiaomi Redmi 4X (santoni) | developed and tried on one phone |
| Xiaomi Redmi Note 5A Prime / Y1 (ugg) | in RobustBoot's image; the touch repair and the display drivers are not tried on the phone yet |

## Git flow
`<ver>` is the Linux version, 7.4 today.

```
robustboot-mainline-<ver> ──┬──► robustboot-mainline ──► tag
                            │
                            └──► robustboot-mainline-<ver>-android ──► robustboot-mainline-android
```

| Branch | For | Gets merges from |
|---|---|---|
| `robustboot-mainline-<ver>` | the daily work | nothing, commits go here |
| `robustboot-mainline` | tested; RobustBoot is released from it | `robustboot-mainline-<ver>` |
| `robustboot-mainline-<ver>-android` | the same kernel, and what only Android (GSI) needs | `robustboot-mainline-<ver>` |
| `robustboot-mainline-android` | the tested kernel for Android | `robustboot-mainline-<ver>-android` |
| `msm89x7/7.1.3` | the original project's, stays as it is | nothing |

1. Merges go in the direction of the arrows, never back. `robustboot-mainline` never goes into an Android branch directly.
2. A change is made once, where its arrow begins: on `robustboot-mainline-<ver>`; what only Android needs on
   `robustboot-mainline-<ver>-android`.
3. Merge with `--no-ff`; fetch the target branch first.
4. A main branch gets only what was built and tried on a phone.
5. Tags name the exact source of a released RobustBoot image (`v0.6.2-mainline-7.4`) and never move.
6. Any other branch is a short trial and is deleted once merged.

```sh
# tested work into the main branch
git switch robustboot-mainline && git pull --ff-only
git merge --no-ff robustboot-mainline-7.4 && git push

# the same work into the kernel for Android
git switch robustboot-mainline-7.4-android && git pull --ff-only
git merge --no-ff robustboot-mainline-7.4 && git push
git switch robustboot-mainline-android && git pull --ff-only
git merge --no-ff robustboot-mainline-7.4-android && git push
```

**A new Linux version:** `robustboot-mainline-<new>` from the last version's branch, and Linus's tag `v<new>` merged into it. Then
`robustboot-mainline-<new>-android` from the last Android version branch, and `robustboot-mainline-<new>` merged into it.

RobustBoot names the commit it is built with (`MAINLINE_REV` in its `source.env`): change it there after a change here.

## Configurations
| Kernel for | Configuration | Where |
|---|---|---|
| a whole system on santoni | `santoni_defconfig` + `pmos.config` + `santoni.config` | `arch/arm64/configs/`; to try it: [tools/testing/santoni](../tools/testing/santoni/README.md) |
| Android on it | the same + `android-santoni.config` | only on the Android branches; never started on a phone yet |
| RobustBoot | its own, small | in the [RobustBoot](https://github.com/srisurya97/RobustBoot) repository |

The state of every part of the phone is in RobustBoot's
[work list](https://github.com/srisurya97/RobustBoot/blob/main/docs/kernel/WORK-LIST.md).
