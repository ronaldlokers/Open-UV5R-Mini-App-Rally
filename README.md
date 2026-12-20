# Rally Home v1.0

Standalone Home App for Open-UV5R-Mini 1.0.26. **Experimental. Test on a spare radio before use.** The Dutch emergency text is provisional, has no official validation and must be checked with the event safety lead. Edit the single `codes` table in rally.c and repeat the layout tests before deployment.

![Radio](radio.png) ![Emergency codes](codes.png)

128 × 128 host renders with a sample channel on A. The test links the upstream font directly. Select the built-in SYSTEM font on the radio. UI_PrintString follows that setting. Built-in glyphs are 5 × 7 in 6 × 8 cells, doubled to 12 × 16 cells for large text. The name gets ten characters. Empty names show -- and frequency mode shows VFO.

## Firmware limits

- Both pages show only channel A. The firmware exposes only the selected name. If B is selected, KIES A prompts you to press A/B to select A. Until then the radio remains on B, including for PTT. The app never changes sides automatically.
- Like [Simple Home](https://github.com/MegaTheLEGEND/UV-5R-Mini-Apps/blob/86e2c0260cab7d8a792dc350905717cb95f79715/simplehome/simplehome.c), USER_APP_FULL uses ptt_stays and a receiver callback. Either PTT transmits on the selected side under this firmware path. The name turns red during open squelch (RADIO_RX_OPEN) and transmission (RADIO_TX), then returns to yellow when idle, including while editing. No PTT contact is claimed. Firmware handles audio and squelch. This path **pauses dual watch** while the app runs. Allowing firmware call takeover would freeze app updates and could cover the display. Use NORMAL when both sides must be monitored or separate PTT selection is needed.
- Hold * for firmware lock/unlock. The firmware limits automatic locking to its main screen. No lock icon appears here. Use NORMAL if automatic locking is required.
- These limits follow [app.c](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/blob/e57a9af1d36da32ea0b14f1b9fabf83d154a6d3b/src/app/app.c) and the [Home App contract](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/blob/main/docs/HOME-APPS.md). Full parity requires upstream support for both side snapshots and uninterrupted app updates during dual watch.

## Controls

| Key | Action |
|---|---|
| EXIT | Toggle pages on release. Hold 500 ms for Radio. During editing cancel. |
| UP / DOWN | APP_Step on either page |
| A/B | Select A from B using the firmware menu. No change on A. Firmware can refuse a change. |
| V/M | APP_SetChannelMode |
| = | Firmware monitor while held |
| MENU | Firmware menu via APPS_EXIT when installed as Home. In editor confirm. |
| Hold 1 or 2 | Edit KP or POST inline. Enter one or two digits for KP (4 saves as 04), exactly three for POST. MENU saves. Underscores show remaining slots. Cancel and restart to correct. |
| PTT | Firmware voice transmission. The current page stays visible. |

Stock main-screen holds 1 and 2 change step and side. The app receives base keys only. Use the firmware STEP menu and dedicated A/B instead. Short digits outside editing do nothing. Direct numeric tuning and stock shortcut mappings are unavailable here. During editing finish or cancel before changing channels.

SYS_Feature revision 1 tables INPUT, MENU and STORE supply unclaimed contact levels, settings and app storage. Without INPUT only short EXIT works for navigation and editing is unavailable. Without MENU use the radio menu for side selection and monitor is unavailable here. Missing or invalid records default to 00 and 000. Short legacy posts are padded with leading zeros. Four-digit posts display 000 until replaced. Check POST before saving either field because both are stored together. Only changed, confirmed settings are saved together. Firmware saves synchronously and limits saves to one per five seconds. FOUT keeps the draft and previous saved values. Retry MENU after five seconds with the receiver idle or EXIT to cancel. Persistent failure may mean unavailable app storage. Removing the app can erase its settings.

## Install and recover

1. On a spare radio already running compatible Open-UV5R-Mini 1.0.26, back up settings and channels first. Review [upstream instructions](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/blob/main/docs/MAKE-APPS.md).
2. In Chrome or Edge open [Make an app](https://megathelegend.github.io/Open-UV5R-Mini/remote.html#make). Open rally.c alone and Build. Connect the spare with the supported cable, review the installer warning, choose Build and install and follow the MENU restart prompt. The installer builds for the connected radio and allocates its app slot. rally.bin is the compiled module for inspection, never a firmware image or a raw flash input.
3. Open MENU → APPS → RALLY HOME (12-character firmware limit). Accept SET AS HOME with MENU or select it under MENU → SYSTEM → HOME APP.
4. Hold EXIT at power-on to bypass Home for one boot. Select NORMAL under HOME APP to disable. Remove through the Apps page if desired.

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

The live toolchain may change. Use matching archived files if hashes differ. Expected module SHA-256 is `c37e4beae66e97bf563a8a92fdfc1ec9d7c7fc31aad1e15fbc9f9a70fd7f9f3e`. Run `node build.mjs "$fw"` for only the module.

## Verification

Host tests use firmware headers and glyphs with test doubles for radio, keypad, display and storage. They check startup, navigation, the B warning and return to A, step dispatch, long and empty names, drawing bounds, idle redraws, RX and TX state changes, pixel restoration, unchanged emergency content, editing, cancellation, save failure, record reload and menu return.

**Pending on spare hardware** — install, restart and verify launch, verify the name on A and the KIES A prompt on B, exercise UP/DOWN and A/B on both pages, check lock, monitor, menu and boot bypass. Check both PTTs, refused TX, return to receive, real audio and squelch on both pages under authorized test conditions. Inspect flicker, timing, legibility, RX and TX colours and code visibility. Confirm edits survive power cycling and cancellation leaves flash unchanged. Verify NORMAL restores dual watch. No hardware testing has been performed.
