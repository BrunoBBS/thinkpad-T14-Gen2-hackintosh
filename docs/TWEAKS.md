# ThinkPad T14 Gen 2 (Intel) hackintosh: every tweak, and why

This guide explains each change in the `EFI` folder and the few changes made inside macOS. It is written for
the exact machine below. Another T14 Gen 2 should be close, but check each step.

| | |
|---|---|
| Laptop | ThinkPad T14 Gen 2 (Intel) |
| CPU | Core i7-1185G7 (Tiger Lake-U) |
| iGPU | Iris Xe 96 EU, `8086:9A49` |
| dGPU | NVIDIA MX450, turned off (macOS has no driver) |
| Panel | 14" 1920×1080 (CMN N140HCA-EAE) |
| Audio | Realtek ALC257 + 2 digital mics on the Intel Smart Sound DSP |
| Wi-Fi / BT | Intel AX201 (CNVi) |
| Ethernet | Intel I219 |
| Trackpad | Synaptics over SMBus (RMI4), TrackPoint pass-through |
| macOS | Sequoia 15.8.3 (24H241) |
| OpenCore | 1.0.6 RELEASE |
| SMBIOS | MacBookPro16,2 |

## Contents
1. [BIOS settings](#1-bios-settings)
2. [Before the first boot: SMBIOS](#2-before-the-first-boot-smbios)
3. [CPU](#3-cpu)
4. [Graphics (WhateverXe)](#4-graphics-whateverxe)
5. [External display: 4K 120 Hz over USB-C (HBR3 patch)](#5-external-display-4k-120-hz-over-usb-c-hbr3-patch)
6. [Internal display scaling (HiDPI)](#6-internal-display-scaling-hidpi)
7. [Power management and the dGPU](#7-power-management-and-the-dgpu)
8. [Sleep](#8-sleep-s3)
9. [Hibernation](#9-hibernation)
10. [Audio and microphones](#10-audio-and-microphones)
11. [Wi-Fi and Bluetooth](#11-wi-fi-and-bluetooth)
12. [Keyboard (Brazilian ABNT2) and Caps Lock](#12-keyboard-brazilian-abnt2-and-caps-lock)
13. [Trackpad and TrackPoint](#13-trackpad-and-trackpoint)
14. [USB map](#14-usb-map)
15. [Other settings](#15-other-settings)
16. [Installing and updating macOS](#16-installing-and-updating-macos)
17. [Troubleshooting](#17-troubleshooting)

---

## 1. BIOS settings
Press F1 at power-on.

| Setting | Value | Why |
|---|---|---|
| Config → Power → **Sleep State** | **Linux** | The DSDT only defines `_S3` when this is "Linux". With "Windows" (Modern Standby) macOS can't sleep. |
| Security → Secure Boot | Off | |
| Security → Intel SGX | Off | |
| Security → Device Guard | Off | |
| Thunderbolt BIOS Assist / Pre-boot ACL | Off | |
| Absolute Persistence | Off | |
| VT-x | On | |
| VT-d | On is fine | `DisableIoMapper` handles it |

Lenovo's BIOS sometimes "self-heals" (restores itself from backup) after many forced power-offs. Re-check these
settings after that.

If Intel AMT is provisioned, don't keep a Serial-over-LAN or KVM session open while macOS boots or wakes. The ME draws
its indicator through the display engine, and the graphics driver panics with `PG3 power well hardware state update failed`.

## 2. Before the first boot: SMBIOS
The serial number, board serial (MLB), UUID and ROM in `config.plist` are **blank**. Generate your own with
[macserial](https://github.com/acidanthera/OpenCorePkg/tree/master/Utilities/macserial):

```bash
macserial -m MacBookPro16,2 -n 1
```

Fill `PlatformInfo > Generic`:
- `SystemSerialNumber` and `MLB`: from macserial.
- `SystemUUID`: any new UUID (`uuidgen`).
- `ROM`: 6 bytes, usually your Ethernet MAC address.

Before signing in to iCloud, check the serial at <https://checkcoverage.apple.com>. You want "not valid".

**Why MacBookPro16,2:** it's the 13" 2020 Ice Lake MacBook Pro, the closest real Mac to an 11th-gen U-series laptop. It
matches the CPU spoof below, and it's still supported by macOS 26.

`CustomSMBIOSGuid` + `UpdateSMBIOSMode = Custom` write the Mac SMBIOS for macOS only, so Windows and Lenovo tools still
see a ThinkPad.

## 3. CPU
- **CPU spoof** (`Kernel > Emulate`): `Cpuid1Data E5060700…`, `Cpuid1Mask FFFFFFFF…`. macOS sees an Ice Lake-U CPU
  (`0x706E5`). The real Tiger Lake CPUID (`0x806C1`) is unknown to the kernel, so its power management (XCPM) would not
  set up.
- `AppleXcpmCfgLock`: the Lenovo BIOS locks MSR `0xE2` (CFG Lock) and has no option to unlock it.
- `AppleXcpmExtraMsrs`: without it, Tiger Lake hangs at `EB|#LOG:EXITBS:START`.
- **CPUFriend + CPUFriendDataProvider:** custom frequency and energy settings for MacBookPro16,2. The data provider was
  generated with [CPUFriendFriend](https://github.com/corpnewt/CPUFriendFriend): LFM `08` (800 MHz), EPP `80` (balanced).
  Use `C0` for more battery or `40` for faster response, and regenerate it if you change SMBIOS.
- Undervolting is locked on 11th gen, so tools like VoltageShift can only change power limits.

## 4. Graphics (WhateverXe)
macOS has no Iris Xe driver. [WhateverXe](https://github.com/b00t0x/WhateverXe) adapts Apple's own Intel drivers
to Xe-LP and gives real acceleration (Metal, video decode, brightness).

What it needs:
- `WhateverXe.kext` in the EFI. This repo has a **patched 0.8.7 build**; see section 5.
- The **WhateverXe Graphics** pkg (0.4.6), installed inside macOS. It builds an auxiliary kernel collection with modified
  Apple graphics drivers. Its Sequoia part only installs on **15.8.x**.
- `AMFIAnchor.kext` + `AMFIAnchorInjector.kext`, right after Lilu: AMFI trusts the CA that signs those drivers, with AMFI
  still on.
- `csr-active-config = 03080000`: SIP partly off, needed for the auxiliary kernel collection.
- boot-args `-allow3d -disablegfxfirmware`: required by WhateverXe.
- `-igfxdvmt` + `DeviceProperties` on `Pci(0x2,0x0)`: `framebuffer-patch-enable = 01000000`,
  `framebuffer-stolenmem = 0000C003`. WhateverXe's fix for a BIOS that fixes DVMT at 60 MB. The T14 BIOS has no DVMT option.
- `-wex-tgl-edp-keep`: keeps the internal panel's firmware-trained link. Without it the internal screen came up garbled.
- `-wex-no-imei` (my addition, in the fork build below; **not used**): keeps the Intel ME device's firmware name (`HECI`)
  instead of renaming it to `IMEI`, so `AppleIntelMEIDriver` doesn't attach. It was added after that driver once stalled
  an S3 wake (`Failure during wake: HECI()`, then the laptop powered off). **Don't use it:** after the first sleep, Apple's
  graphics driver waits forever for the ME to restore its DRM session (`IntelAccelerator::waitForDRMSessionRestore()`,
  no timeout), so every hardware video decode or encode hangs. App Store and browsers playing video freeze. Without the
  boot-arg, sleep and wake have been fine so far.
- `SSDT-PNLF.aml`: backlight device at `\_SB.PC00.GFX0`, for brightness. Source in `ACPI-sources/`.
- `WhateverGreen.kext` stays in the folder but **disabled**: it can't run together with WhateverXe. It's used only for
  installs and updates (section 16).

Known WhateverXe limits on this GPU:
- Occasional GPU hangs. The render engine gets stuck, the reset loops, and WindowServer freezes. See WhateverXe issues #126,
  #166, #249.
- USB-C display reconnect is unreliable.
- No display audio (section 10).

## 5. External display: 4K 120 Hz over USB-C (HBR3 patch)
Official WhateverXe 0.8.7 only gives **4K at 60 Hz** over USB-C (DP Alt mode), even when the monitor and cable can do
4K at 120 Hz (Windows does 120 Hz with the same adapter).

**Why:** 4K at 120 Hz needs about 25.7 Gbit/s, which only fits on the fastest DisplayPort link rate, HBR3 (4 lanes ×
8.1 Gbit/s = 25.9 Gbit/s usable). WhateverXe's Tiger Lake Type-C code only accepted the three slower rates (RBR, HBR,
HBR2). At HBR3 the signal levels were never written, link training failed with no clock recovery on any lane, and the
driver fell back to HBR2 (17.3 Gbit/s), which caps 4K at 60 Hz.

**Fix:** allow HBR3 in three checks, using the same signal table as HBR2. Linux does exactly that on this PHY, and
WhateverXe's own Alder Lake code already does it too.
- Patch: [`extras/whateverxe-hbr3/`](../extras/whateverxe-hbr3/)
- Fork branch: [BrunoBBS/WhateverXe `tgl-typec-hbr3`](https://github.com/BrunoBBS/WhateverXe/tree/tgl-typec-hbr3)
- Upstream issue: [b00t0x/WhateverXe#289](https://github.com/b00t0x/WhateverXe/issues/289)

The `WhateverXe.kext` in this EFI is that patched build (RELEASE, built from the 0.8.7 tag). It also has the
`-wex-no-imei` option (section 4, not used) from branch [`tgl-hbr3-no-imei-test`](https://github.com/BrunoBBS/WhateverXe/tree/tgl-hbr3-no-imei-test). If you update WhateverXe before the fix is merged,
you're back to 4K60 until you reapply the patch.

To check the link rate, run `ioreg -l -d1 -w0 | grep TGLTrainingPort5Last`. Byte `0x1e` in the request is HBR3,
`0x14` is HBR2.

## 6. Internal display scaling (HiDPI)
At 1920×1080, macOS offers no scaled sizes for the 14" panel. A display override adds HiDPI "looks like" sizes:
1280×720, 1366×768, 1440×810, **1536×864 (125%)**, 1600×900 and 1680×945.

Install:
```bash
sudo mkdir -p /Library/Displays/Contents/Resources/Overrides
sudo cp -R extras/hidpi/DisplayVendorID-dae /Library/Displays/Contents/Resources/Overrides/
```
Reboot, then pick a size in System Settings → Displays. Undo: delete the `DisplayVendorID-dae` folder and reboot.

The override matches this panel only (vendor `0xDAE`, product `0x140A`). For another panel, take the IDs from
`ioreg -l | grep -E "DisplayVendorID|DisplayProductID"` and rename the folder and file.

## 7. Power management and the dGPU
- **`SSDT-dGPU-Off.aml`:** calls Lenovo's own `\_SB.PC00.RP09.PEGP._OFF` at boot, under macOS only. Left on, the MX450
  wastes power and blocks deep package C-states. Idle package power went from about 4 W to about 1.3 W.
- **`SSDT-WAK.aml` + ACPI patch `_WAK → ZWAK`:** the firmware's `_WAK` powers the dGPU back on after sleep. The new
  `_WAK` runs the original, then calls `PEGP._OFF` again, and `\SDOF` and `\TDOF` (below) if they exist. The patch and the SSDT must
  always be enabled together.
- **`SSDT-SDCard-Off.aml`:** macOS has no driver for the Genesys GL9750 SD reader (`\_SB.PC00.RP08.PXSX`), so it would
  sit powered and unmanaged. Its root port has no ACPI power control, so the SSDT sets **Link Disable** on RP08 under
  macOS only, before macOS scans PCI. Windows and Linux never run it, and any reboot resets the bit, so the slot still
  works there. Together with a static wallpaper (the dynamic ones keep a video decoder busy), idle package power went
  from about 2 W to about 1.2 W.
- **`SSDT-TBTDMA-Off.aml`:** macOS has no driver for Tiger Lake Thunderbolt, so the two Thunderbolt DMA controllers
  (`\_SB.PC00.TDM0`/`TDM1`, `8086:9A1B`/`9A1D`) would stay in D0. The SSDT sets their PCI power state to D3hot under
  macOS only, using Lenovo's own config-space fields (`PMST`), at boot and again after wake (`\TDOF`). USB-C keeps
  working: USB 3 is on `TXHC` and DisplayPort Alt Mode goes through the display engine. The saving is small: with the
  screen on, the display (no panel self-refresh under macOS, so no DC6) already keeps the package out of C9/C10.
- **`SSDT-ECRW.aml`:** EC read/write helpers (`RE1B`/`RECB`/`WE1B`/`WECB`, from YogaSMC's sample, path
  `\_SB.PC00.LPCB.EC`). With them YogaSMC reports fan RPM and can set the fan level.
- **Fan curve ([`extras/t14fan/`](../extras/t14fan/)):** Lenovo's EC runs the fan at about 3100 rpm even at 40 °C.
  `t14fan` is a small thinkfan-style daemon: it reads the CPU temperature from the SMC and sets the fan level through
  YogaSMC (EC register 0x2F) from the curve in `t14fan.conf`. It hands the fan back to Lenovo's auto curve on exit, before
  sleep, if the temperature can't be read, and at 90 °C or more. Install:
  ```bash
  clang -O2 -Wall -o t14fan extras/t14fan/t14fan.c -framework IOKit -framework CoreFoundation
  sudo install -m 755 t14fan /usr/local/bin/ && sudo install -m 644 extras/t14fan/t14fan.conf /usr/local/etc/
  sudo cp extras/t14fan/local.t14fan.plist /Library/LaunchDaemons/
  sudo launchctl bootstrap system /Library/LaunchDaemons/local.t14fan.plist
  ```
  `t14fan status` prints the temperature and fan speed. Stop with `sudo launchctl bootout system/local.t14fan` (the fan
  goes back to auto).
- **`NVMeFix`:** NVMe power management.
- **`ECEnabler`:** lets the battery kext read the ThinkPad EC's 16-bit fields.
- **`YogaSMC`:** ThinkPad embedded-controller features (hotkeys, LEDs, sensors).

Check with `sudo powermetrics -n 1 -i 10000 --samplers cpu_power`.

## 8. Sleep (S3)
- BIOS Sleep State = **Linux** (section 1).
- **`SSDT-GPRW.aml` + ACPI patch `GPRW → XPRW`:** fixes instant wake. Devices on GPE `0x6D` (Ethernet, XDCI, audio)
  can't wake the machine. The lid, power button and keyboard still do.
- `-nodisplaysleepDC6 -noDC9 dc6config=0`: keep the display engine out of its DC6/DC9 power states. From the Tiger Lake
  sleep/hibernation recipe in WhateverXe issue #199.

Check that S3 exists:
```bash
log show --last boot --predicate 'sender == "AppleACPIPlatform"' | grep -i "sleep states"
```
It should list `S3`.

## 9. Hibernation
Hibernation works, including **sleep → hibernate after 1 hour**. Getting it to work took several fixes.

### In the EFI
| Item | Why |
|---|---|
| `HibernationFixup.kext` + `-hbfxbeta` | Saves the hibernation image's encryption key to NVRAM, so boot.efi can read it on resume. |
| `RTCMemoryFixup.kext` + `rtcfx_exclude=80-AB` | Stops macOS writing that key into CMOS bytes 0x80–0xAB. On ThinkPads those writes can corrupt BIOS settings ("CMOS checksum bad"). |
| `Misc > Boot > HibernateMode = Auto`, `HibernateSkipsPicker = true` | OpenCore finds the image and resumes without stopping at the picker. |
| `UEFI > ReservedMemory`: `0x8B000`, 4096 bytes, Type **Reserved** | The firmware's S4 wake code uses this page. Type `RuntimeCode` hangs normal boot on this T14. |
| `Booter > Quirks > DiscardHibernateMap = true` | OpenCore drops the memory-map handoff on wake. |
| **`Booter > Patch`**: boot.efi `4183bea800000000746e` → `4183bea8000000006690` (Identifier `Apple`) | See below. |
| boot-arg `hbfx-ahbm=5` | Sleep → hibernate, on battery only (see the "1 hour" part below). |

**The boot.efi patch (the key fix).** On wake, boot.efi computes where the EFI system table sits inside the runtime area.
If that offset is **0**, it gives up (`H:FAIL`, error `0x72`) and loops forever: a frozen screen with green and purple
noise. On this T14, OpenCore's `AvoidRuntimeDefrag` places its copy of the system table in the highest free page
below 4 GB, which lies *below* the firmware's runtime regions. So the copy becomes the first runtime page and the offset
is 0. The kernel itself accepts 0; only boot.efi's check fails. The patch turns that check (`je`) into a 2-byte no-op.

This patch was made for **boot.efi from macOS 15.8.3**. After a macOS update, check that it still applies, or that
the update didn't change boot.efi.

### In macOS
```bash
sudo pmset -a hibernatemode 3 standby 1 standbydelaylow 3600 standbydelayhigh 3600
```
- `hibernatemode 3`: normal S3 sleep, with the image written at sleep entry as a safety copy.
- **Sleep → hibernate after 1 h:** the platform's sleep policy silently drops standby on this machine.
  HibernationFixup's auto-hibernation takes over: `hbfx-ahbm=5` = 1 (enable) + 4 (only when the charger is
  disconnected). It sets an RTC wake at `standbydelay`, and on that wake it goes to hibernation if the laptop is on
  battery. On the charger it stays in S3 and checks again an hour later, so "sleep on AC, then unplug" still
  hibernates within about an hour. Use `hbfx-ahbm=1` to hibernate on the charger too.
  - **Don't add flag 128** (`DisableStimulusDarkWakeActivityTickle`). It stops keyboard and trackpad input from turning a
    dark wake into a full wake. Idle sleep starts with a dark wake (display forced off) that can linger, so with 128 the
    laptop could stay awake with the screen off and ignore every key until power was connected.
- `hibernatemode 25` hibernates on every sleep, if you prefer that.

Side effects:
- The first resume sometimes shows one or two short green/purple noise frames before the login screen. This is cosmetic.
- An open Intel AMT SOL session during resume causes the PG3 panic (section 1).

## 10. Audio and microphones
- **Speakers and headphones:** AppleALC, `layout-id = 97` on `Pci(0x1F,0x3)` (ALC257).
- **Internal microphone:** the two digital mics are wired to the Intel Smart Sound DSP, not to the Realtek codec, so
  AppleHDA alone can't use them. [IntelSSTDMIC](https://github.com/qqaoshi888/IntelSSTDMIC) 1.0.6 boots Intel's
  signed SOF firmware on the DSP and feeds the mic samples into AppleHDA's "Internal Microphone".
  - Load it right after Lilu; boot-arg `-sstdmiclayout=1` (layout 1 = ThinkPad X13 Gen 2, same 2-mic setup).
  - Choose "Internal Microphone" in System Settings → Sound → Input. Since 1.0.6 the input volume slider works and the
    mic comes back after sleep and hibernation.
  - Known issue: after an unclean restart the mic can stay silent until the next normal boot.
  - Kill switch: `-sstdmicoff`.
- **Headset mic** (combo jack): works, but macOS lists it as **Line In** ("Built-in Line Input"), because every ALC257
  layout maps that pin as a line input. Select it manually.
- **HDMI/DisplayPort audio: doesn't work.** Intel's display-audio codec never answers on the HDA link. See WhateverXe
  issues #124 and #181. On Tiger Lake, AppleHDA starts before the display audio power well is on, and nothing rescans
  later.

## 11. Wi-Fi and Bluetooth
- **Wi-Fi:** [ForbiddenItlwm](https://github.com/retropineaple/ForbiddenItlwm) 0.7.0-beta.3, a fork of AirportItlwm
  with **native** Wi-Fi on Sequoia (the normal Wi-Fi menu, no HeliPort). The kext in the EFI was built from my branch
  [`itlwm-power-save`](https://github.com/BrunoBBS/ForbiddenItlwm/tree/itlwm-power-save) (`python3 tools/build.py --target sequoia`). `MinKernel 24.2.0`,
  `MaxKernel 24.99.99`.
  - `itlwm.kext` and `AirportItlwm_Sonoma.kext` entries are left disabled in the config, for other macOS versions.
- **Wi-Fi power save, boot-arg `-itlwmps`** (my patch). Stock ForbiddenItlwm never lets the card doze; on this laptop
  Wi-Fi cost about 0.8 W at idle. With `-itlwmps` the card dozes between beacons with 100 ms RX/TX timeouts, like Linux
  iwlwifi's default. Getting it to work needed:
  - power save only after the first beacon, with DTIM and beacon timing taken from beacons only (probe responses have
    no TIM and set the DTIM period to 0);
  - the **bare association ID** for the firmware. net80211 stores `aid | 0xC000`, and the firmware looks up its bit in
    the beacon's TIM with that number, so a dozing card never saw that the router held frames for it (incoming ping
    took 3.5 s). Now about 55 ms;
  - the last **beacon's** arrival time for the firmware's DTIM schedule, not the last frame's.
  - Check: `ioreg -l -w0 | grep ItlwmPowerSave`. Live switch for A/B tests: `sudo sysctl -w debug.itlwm_ps=0` / `=1`.
    Counters: `sysctl debug.itlwm_stats`.
- **AirDrop off, boot-arg `-itlawdloff`.** Since 0.7.0-alpha.2 ForbiddenItlwm runs an AirDrop (AWDL) listener by default:
  a second firmware context, promiscuous, on channel 149. It keeps the radio hopping and passes ~85 frames/s meant for
  other devices, so the card can't doze (`ifconfig awdl0 down` doesn't stop it). `-itlawdloff` removes it.
  - Result, idle on battery with the screen off: 2.92 W with power save, 3.40 W without, 2.79 W with Wi-Fi off; 3.85 W
    before both boot-args.
  - To try AirDrop/Handoff instead, remove `-itlawdloff` (and add `BTLEAdvFixup.kext` + `-btleadv`, not set up here).
- **Bluetooth:** `IntelBluetoothFirmware` + `BlueToolFixup`. Works on Sequoia: discovery, pairing, and A2DP audio with
  AAC and absolute volume.
  - `IntelBTPatcher` 2.5.0 is limited to Sonoma and older (`MaxKernel 23.99.99`), because that release panics on
    Sequoia (`IOGMD: not wired`, IntelBluetoothFirmware issue #486). Upstream fixed it in source (commit 50e971c), but
    never released it. It isn't needed here.
  - Clone AirPods report Apple's vendor and product IDs. So macOS sends audio at full level and relies on the
    earbuds' absolute volume, which the clone firmware ignores after the first command, and volume stays at full.
    That happens on a real Mac too. Use a software volume app (Background Music, eqMac, SoundSource) or each app's
    own volume control.
- **Ethernet:** `IntelMausi` (I219).

## 12. Keyboard (Brazilian ABNT2) and Caps Lock
- **ABNT2 `/ ?` key:** Lenovo's ABNT2 ThinkPads send the Right Ctrl scancode (`e0 1d`) for that key.
  `SSDT-PS2K-ABNT2.aml` adds VoodooPS2's `Custom PS2 Map` entry `e01d=73`, so it becomes the ABNT2 Int'l-1 key. In
  macOS, use the **Brazilian – ABNT2** input source with keyboard type **ISO**. Remove this SSDT if your keyboard isn't
  ABNT2.
- **Caps Lock delay:** macOS ignores short Caps Lock taps on purpose. A login item removes the delay:
  ```bash
  cp extras/launchagents/local.capslock-nodelay.plist ~/Library/LaunchAgents/
  launchctl bootstrap gui/$(id -u) ~/Library/LaunchAgents/local.capslock-nodelay.plist
  ```
  It runs `hidutil property --set '{"CapsLockDelayOverride":0}'` at login.
- **Keyboard backlight on input ([`extras/t14kbl/`](../extras/t14kbl/)):** YogaSMC's own backlight timeout only sees
  PS/2 key presses, not the trackpad. `t14kbl` reads macOS's HID idle time (any keyboard, trackpad or mouse input),
  turns the backlight on at level 2 on input and off after 10 s idle or with the lid closed, through YogaSMC's
  `BacklightLevel`. Fn+Space still works. Install like t14fan (section 7): build with
  `clang -O2 -Wall -o t14kbl extras/t14kbl/t14kbl.c -framework IOKit -framework CoreFoundation`, copy it to
  `/usr/local/bin/`, then `local.t14kbl.plist` to `/Library/LaunchDaemons/` and `launchctl bootstrap` it.
  Change `-l` (level 1–2) and `-t` (seconds) in the plist.

## 13. Trackpad and TrackPoint
- Kext order: VoodooPS2Controller (+ Keyboard, Mouse, Trackpad plugins) → VoodooRMI → its own VoodooInput →
  VoodooSMBus → RMISMBus. Only VoodooRMI's copy of VoodooInput may load.
- **VoodooRMI 1.4.3 Info.plist fix (edited in this EFI):**
  - The release spells `DisableWhileTrackpointTimeout` with a **trailing space**, so the intended 250 ms is ignored and
    the 2000 ms default applies. That made taps get ignored for 2 s after touching the TrackPoint. Fixed the key name.
  - `PalmRejectionTrackpointHeight` 20 → **0**, `PalmRejectionWidth` 10 → **5**. A finger that lands in those
    edge zones is ignored until it moves, so still taps near the top edge were lost. The T14 has physical TrackPoint
    buttons above the pad, so the top band isn't needed.
  - Reapply this after updating VoodooRMI.
- Still not perfect: short, light taps sometimes need a slightly longer touch. Suspects: the touchpad's doze mode or its
  report rate.

## 14. USB map
macOS keeps only 15 ports per USB controller, and the PCH controller (`XHCI`, `8086:A0ED`) defines 18, with the USB 3
ports last. Without a map, the USB-A ports lose USB 3. `USBMap.kext` was built from Lenovo's `_UPC` data in the ACPI
tables:

| Port | Type | What |
|---|---|---|
| HS01 / SS01 | USB 3 Type-A | Left USB-A |
| HS07 / SS02 | USB 3 Type-A | Right USB-A |
| HS05, HS06 | Type-C | USB 2 lines of the two USB-C ports |
| HS02, HS04, HS08–12 | Internal | Camera (HS04), Bluetooth (HS10), … |

HS03, the Synaptics fingerprint reader (`06CB:00BD`), is left out: macOS has no driver for it and its port has no
ACPI power control, so dropping it from the map keeps it unconfigured and idle. macOS numbers the `locationID`s by
map order, so the camera shows up as `@14300000`; the port name (HS04) is what counts.

The USB-C ports' USB 3 lanes are on the Thunderbolt controller (`TXHC`, `8086:9A13`), which has only 5 ports and needs
no map.

## 15. Other settings
- **ACPI:** `SSDT-EC-USBX` (USB power properties; the ThinkPad EC is already named `EC`), `SSDT-AWAC-DISABLE` (use the
  legacy RTC instead of AWAC).
- **Booter quirks:** `DevirtualiseMmio`, `RebuildAppleMemoryMap`, `SyncRuntimePermissions`, `ProtectUefiServices`,
  `ProvideCustomSlide`, `EnableSafeModeSlide`, `SetupVirtualMap`, `AvoidRuntimeDefrag`: usual for Ice/Tiger Lake laptops.
- **Kernel quirks:** `DisableIoMapper` (VT-d can stay on), `PowerTimeoutKernelPanic`, `DisableLinkeditJettison`,
  `PanicNoKextDump`. `XhciPortLimit` off (use the USB map).
- **Security:** `SecureBootModel = Disabled`, `Vault = Optional`, `ScanPolicy = 0`.
- **Picker:** OpenCanopy (graphical), `HideAuxiliary` (press Space to show Reset NVRAM and Toggle SIP), `Timeout 1`
  (any key press stops the countdown).
- **Logging:** OpenCore **RELEASE** binaries and `Misc > Debug > Target = 0`. The DEBUG build prints early text over
  the Lenovo logo that can't be turned off, and with file logging each boot writes a 256 KB log to the EFI partition.
  The internal EFI partition is only 100 MB, shared with Windows.
- **NVRAM:** `boot-args` and `csr-active-config` are listed in `NVRAM > Delete`, so the config always wins.

## 16. Installing and updating macOS
- WhateverXe needs the Graphics pkg, and WhateverXe **without** its Graphics pkg hangs at boot. A macOS update or
  upgrade removes the Graphics install. So for installs and OS updates, boot without acceleration first:
  1. In `config.plist`, disable `WhateverXe.kext`, enable `WhateverGreen.kext`, and add `-igfxvesa` to boot-args
     (keep AMFIAnchor and SIP `03080000`).
  2. Install or update macOS. Stay on 15.8.x for WhateverXe Graphics 0.4.6.
  3. Install `WhateverXe-Graphics-0.4.6.pkg` and approve it in Privacy & Security if asked.
  4. Shut down, undo step 1, and boot.
- Full installers: `softwareupdate --fetch-full-installer --full-installer-version 15.8.x`. Software Update offers
  Tahoe, so don't use that.
- For an online install, use Ethernet.
- After a macOS update, check the boot.efi hibernation patch (section 9).

## 17. Troubleshooting
| Symptom | Try |
|---|---|
| Freeze right after the picker | `Booter > Quirks > SetupVirtualMap = false` |
| Hangs at `EB|#LOG:EXITBS:START` | Check `AppleXcpmExtraMsrs` and the CPUID spoof |
| Garbled internal screen as macOS starts | Keep `-wex-tgl-edp-keep` |
| Panic or freeze in the graphics driver | Boot once with `-wexoff`, or use the install setup from section 16 |
| No sleep, or instant wake | BIOS Sleep State = Linux; `SSDT-GPRW` + its patch |
| Idle power back near 4 W after a wake | dGPU came back on; check `SSDT-WAK` + the `_WAK` patch |
| "CMOS checksum bad" | Check `RTCMemoryFixup` + `rtcfx_exclude=80-AB`; re-check BIOS settings |
| Hibernation resume freezes with green/purple noise | Check the boot.efi patch still applies after a macOS update |
| No internal mic after a crash | Do a normal restart (IntelSSTDMIC known issue) |
| Wi-Fi slow to respond from outside (high incoming ping) | Boot once without `-itlwmps`; check `ItlwmPowerSave` shows `dtim=` > 0 |
| Fan stuck at one speed | `sudo launchctl bootout system/local.t14fan` (fan goes back to auto); check `SSDT-ECRW` |
| Screen freezes, `gpuRestart` reports in DiagnosticReports | WhateverXe GPU hang (section 4) |
