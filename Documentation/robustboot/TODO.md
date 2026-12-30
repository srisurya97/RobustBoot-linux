# To do

State: 2026-12-27, tag `v0.7.2-mainline-7.4`. A finished point is deleted here and gets its line in `changelog.txt`; what works then goes into [STATE.md](STATE.md).

## Waiting for a tester
- [ ] A Redmi 4X whose screen stays dark in Ubuntu Touch although everything runs: does it light up with the maker's panel values (0.2)?
- [ ] santoni's two other panels (hx8394f BOE, ili9881c EBBG), and those of ugg, land, prada, riva, rolex: only built.
- [ ] ugg with the display's own driver; ugglite with anything. On both: an adapter with a USB stick, charging when cold and warm, the keys below the screen.

## Not tried yet
- [ ] santoni's infrared LED sends without errors: does a television hear it?
- [ ] A SIM card: signal, messages, calls, mobile data. Calls need a sound path.
- [ ] A headset; connecting Bluetooth devices; charging from nearly empty; battery life.

## Missing
- [ ] The rear camera's focus motor; ugg's front camera (its I2C address) and front torch (two lines at once).
- [ ] Display nodes for land, prada, riva and rolex: their panel values are there, unused.
- [ ] Sound: 24-bit samples are played 47 dB too low. Systems use 16-bit ones until it is repaired.

## Faults, cause not known or not repaired
- [ ] kexec: which of the clock, voltage and supply hand-overs of 0.7.3 are needed besides the graphics unit's; ugg.
- [ ] USB drops off under load now and then, also with other kernels.
- [ ] A kernel with the display's own driver hands a dark display to the next one started by kexec; an old kernel (4.19) then shows nothing.
- [ ] The chip's deepest sleep is not reached after the modem was stopped.
- [ ] "a53mux: RCG did not update its configuration" in the kept log when a kexec leaves 7.4.

## Parked
- [ ] The kernel for Android (GSI) on the `-android` branches: never started on a phone.
