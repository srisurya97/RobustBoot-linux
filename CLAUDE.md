# For Claude

A Linux 7.4 for a few Xiaomi phones. Read [Documentation/robustboot/README.md](Documentation/robustboot/README.md) (which document is for what), then
[WORKFLOW.md](Documentation/robustboot/WORKFLOW.md) before changing anything and [TODO.md](Documentation/robustboot/TODO.md) for what is pending. Linux's own [AGENTS.md](AGENTS.md) holds for how code is written.

- Commit on `robustboot-mainline-7.4`; merges only along WORKFLOW.md's arrows. No new branch names. Tags and publishing only when the owner says so.
- An untried kernel is started with `fastboot boot`, never flashed. Always name the phone with `-s <serial>`; ask before restarting it.
- Never read `/sys/kernel/debug/gpio`, `pinctrl/*/pinmux-pins`, or registers of a block whose clock is off.
- Look for existing work first; compare with the maker's values; one change at a time; write cause and proof into the commit.
- Public repository: no serial numbers, addresses, logs, firmware.
