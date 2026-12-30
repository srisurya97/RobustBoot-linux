# Who wrote what

Everything here stands on Linux, by Linus Torvalds and the Linux developers (their list: [CREDITS](../../CREDITS)). Each file and commit names its authors; the larger parts:

| Part | By |
|---|---|
| support for MSM8917, MSM8937, MSM8940 beyond Linux 7.4: display, graphics, sound, sensors, modem, IPA, panels | [msm89x7-mainline](https://github.com/msm89x7-mainline/linux) |
| `msm8940.dtsi`, santoni's, ugg's and ugglite's device trees, the additions to `msm8917.dtsi` (msm89x7-mainline) | Dang Huynh, Barnabas Czeman |
| charger (`qcom-smbchg`), PMIC register helpers | Yassine Oudjana, Alejandro Tafalla, Vladimir Lypak, Barnabas Czeman |
| fuel gauge (`pmi8994_fg`) | Casey Connolly, Joel Selvaraj, Yassine Oudjana, Barnabas Czeman |
| dummy USB extcon | Minecrell |
| `dm-default-key` | Paul Lawrence, Paul Crowley, Eric Biggers (Google) |
| values of panels, voltages, clocks | Xiaomi's and Qualcomm's published kernels, [Mi-Thorium](https://github.com/Mi-Thorium)'s trees |
| `/dev/qseecom`, MSM8940 CPU voltage, deep sleep, f2fs marking, panel checks, further repairs | srisurya (@VSS997), with Claude Code |

Tested by @VSS997 (Redmi 4X) and @adiyat580 (Redmi Note 5A Prime).
