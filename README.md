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
- **Native Wi-Fi** (Intel AX201) with the normal macOS Wi-Fi menu, using [ForbiddenItlwm](https://github.com/retropineaple/ForbiddenItlwm),
  with **Wi-Fi power save** from my [patch](#wi-fi-power-save-forbiddenitlwm-patch)
- Bluetooth (Intel AX201): pairing and audio, including AAC headphones with volume control.
  Clone AirPods (they report Apple's IDs) play at full volume: they ignore macOS's volume commands, as on a real Mac.
- Ethernet (Intel I219)
- Webcam (detected by macOS)
- Keyboard, including the Brazilian ABNT2 `/ ?` key remap
- TrackPoint and Synaptics trackpad with gestures
- All USB ports (custom USB map), USB-C data
- Battery and percentage
- CPU power management (Ice Lake spoof + CPUFriend)
- MX450 turned off, also after waking from sleep (idle package power about 1.0–1.3 W; whole laptop about 2.9 W idle
  on battery with the screen off)
- Sleep (S3) and lid wake
- **Hibernation**, plus sleep → hibernate after 1 hour on battery (stays in S3 on the charger)
  (needed a [boot.efi patch](docs/TWEAKS.md#9-hibernation); see the docs)
- Caps Lock without macOS's built-in delay ([login item](extras/launchagents/))
- Fan control: a quieter fan curve than Lenovo's ([t14fan](extras/t14fan/), needs `SSDT-ECRW`)
- Keyboard backlight turns on with any input and off after 10 s idle ([t14kbl](extras/t14kbl/))
- Clean boot: no OpenCore text over the Lenovo logo (RELEASE build, no logging)

## What doesn't work
- HDMI/DisplayPort audio to the external monitor: the Intel display-audio codec never answers on Tiger Lake
  (open WhateverXe issues [#124](https://github.com/b00t0x/WhateverXe/issues/124) and
  [#181](https://github.com/b00t0x/WhateverXe/issues/181))
- Fingerprint reader (Touch ID needs Apple's Secure Enclave)
- Thunderbolt devices: macOS finds no Thunderbolt hardware. USB-C video and USB still work.
- SD card reader (Genesys GL9750): no macOS driver, so it is switched off under macOS to save power
- Occasional GPU hang: the screen stutters, then freezes, and macOS may panic. It's a known WhateverXe issue on this GPU
  ([#126](https://github.com/b00t0x/WhateverXe/issues/126), [#166](https://github.com/b00t0x/WhateverXe/issues/166))
- Short, light trackpad taps sometimes need a slightly longer touch
- Resuming from hibernation can show one or two brief green/purple noise frames (cosmetic)
- USB-C display reconnect can be unreliable (known WhateverXe limit)

## Not tested yet
- AirDrop / Handoff: turned off on purpose with `-itlawdloff` (ForbiddenItlwm's AirDrop listener keeps the Wi-Fi radio
  awake; see [Wi-Fi power save](#wi-fi-power-save-forbiddenitlwm-patch))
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

## Wi-Fi power save (ForbiddenItlwm patch)
ForbiddenItlwm keeps the Wi-Fi radio fully awake. On this laptop Wi-Fi alone cost about 0.8 W at idle, a quarter of the
whole machine. My patch adds opt-in 802.11 power save (boot-arg `-itlwmps`): the radio dozes between beacons and wakes for
buffered traffic, as Linux's iwlwifi does. It fixes two bugs that made a dozing card miss its own traffic (the firmware got
the association ID with net80211's two flag bits set, and the beacon time was overwritten by every frame).

| Idle, battery, screen off | Whole laptop |
|---|---|
| Power save on (`-itlwmps -itlawdloff`) | **2.92 W** |
| Power save off | 3.40 W |
| Wi-Fi off | 2.79 W |
| Before (AirDrop listener on, no power save) | 3.85 W |

Incoming ping stays at about 55 ms with power save on.

`-itlawdloff` turns AirDrop off. Without it, ForbiddenItlwm runs a second, promiscuous radio context for AirDrop on
channel 149, which keeps the radio hopping and listening to other stations, so power save saves almost nothing.

- Fork branch: [BrunoBBS/ForbiddenItlwm `itlwm-power-save`](https://github.com/BrunoBBS/ForbiddenItlwm/tree/itlwm-power-save) (on 0.7.0-beta.3; usage and counters in its
  `docs/POWER-SAVE.md`)
- The `ForbiddenItlwm.kext` in this EFI is that build. Without `-itlwmps` it behaves like stock 0.7.0-beta.3.
- Details in [docs/TWEAKS.md](docs/TWEAKS.md#11-wi-fi-and-bluetooth).

## Repository layout
| Path | What |
|---|---|
| `EFI/` | OpenCore 1.0.6 RELEASE EFI folder (serials removed) |
| `docs/TWEAKS.md` | Every tweak, and why |
| `ACPI-sources/` | Source (`.dsl`) of the custom SSDTs |
| `extras/hidpi/` | HiDPI display override for the 14" 1080p panel |
| `extras/launchagents/` | Caps Lock delay removal (login item) |
| `extras/whateverxe-hbr3/` | WhateverXe HBR3 patch |
| `extras/t14fan/` | Fan controller daemon (source, curve, LaunchDaemon) |
| `extras/t14kbl/` | Keyboard backlight daemon (source, LaunchDaemon) |
