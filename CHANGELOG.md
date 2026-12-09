## Photon (December 2026)

Photon is now based on the newest Momentum (dev, 18 August 2026), up from the March 2026 version, with these extras on top.

### Photon
- Photon branding everywhere you see it: settings app, menus, About screen, Sub-GHz messages, BadUSB prompt, CLI
- Fixed: the lock-screen shortcut and keybinds to the settings app stopped working after it was renamed to "Photon". Old saved names ("Momentum", "Xtreme") now open Photon too
- Fixed: apps that change behaviour on Momentum (TOTP, FlipWiFi and others) now recognise Photon as Momentum-compatible
- Custom desktop animations "walter" and "deadw" are now packaged properly (before, they sat inside another animation's folder and never played)
- New animations from SquachWare by Kuronons: "Talking Sasquatch" TV and the T800 / T1000 / TS3000 scanner
- MTP (USB file transfer) app switched on
- Three new Photon animations: **Photon Prism** (a photon splits into beams), **Photon Atom** (electrons round a glowing core) and **Photon Lighthouse** (a night sea with a sweeping beam). All loop seamlessly
- New Photon look for the update screen (your Photon page and logo, "Installing Photon" with a percentage bar) and a clearer "Update failed" screen
- About now opens on a Photon page; the welcome tutorial has a new page about Anim Hub
- Fixed: the update screen picture was 133x167 instead of 32x40, which crashed the Flipper as soon as an update started. The build now refuses any picture too big for the screen
- Fixed: the update crashed on a real Flipper before installing. The update program is built the same way as in earlier Photon updates again, and two low-level fixes not yet in any public release (exFAT file-system patches, realloc/calloc change) are left out until they are released
- New app: **Anim Hub** (Apps → Tools). Turn each desktop animation on or off and choose how often it plays (its "weight"), for the built-in animations and for asset packs. Your choices come back after a firmware update. Turning an animation "Off" now really stops it playing
- Custom power-off message kept, and no longer overlaps the title in happy mode
- **Meet Tuni**: press Right on the home screen (instead of Passport) and Tuni, Tuesday AI's robot, says hello. His eyes blink and follow the arrows you press. Old keybinds that said "Passport" open Tuni too, and "Tuni" is a choice in Settings → Desktop → Keybinds
- **Friendly Mode** (secret): on Tuni's page press Left, Up, Right for a safe menu to show friends: a random joke maker and "Good USB" scripts (type a joke into Notepad, open the TuesdayAI website; Windows). Pressing Back out of it locks the Flipper (press Back three times to unlock). Also in Apps → Tools
- New Bad USB script **TuesdayAi** (opens tuesdayai.co.uk) and a **TuesdayAI** QR code in the QR app
- Two more Photon animations: **Photon x TuesdayAI** (a photon bursts into the TuesdayAI logo × the Photon logo, with a shine) and **Lights Out** (a photon switches the lights off, panics, then remembers it IS the light). Plus a rare secret one in its own `tuni` folder: Tuni drives about, and pressing a button zooms into his belly screen
- Apps can now lock the Flipper (desktop lock added to the app SDK, version 87.2)
- **Anim Hub 2**: opens on a simple menu (Turn on / off, How often, Preview, Turn all on, Reset all, Help), then folders: Photon, Tuni, Momentum, Squanch, Flipper, WatchDogs. **Preview** plays any animation on the Flipper: Back once plays the rest of it (the part you see when you press a button), Back again leaves. OK on any animation in the other lists previews it too
- Fixed: Anim Hub crashed (UsageFault / null pointer) when opening a folder with lots of animations (Flipper, WatchDogs). It kept pointers to list rows that move in memory as the list grows. Every folder, every mode and every preview is now tested on a computer copy of the app
- The secret Tuni animation is much smoother: he glides slowly (never more than a pixel a step), his treads roll only when he moves, and he stops to look around
- Faster: coming back to the Apps list after closing an app. It now remembers app names and icons instead of opening every app file again

### From the official firmware (up to December 2026)
- NFC: FeliCa standard card emulation, FeliCa command and key-version fixes, ISO 15693-3 emulation fixes, hotel-system card detection, stack overflow fixes in Ultralight FAST_READ and DESFire parsers, DESFire zero-key crash fix, Ultralight page-count check, MIFARE Classic IronLogic CP-Z-2 emulation fix, faster start from favourites
- RFID: Keri, Pyramid and PAC/Stanley read fixes, exact capture timing
- iButton: TM01x (Cyfral and Metakom) write support
- BadUSB: international keyboard limits fixed, Japanese (ja-JP) layout, MOUSESCROLL / MOUSEMOVE crash fix
- Bluetooth: key storage fix across radio restarts, HID service write fix
- Storage: CLI write/read stop properly when the host disconnects, case-only renames now allowed
- Infrared decoder bounds fix, JavaScript timer check, many smaller fixes from code scans

### From Unleashed (up to 9 December 2026)
- Sub-GHz: Superrollo (GW60) protocol, extra frequencies, Ansonic and CAME Twee reading improvements, buffer-size fixes in CAME Atomo, Power Smart, Somfy Keytis/Telis and Dooya, transmitter cleanup fix, CLI rx/tx fixes
- NFC: MIFARE Classic emulation timing and IronLogic reader fixes, smarter key retries, field power-cycle on failed cards, DESFire Light support, crash fixes in Opal, Myki, ITSO, NDEF and SmartRider parsers, Social Moscow parser fix
- RFID: Gallagher EM4305 write bit-offset fix
- BadUSB: DUCKY_LANG native layout support
- HID: better Mouse Jiggler timers and Bluetooth controls
- System: on-screen keyboard overflow fix, honest power IC start-up report

---

### Added:
- Apps:
  - Games: Checkers (by @H4W9)
  - GPIO: CAN Commander (by @MatthewKuKanich)
  - NFC:
    - ISO 15693-3 NFC Writer (by @ch4istO)
    - UL-C Bruteforce (by @noproto)
    - UL-C Relay (by @noproto)
    - ULCFkey (by @noproto)
  - Sub-GHz: ProtoPirate (by @RocketGod-git & @xMasterX & @zero-mega et al.)
  - Tools: Flipper Wedge (by @dangerous-tac0s)
- Sub-GHz:
  - UL: Add support for 42+ Keeloq based systems (with partial Add Manually support) (by @zero-mega, @xMasterX, ARF Team)
  - UL: Cardin S449 protocol full support (64bit keeloq) (with Add manually, and all button codes) (use FSK12K modulation to read the remote) (by @xMasterX & @zero-mega)
  - UL: Beninca ARC AES128 protocol full support (128bit dynamic) (with Add manually, and 2 button codes) (by @xMasterX & @zero-mega)
  - UL: Jarolift protocol full support (72bit dynamic) (with Add manually, and all button codes) (by @xMasterX & d82k & Steffen (bastelbudenbuben de))
  - UL: Treadmill37 protocol support (37bit static) (by @xMasterX)
  - UL: Ditec GOL4 protocol (with programming mode, button switch, add manually) (by @xMasterX & @zero-mega)
  - UL: KeyFinder protocol (24bit static) (by @xMasterX & @mishamyte)
  - UL: Nord ICE protocol (33 bits, Static) (by @xMasterX)
  - UL: Allstar Firefly 318ALD31K protocol (18 bits, Static) (by @jlaughter)
  - UL: Add CAME TOP44FGN support in CAME TWEE protocol (by @xMasterX)
  - UL: New modulation FSK with 12KHz deviation (by @xMasterX)
  - UL: KingGates Stylo 4k Add manually and button switch support and refactoring of encoder (by @xMasterX)
  - UL: Stilmatic (R-Tech) 12bit discr. fix & button 9 support (two buttons hold simulation) (mapped on arrow keys) (by @xMasterX)
  - UL: Sommer last button code 0x6 support (mapped on arrow keys) (by @xMasterX)
  - UL: V2 Phoenix (Phox) added 2 counter modes support (docs updated) (by @xMasterX)
  - UL: Add 390MHz and 430.5MHz to default hopper list (6 elements like in OFW) (works well with Hopper RSSI level set for your enviroment) (by @xMasterX)
  - UL: Add signals button editor and real remote simulation (full signal transmit with just one click) (by @Dmitry422)
  - UL: KeeLoq add counter mode 7 (sends 7 signals increasing counter with 0x3333 steps) - may bypass counter on some receivers! (by @xMasterX)
  - UL: TX Power setting (by @LeeroysHub)
  - UL: Somfy Keytis button switch and Add Manually support (by @xMasterX)
  - UL: Genius Echo/Bravo add 2 buttons hold simulation (0xB btn code) (by @xMasterX)
  - UL: Add all 0x0s and all 0xFs KeeLoq MF codes for normal and simple learning (by @xMasterX)
  - UL: Better support for CAME Atomo type remotes (TOPD4REN) (decode + button codes) (by @xMasterX & Roman)
- NFC:
  - Add Mifare Ultralight C Write Support (#524 by @haw8411)
  - UL: Add ISO15693-3 and SLIX write-back support (by @DoniyorI)
  - UL: Add new parsers SZPPK, SKPPK and SevPPK, upgrade Plantain parser, fix TwoCities parser (by @mxcdoam)
- OFW PR 4343: RFID: Add Indala 224-bit (long format) protocol support (by @kuzaxak)
- UL: JS: Add IR capabilities to the JS engine (by @LuisMayo)
- FBT: Allow apps to specify custom cflags (by @WillyJL)
- UL: Docs: Add [full list of supported SubGHz protocols](https://github.com/Next-Flip/Momentum-Firmware/blob/dev/documentation/SubGHzSupportedSystems.md) and their frequencies/modulations that can be used for reading remotes (by @xMasterX)
UL: API: Add `canvas_get_buffer`, `canvas_get_buffer_size` to public API (by @xMasterX)

### Updated:
- Apps:
  - XERO: MFKey: 4.1 with 40% faster key recovery, improved memory efficiency (by @dchristle), new SEN dictionary for 10x faster recovery (by @noproto)
  - UL: Update Sub-GHz apps for FM12K modulation (by @xMasterX)
  - UL: USB/BT Remote: PTT improvements (by @hryamzik)
  - Ami Tool: Remove copyrighted names, write card fully using low level poller (by @Firefox2100)
  - CAN Tools: Parity with DBC format, support importing DBC files (by @MatthewKuKanich)
  - ESP Flasher: Bump Marauder 1.14.3 (by @justcallmekoko) FlipperHTTP 2.1.1 (by @jblanked) Blackmagic 0.1.2-rc (by @hedger), quick flash fix (by @xMasterX), advanced flashing mode (by @H4W9)
  - ESP32 WiFi Marauder: Marauder 1.12.0 support (by @pfefferle), Marauder 1.10.0 support (by @justcallmekoko), Marauder 1.9.0 support (by @H4W9)
  - FlipLibrary: Added Fahrenheit, current weather, and wind speed/direction (by @H4W9)
  - FlipSocial: Autocomplete, keyboard improvements, explore and profile view enhancements, bugfixes (by @jblanked)
  - FlipWeather: Added Fahrenheit, current weather, and wind speed/direction, custom location option (by @H4W9)
  - Free Roam: Minimap, code optimization, ux improvements, online mode, option to hide/show player (by @jblanked)
  - Flipper Blackhat: TUI command (by @o7-machinehum)
  - Geometry Dash: Major refactor, bugfixes and performance improvements, rename from Geometry Flip (by @gooseprjkt)
  - GhostESP: Many bugfixes, added Flock Detection, Flock List, and Stop Flock Detection commands (by @jaylikesbunda)
  - HC-SR04 Distance Sensor: Option to change measure units (by @Tyl3rA)
  - IconEdit: Save/Send animations, settings tab with canvas scale and cursor guides, bugfixes (by @rdefeo)
  - INA2xx INA Meter: Fixed application freezing when the sensor is not connected (by @cepetr)
  - KT0803 FM Transmitter: Many bugfixes (by @nixvio64)
  - Lidar Emulator: Settings menu with external output and 5V power on support, separate thread for timing the infrared signal (by @ANTodorov)
  - Lidar Emulator: Support external IR boards (by @ANTodorov)
  - Metroflip: Bugfixes (by @baalpeteor2)
  - NearbyFiles: GPS Baudrate selection, Ability to add GPS to file (by @xMasterX)
  - NFC Login: Code refactor, bugfixes, renamed from NFC PC Login, restore BLE profile on app exit (by @Play2BReal)
  - Passy: Bugfixes, Save advanced files as well (by @bettse)
  - Picopass: Option to Create credential without a card (by @redteamlife), info screen improvements, allow Emulation of NRMAC dumped cards, Clean MKF option (by @bettse)
  - Seader: SAM ATR3 support, better IFSC/IFSD handling, various improvements (by @bettse), reverse engineered U90 packet, SNMP support, multi-card selection, memory optimization, refactoring (by @cindersocket)
  - Seos Compatible: Seos write support, various improvements (by @aaronjamt), support switching key sets (by @pcunning), code refactoring, various bugfixes (by @bettse)
  - Sub-GHz Scheduler: Added new interval times, bugfixes and improvements (by @shalebridge)
  - Tetris: Various bugfixes (by @Bricktech2000)
  - Unitemp: Numerous improvements from @MLAB-project fork (by @MLAB-project), Many changes, new sensors and code refactoring in v2.0 (by @quen0n)
  - Weebo: Cycle between .nfc files in the same directory (by @sethgregory), new figure IDs (by @Brickleberry19), bugfixes and refactoring (by @bettse)
  - XRemote: Add dolphin xp and crash bugfix (by @teohumeau)
  - Yatzee: Fix Full House calculation, improve code readability (by @zessx)
- Sub-GHz:
  - Sub-GHz app is now external on SD card, like on OFW (by @WillyJL)
    - This was done to free some space on flash, which is always running out
    - It means RAM consumption while using the Sub-GHz app has increased
    - Usability remains mostly unaffected, our testing showed it can receive up to ~50 signals normally and ~10 signals with qFlipper / Flipper Mobile App connected
    - You may experience some "out of memory" messages, this is inevitable as RAM eventually fragments and needs to be rearraged, simply resume as normal after the reboot
  - Add Manually menu transparently refactored into a "separate app" for lower RAM usage, it is still accessed as before from Sub-GHz app (by @WillyJL)
  - UL: Counter editor refactoring (by @Dmitry422)
  - UL: Alutech AT-4N & Nice Flor S turbo speedup (by @Dmitry422)
  - UL: Sommer fm2 in Add manually now uses FM12K modulation (Sommer without fm2 tag uses FM476) (try this if regular option doesn't work for you) (by @xMasterX)
  - UL: Replaced Cars ignore option with Revers RB2 protocol ignore option (by @xMasterX)
  - UL: Improve docs on low level code (by @Dmitry422)
  - UL: KeeLoq display decrypted `Hop` instead of showing encrypted as is (encrypted non byte reversed hop is still displayed in `Key` field) (by @xMasterX)
  - UL: BFT KeeLoq try decoding with zero seed too (by @xMasterX)
  - UL: KeeLoq display BFT programming mode TX (when arrow button is held) (by @xMasterX)
  - UL: Signal Settings Improvements (by @Dmitry422)
  - UL: KeeLoq change delta size (by @xMasterX)
- Archive: Support opening and pinning ProtoPirate files from Archive (#510 by @LeeroysHub)
- Display: Extend lcd contrast range to -10 to +18 (by @ShaTie)
- OFW PR 4297: RFID: Make FDX-B readout more descriptive (by @snowsign)
- OFW PR 4320: API: Make `view_port_send_to_back()` public (by @loftyinclination)

### Fixed:
- Sub-GHz:
  - Fix display of memory full (by @WillyJL)
  - UL: Fixed button mapping for FAAC RC/XT (by @xMasterX)
  - UL: Possible Sommer timings fix (by @xMasterX)
  - UL: Various fixes and cleanup (by @xMasterX)
  - UL: Nice Flor S remove extra uint64 variable (by @xMasterX)
  - UL: Fix Alutech AT4N false positives (by @xMasterX)
  - UL: Fix documentation link for HT12A protocol (by @carlogrisetti)
  - UL: BFT Mitto fix decode bug (seed was not resetting after one successful decode) (by @xMasterX)
  - UL: KeeLoq fix display of AN-Motors and HCS101 keys (by @xMasterX)
  - UL: Fix CAME TWEE repeats count for button click (by @xMasterX)
  - UL: Fix small logic error in KingGatesStylo4k protocol (by @xMasterX & @X-Stuff)
  - UL: Improve Nice FLO decoding (by @xMasterX & Roman)
  - UL: Fix duplicate code in RAW protocol (by @xMasterX)
  - UL: Fix FAAC SLH wrong decode/encode, apply little code cleanup (by @xMasterX)
- NFC:
  - Fix sending 32+ byte ISO 15693-3 commands (by @WillyJL)
  - Fixes to `READ_MULTI` and `GET_BLOCK_SECURITY` commands in ISO 15693-3 emulation (#501 by @WillyJL & aaronjamt)
  - Fix Type 4 Tag read edge case for cards not supporting specific EF in DF select mode (by @WillyJL)
  - Fix CLI with NTAG4xx and Type 4 Tag support (by @WillyJL)
  - UL: Fix LED not blinking at SLIX unlock (by @xMasterX)
  - UL: Fix "MIR" and other EMV cards crash on Read (by @Dmitry422)
  - OFW PR 4362: Fix BusFault in Write to Initial Card (by @akrylysov)
  - OFW PR 4369: Fix stack buffer overflows in MFUL FAST_READ and DESFire file settings parsers (by @qp-x-qp)
- GUI: Optimize RAM usage of FileBrowser (by @WillyJL)
- Archive: Fix wrong cursor when opening dirs with more than 220 files (by @WillyJL)
- uFBT: Fix .clangd config for IDEs besides VSCode (by @WillyJL)
- UL: Settings: Storage settings exit scenes properly if used via favourites (by @xMasterX)
- UL: UI: Some small changes (by @xMasterX)
- OFW PR 4364: JS: Address utf8 support when uploading JavaScript application (by @bekindpleaserewind)
- OFW PR 4338: USB: Fix USB HID keyboard LED state reporting (by @Caballosanex)

### Removed:
- Sub-GHz:
  - Removed Starline, ScherKhan and Kia protocols from main Sub-GHz app, they can be decoded with `Apps > Sub-GHz > ProtoPirate` external app
  - Disabled X10 and Hormann Bisecur protocols due to flash space constraints and very limited usefulness, Momentum now has the same protocol list as Unleashed
- Desktop: Removed winter holidays anims
