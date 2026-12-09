# Photon Firmware

**Photon** is a custom firmware for the [Flipper Zero](https://flipperzero.one/), made by **PhotoTyler**.

It takes the best of the big community firmwares and puts them together in one place, with its own look:

- **Momentum** is the base: the settings app, asset packs, themes, Bad-KB, BLE Spam, FindMy, file management and the huge app pack.
- **Unleashed** fixes and protocols are brought in on top: Sub-GHz protocols, NFC crash fixes, MIFARE Classic emulation fixes, RFID fixes.
- **Official firmware** fixes are brought in on top: NFC, RFID, iButton, Bluetooth, BadUSB and storage fixes from the official 1.5 releases.
- **SquachWare** animations: the "Talking Sasquatch" TV and the T800 → T1000 → TS3000 scanner, both by Kuronons.
- **Anim Hub** app (Apps → Tools): turn desktop animations on or off, choose how often they play, and preview them.
- **Tuni**, Tuesday AI's robot: press Right on the home screen to meet him.
- **Photon's own touches**: the Photon logo, start-up screens, update screen, power-off message and custom desktop animations.

## What's new since the last Photon

This is the December 2026 Photon. Here is what changed compared to the previous Photon release.

### New things to try
- **Meet Tuni.** Press **Right** on the home screen (it used to open Passport) and Tuni, Tuesday AI's robot, says hello. His eyes blink and follow the arrows you press.
- **Secret Friendly Mode.** On Tuni's page, press **Left, Up, Right**. You get a safe menu to show friends: a random joke maker and two "Good USB" scripts (one types a joke into Notepad, one opens the TuesdayAI website; Windows PCs). Pressing Back out of it locks the Flipper (press Back three times to unlock). It's also in Apps → Tools.
- **Anim Hub 2** (Apps → Tools). Turn animations on or off, choose how often each one plays, and **preview** them on the Flipper. Animations are sorted into folders: Photon, Tuni, Momentum, Squanch, Flipper and WatchDogs. In a preview, Back once plays the rest of the animation, and Back again leaves.
- **Seven new Photon animations**, all looping smoothly:
  - **Prism**: a photon splits into beams
  - **Atom**: electrons round a glowing core
  - **Lighthouse**: a night sea with a sweeping beam
  - **Photon x TuesdayAI**: a photon bursts into the two logos
  - **Lights Out**: a photon switches the lights off, panics, then remembers it IS the light
  - two more by Kuronons: the "Talking Sasquatch" TV and the T800 → T1000 → TS3000 scanner
  - plus a rare **secret Tuni** animation: press a button while he's driving about
- **TuesdayAi** Bad USB script and a **TuesdayAI** QR code come built in.
- **New Photon look**:
  - an "Installing Photon" update screen with a percentage bar, and a clearer "Update failed" screen
  - About opens on a Photon page
  - a new welcome-tutorial page about Anim Hub

### Updated
- **Newer Momentum.** Built on Momentum dev from 18 August 2026, up from the March 2026 version.
- **Newer fixes from the official firmware and Unleashed** (up to December 2026):
  - NFC: FeliCa emulation, MIFARE and DESFire crash fixes
  - Sub-GHz: new protocols and frequencies
  - RFID and iButton fixes
  - BadUSB: Japanese keyboard layout, mouse crash fix
  - Bluetooth and storage fixes
- The **MTP** (USB file transfer) app is switched on.
- Coming back to the **Apps list** after closing an app is quicker.

### Fixed
- The update no longer crashes the Flipper. A picture on the update screen was the wrong size; the build now refuses any picture too big for the screen.
- The Photon settings shortcut and keybinds work again after the rename from "Momentum".
- Apps that look for Momentum (TOTP, FlipWiFi and others) recognise Photon.
- The "walter" and "deadw" animations actually play now.
- Anim Hub no longer crashes when opening a folder.
- Turning an animation "Off" really stops it playing.

The full list, with every fix, is in [CHANGELOG.md](CHANGELOG.md).

## Installing

The easiest way: open **qFlipper** with the Flipper plugged in, click **Install from file** and choose the update `.tgz` file.

Or by hand:
1. Build it (see below), or download a ready-made update package if one has been shared with you.
2. Copy the `f7-update-...` folder onto the Flipper's SD card, inside the `update` folder.
3. On the Flipper, open the file browser, go to `update`, open the folder, and run the `update` file.

**Your files are safe.** Updating the firmware does not delete anything on the SD card: saved remotes, NFC/RFID cards, Sub-GHz captures, BadUSB scripts, asset packs and settings all stay where they are. Backing up the SD card first is still a good idea.

## Building

On Linux or macOS, in this folder:

```
./fbt updater_package
```

On Windows, use `fbt.cmd updater_package` instead.

The first build downloads the compiler by itself. The finished update package appears in `dist/f7-C/`.

## Credits

Photon is built on the work of these projects. They deserve the credit for almost everything under the hood:

- [Momentum Firmware](https://github.com/Next-Flip/Momentum-Firmware) by the Next-Flip team
- [Unleashed Firmware](https://github.com/DarkFlippers/unleashed-firmware) by xMasterX and the DarkFlippers team
- [Official Flipper Zero Firmware](https://github.com/flipperdevices/flipperzero-firmware) by Flipper Devices
- [SquachWare](https://github.com/Kaliroot10/Flipper-Zero-SquachWare-Firmware) and Kuronons for the extra animations
- Every app author whose app is in `applications/external` (each app lists its author)

Photon is released under the GNU GPL v3, the same licence as the projects it is built on. See [LICENSE](LICENSE).
