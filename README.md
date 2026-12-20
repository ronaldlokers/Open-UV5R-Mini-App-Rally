# Rally Home v1.7 (development)

Standalone Home App for Open-UV5R-Mini 1.0.26. **Experimental. Test on a spare radio before use.** The Dutch emergency text is provisional, has no official validation and must be checked with the event safety lead. Edit the single `codes` table in rally.c and repeat the layout tests before deployment.

| Radio | Emergency codes |
|---|---|
| ![Radio, idle](radio.png) | ![Emergency codes, idle](codes.png) |
| ![VFO with large frequency on B](radio-vfo.png) | ![VFO frequency on B](codes-vfo.png) |
| ![Receiving with green speaker](radio-rx.png) | ![Transmitting with red antenna](codes-tx.png) |

128 × 128 host renders with a sample memory on A and VFO on B. The test links the upstream font and frequency formatter directly. Select the built-in SYSTEM font on the radio. UI_PrintString follows that setting. Built-in glyphs are 5 × 7 in 6 × 8 cells, doubled to 12 × 16 cells for large text. Radio uses large text for up to nine characters and splits longer names across two small lines (12 characters maximum). Emergency codes shows up to ten characters. Empty channel names show --.

## Display

Both pages use the stock 11-pixel status bar. Its background follows the firmware theme and defaults to dark blue-gray. The main display stays black.

Press **V/M** to switch between channel memory and VFO. In memory mode, the Radio page shows the channel number and frequency above the orange channel name. In VFO mode, a small VFO label appears above the large white frequency. Both pages use the stock A/B badge in the firmware theme’s accent color.

During reception, the speaker icon and active name or frequency turn green. During transmission, the antenna icon and active name or frequency turn red. The icon clears when the radio returns to idle.

On Emergency codes, the A/B badge precedes the channel name or VFO frequency. Four rows of black pixels separate the status bar from the first code. All five codes stay visible during RX and TX. The orange footer keeps KP and its number together on the left and POST and its number together on the right.

The top-right battery icon uses the firmware theme. By default, the outline is gray and the bars are green. The padlock appears to the left when the keypad is locked. The app rounds the charge up to the next quarter and shows a question mark if there is no reading. The Home App API exposes battery percentage but omits the calibrated low-battery and charging flags. Rally Home uses red at 25% or below and cannot show the charging bolt. The stock warning can appear at a different level.

The Radio page follows the [stock single-channel layout](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/blob/e57a9af1d36da32ea0b14f1b9fabf83d154a6d3b/src/ui/screen_main.c). The top row of the channel panel includes a seven-bar signal meter. Full red bars indicate TX and do not measure output power. Below the name or frequency, badges show modulation, bandwidth (W or N), configured power (H, L or OFF) and squelch (SQ0–SQ9). Broadcast WFM has only a mode badge.

KP and POST can have the same number. For example, hold 1, enter 5 and press MENU. Then hold 2, enter 5 and press MENU. Wait for both fields to show 5 before restarting.

Hold 2, type 7, 42 or 475, then press MENU to save POST. No leading zeros are required.

Saved KP and POST numbers appear without leading zeros. KP 04 displays as 4, POST 007 as 7 and 000 as 0. The editor shows the digits as typed. The stored format is unchanged.

## Firmware limits

