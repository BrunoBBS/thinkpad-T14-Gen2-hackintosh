# ThinkPad T14 Gen 2 (Intel) Hackintosh
Hackintosh for the Lenovo ThinkPad T14 Gen 2 (Intel, i7-1185G7, Iris Xe) with OpenCore 1.0.6


# macOS 15 Sequoia (15.8.3) with graphics acceleration!

> **Every tweak is explained in [docs/TWEAKS.md](docs/TWEAKS.md)**: BIOS settings, kexts, ACPI patches, the hibernation
> fix, the 4K 120 Hz patch, and the few changes made inside macOS.

> **Before booting:** the serial number, board serial (MLB), UUID and ROM in `EFI/OC/config.plist` are blank.
> Generate your own with `macserial -m MacBookPro16,2` ([how](docs/TWEAKS.md#2-before-the-first-boot-smbios)).

## Hardware
- CPU: Intel Core i7-1185G7 (Tiger Lake-U), spoofed as Ice Lake
- iGPU: Intel Iris Xe 96 EU (`8086:9A49`), accelerated by [WhateverXe](https://github.com/b00t0x/WhateverXe)
- dGPU: NVIDIA MX450, turned off (no macOS driver)
- Display: 14" 1920×1080
- SMBIOS: MacBookPro16,2

## What works
- Graphics acceleration (Metal, hardware video decode) with WhateverXe 0.8.7 + WhateverXe Graphics 0.4.6
- Internal display, brightness and brightness keys
- HiDPI scaling on the internal display, including 125% ([display override](extras/hidpi/))
- External display over USB-C (DP Alt mode), **up to 4K 120 Hz** with my [HBR3 patch](#4k-120-hz-over-usb-c-hbr3-patch)
  (stock WhateverXe stops at 4K 60 Hz)
- Audio: speakers and headphones (ALC257, layout 97)
- **Internal microphone** (digital mics on the Intel Smart Sound DSP, with [IntelSSTDMIC](https://github.com/qqaoshi888/IntelSSTDMIC))
- Headset microphone on the combo jack (shows up as "Line In")
- **Native Wi-Fi** (Intel AX201) with the normal macOS Wi-Fi menu, using [ForbiddenItlwm](https://github.com/retropineaple/ForbiddenItlwm)
- Bluetooth (Intel AX201): pairing and audio, including AAC headphones with volume control.
  Clone AirPods (they report Apple's IDs) play at full volume: they ignore macOS's volume commands, as on a real Mac.
- Ethernet (Intel I219)
- Webcam (detected by macOS)
- Keyboard, including the Brazilian ABNT2 `/ ?` key remap
- TrackPoint and Synaptics trackpad with gestures
- All USB ports (custom USB map), USB-C data
- Battery and percentage
- CPU power management (Ice Lake spoof + CPUFriend)
- MX450 turned off, also after waking from sleep (idle package power about 1.3 W)
- Sleep (S3) and lid wake
- **Hibernation**, plus sleep → hibernate after 1 hour
  (needed a [boot.efi patch](docs/TWEAKS.md#9-hibernation); see the docs)
- Caps Lock without macOS's built-in delay ([login item](extras/launchagents/))
- Clean boot: no OpenCore text over the Lenovo logo (RELEASE build, no logging)

## What doesn't work
- HDMI/DisplayPort audio to the external monitor: the Intel display-audio codec never answers on Tiger Lake
  (open WhateverXe issues [#124](https://github.com/b00t0x/WhateverXe/issues/124) and
  [#181](https://github.com/b00t0x/WhateverXe/issues/181))
- Fingerprint reader (Touch ID needs Apple's Secure Enclave)
- Thunderbolt devices: macOS finds no Thunderbolt hardware. USB-C video and USB still work.
- Occasional GPU hang: the screen stutters, then freezes, and macOS may panic. It's a known WhateverXe issue on this GPU
  ([#126](https://github.com/b00t0x/WhateverXe/issues/126), [#166](https://github.com/b00t0x/WhateverXe/issues/166))
- Short, light trackpad taps sometimes need a slightly longer touch
- Resuming from hibernation can show one or two brief green/purple noise frames (cosmetic)
- USB-C display reconnect can be unreliable (known WhateverXe limit)

## Not tested yet
- AirDrop / Handoff (needs `BTLEAdvFixup` + `-btleadv` with ForbiddenItlwm, not set up)
- iMessage / FaceTime
- DRM streaming in Safari / Apple TV

## 4K 120 Hz over USB-C (HBR3 patch)
On Tiger Lake, WhateverXe's USB-C (Type-C PHY) code only allowed the three slower DisplayPort link rates. When the
monitor asked for the fastest one, HBR3, link training failed and the driver fell back to HBR2, which only carries
enough bandwidth for 4K at 60 Hz. The patch allows HBR3 with the same signal table as HBR2, as Linux does.

- Patch: [extras/whateverxe-hbr3/](extras/whateverxe-hbr3/)
- Fork with the change: [BrunoBBS/WhateverXe, branch `tgl-typec-hbr3`](https://github.com/BrunoBBS/WhateverXe/tree/tgl-typec-hbr3)
- Upstream issue: [b00t0x/WhateverXe#289](https://github.com/b00t0x/WhateverXe/issues/289)

The `WhateverXe.kext` in this EFI is already the patched 0.8.7 build. Details in
[docs/TWEAKS.md](docs/TWEAKS.md#5-external-display-4k-120-hz-over-usb-c-hbr3-patch).

## Repository layout
| Path | What |
|---|---|
| `EFI/` | OpenCore 1.0.6 RELEASE EFI folder (serials removed) |
| `docs/TWEAKS.md` | Every tweak, and why |
| `ACPI-sources/` | Source (`.dsl`) of the custom SSDTs |
| `extras/hidpi/` | HiDPI display override for the 14" 1080p panel |
| `extras/launchagents/` | Caps Lock delay removal (login item) |
| `extras/whateverxe-hbr3/` | WhateverXe HBR3 patch |
