# Photon Firmware

**Photon** is a custom firmware for the [Flipper Zero](https://flipperzero.one/), made by **PhotoTyler**.

It takes the best of the big community firmwares and puts them together in one place, with its own look:

- **Momentum** is the base: the settings app, asset packs, themes, Bad-KB, BLE Spam, FindMy, file management and the huge app pack.
- **Unleashed** fixes and protocols are brought in on top: Sub-GHz protocols, NFC crash fixes, MIFARE Classic emulation fixes, RFID fixes.
- **Official firmware** fixes are brought in on top: NFC, RFID, iButton, Bluetooth, BadUSB and storage fixes from the official 1.5 releases.
- **SquachWare** animations: the "Talking Sasquatch" TV and the T800 → T1000 → TS3000 scanner, both by Kuronons.
- **Anim Hub** app (Apps → Tools): choose which desktop animations play and how often.
- **Photon's own touches**: the Photon logo, start-up screens, update screen, power-off message and custom desktop animations.

## What's in this version

See [CHANGELOG.md](CHANGELOG.md). The top section lists everything Photon adds on top of Momentum.

## Installing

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