- The badge follows APP_Side() even if a switch is refused. Set the device name shown on Radio under MENU → SYSTEM → RADIO NAME (up to 12 characters). APP_Vfo() supplies the receive frequency and, during transmission, the transmit frequency if different. The small memory frequency uses 10 Hz resolution. The firmware’s UI_FormatFreq displays the VFO frequency in MHz with five decimal places below 1000 MHz and four above or at 1000 MHz.
- Like [Simple Home](https://github.com/MegaTheLEGEND/UV-5R-Mini-Apps/blob/86e2c0260cab7d8a792dc350905717cb95f79715/simplehome/simplehome.c), USER_APP_FULL uses ptt_stays and a receiver callback. Either PTT transmits on the selected side under this firmware path. No PTT contact is claimed. Firmware handles audio and squelch. This path **pauses dual watch** while the app runs. Allowing firmware call takeover would freeze app updates and could cover the display. Use NORMAL when both sides must be monitored or separate PTT selection is needed.
- Hold * for firmware lock/unlock. The firmware limits automatic locking to its main screen. Use NORMAL if automatic locking is required.
- These limits follow [app.c](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/blob/e57a9af1d36da32ea0b14f1b9fabf83d154a6d3b/src/app/app.c) and the [Home App contract](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/blob/main/docs/HOME-APPS.md). Full parity requires upstream support for both side snapshots and uninterrupted app updates during dual watch.

## Controls

| Key | Action |
|---|---|
| EXIT | Return to Radio or cancel an edit. |
| UP / DOWN | APP_Step on either page |
| A/B | Switch between A and B using the firmware menu setting. |
| V/M | Switch between memory channels and VFO tuning. |
| = | Firmware monitor while held |
| MENU | Tap to switch pages. Hold 500 ms for the firmware menu when installed as Home. During editing, confirm instead. |
| Hold * | Lock or unlock the keypad. |
| Hold 1 or 2 | Edit KP or POST inline. Enter one or two digits for KP (4 saves as 04), one to three for POST. MENU saves. Underscores show remaining slots. Cancel and restart to correct. |
| PTT | Firmware voice transmission. The current page stays visible. |

Stock main-screen holds 1 and 2 change step and side. The app receives base keys only. Use the firmware STEP menu and dedicated A/B instead. Short digits outside editing do nothing. Direct numeric tuning and stock shortcut mappings are unavailable here. During editing finish or cancel before changing channels.

SYS_Feature revision 1 tables INPUT, MENU and STORE supply unclaimed contact levels, settings and app storage. The optional THEME table supplies the status bar background, A/B badge and battery colors, with the stock palette as fallback. Without INPUT, MENU switches pages, EXIT opens the firmware menu from Home and editing is unavailable. Without the MENU feature the lock indicator, monitor and A/B shortcut are unavailable. Missing or invalid records default to 00 and 000. Short legacy posts are padded with leading zeros. Four-digit posts display 0 until replaced. Check POST before saving either field because both are stored together. Only changed, confirmed settings are saved together. Firmware limits how often settings can be written.

**WACHT** means a confirmed change is pending. The app waits for idle and automatically retries a refused save once after six seconds. Keep the app open and powered on until the number appears. EXIT cancels the pending change. **FOUT** means the change was not saved. Press MENU to retry or EXIT to cancel. Persistent failure may mean unavailable app storage. Removing the app can erase its settings.

## Install, update and recover

For the v1.7 development build use [rally.c](rally.c). For the latest release download [rally.c from v1.6](https://github.com/ronaldlokers/Open-UV5R-Mini-App-Rally/releases/download/v1.6/rally.c). For an update, use the same installation steps with the new source. Keep the existing app installed to avoid erasing its settings. Verify KP and POST after restarting.

1. On a spare radio already running compatible Open-UV5R-Mini 1.0.26, back up settings and channels first. Review [upstream instructions](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/blob/main/docs/MAKE-APPS.md).
2. In Chrome or Edge open [Make an app](https://megathelegend.github.io/Open-UV5R-Mini/remote.html#make). Open rally.c alone and Build. Connect the spare with the supported cable, review the installer warning, choose Build and install and follow the MENU restart prompt. The installer builds for the connected radio and allocates its app slot. rally.bin is the compiled module for inspection, never a firmware image or a raw flash input.
3. Open MENU → APPS → RALLY HOME (12-character firmware limit). Accept SET AS HOME with MENU or select it under MENU → SYSTEM → HOME APP.
4. Hold EXIT at power-on to bypass Home for one boot. Select NORMAL under HOME APP to disable. Remove through the Apps page if desired.

## Web installer preview

[manifest.json](manifest.json) specifies [rally.png](rally.png), a 128 × 128 preview of the Radio page. `check.sh` refreshes it with the other screenshots. For the [installer catalog](https://github.com/MegaTheLEGEND/UV-5R-Mini-Apps#an-apps-folder), put `manifest.json`, `rally.c` and `rally.png` together in a folder named `rally`.

Adding this repository directly by GitHub URL shows **RALL** on the card. The [installer for repository links](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/blob/e57a9af1d36da32ea0b14f1b9fabf83d154a6d3b/web/sources.js#L101-L123) currently ignores the picture. For **Make an app**, keep opening just `rally.c`.

## Reproduce locally

Linux, Git, curl, sha256sum, Node 26, a C11 compiler and ImageMagick 7. Run from this repository. Only the app is built.

```sh
set -eu
fw=$(mktemp -d)
git clone https://github.com/MegaTheLEGEND/Open-UV5R-Mini "$fw"
git -C "$fw" checkout e57a9af1d36da32ea0b14f1b9fabf83d154a6d3b
tc="$fw/build/site/toolchain"
mkdir -p "$tc"
for file in llvm.wasm.gz clang-include.json libclang_rt.builtins.a; do
    curl -fsSL "https://megathelegend.github.io/Open-UV5R-Mini/toolchain/$file" -o "$tc/$file"
done
sha256sum_file="$PWD/toolchain.sha256"
(cd "$tc" && sha256sum -c "$sha256sum_file")
sh check.sh "$fw"
sha256sum rally.bin
```

The live toolchain may change. Use matching archived files if hashes differ. Expected module SHA-256 is `a7125055910fa9f7908255f59aa0fb8c3cf20c629c6a1bd133bd159e97a56e06`. Run `node build.mjs "$fw"` for only the module.

## Verification

Host tests compare the 9 × 9 A/B and RX/TX icons pixel by pixel with the firmware originals. They use firmware headers and glyphs with test doubles for radio, keypad, display and storage. They check startup, short and long MENU presses, lock changes, battery levels and missing readings, leading zeros, A/B and V/M switching in both directions on both pages, status bar backgrounds with custom and default themes, emergency footer alignment, step dispatch, long and empty names, drawing bounds, idle redraws, RX and TX state changes, pixel restoration, unchanged emergency content, editing, cancellation, save failure, record reload, matching KP and POST numbers, delayed writes, cancellation during a retry and menu return.

**Pending on spare hardware** — install, restart and verify launch, verify the active name for both A and B, exercise UP/DOWN, A/B and V/M on both pages, check the memory number, signal meter, radio name, A/B badge, receive and transmit frequencies, power, mode, squelch, battery colors, padlock and activity indicators, monitor, short and long MENU presses and boot bypass. Check both PTTs, refused TX, return to receive, real audio and squelch on both pages under authorized test conditions. Inspect flicker, timing, legibility, RX and TX colours and code visibility. Confirm edits survive power cycling and cancellation leaves flash unchanged. Verify NORMAL restores dual watch. No hardware testing has been performed.

## Credits

The A/B badges, speaker and antenna graphics come from [Open UV-5R Mini](https://github.com/MegaTheLEGEND/Open-UV5R-Mini) by MegaTheLEGEND and the Open UV-5R Mini contributors. The app embeds these four bitmaps because the Home App API does not export the stock icon renderer. See the [upstream license and credit conditions](LICENSE-Open-UV5R-Mini.md).
