# HNS Plus

**HNS Plus is an unofficial fork of [CLF78â€™s HideNSeek](https://github.com/CLF78/HideNSeek).** CLF78 created the original Mario Kart Wii mod. HNS Plus is maintained independently.

This fork adds quality-of-life improvements and a private server that lets you play without importing a Wii NAND.

[Download HNS Plus Launcher](https://github.com/NITROBOZO/HNS-Plus-Launcher/releases/latest) Â· [Mod downloads](https://github.com/NITROBOZO/HNS-Plus/releases/latest) Â· [Original HideNSeek](https://github.com/CLF78/HideNSeek)

HNS Plus is a fork of CLF78â€™s Mario Kart Wii HideNSeek mod. The PAL build connects to BOZO WFC. You still need your own game dump. Dolphin and WiiCompiled create local save data.

## Play

- **Windows** â€” Install the [launcher](https://github.com/NITROBOZO/HNS-Plus-Launcher), select a clean PAL RMCP01 ISO or WBFS, and choose WiiCompiled or Dolphin.
- **Standalone Wii and Dolphin** — Follow the HNS Plus 212 instructions below.

## Changes

- Scroll through console cups. Press + or Start to switch between races and five-row arena pages.
- Random voting includes races and arenas. Change or randomize your character and vehicle in a friend room.
- Enable Showdown in Settings > Froom to reveal everyone on the minimap during the last minute.
- Use Hybrid drift, My Stuff and optional launcher-managed patches.

## HNS Plus 212

Use Settings > Online > Skin sharing to choose Off or Share & receive. The room rules preview before voting is read-only. Use matching builds for lobby chat and on-demand skin sharing. The host waits up to 12 seconds after voting for skin confirmations. Sharing is optional. Share Skins sends selected custom models and your profile identifier to BOZO WFC for other players to download. Only share models you have permission to share.

- [Standalone Wii and Dolphin ZIP](https://github.com/NITROBOZO/HNS-Plus/releases/download/hns-212.0/HNS-Plus-Riivolution-Wii-Dolphin.zip) includes the Homebrew Channel app. Use a PAL RMCP01 disc on Wii or your own PAL dump in Dolphin. Riivolution automatically detects Wii or Dolphin. Choose Base, My Stuff or Share Skins. In Dolphin, set SD Root to the extracted folder.
- On Wii, extract to a FAT32 SD or USB root. Preserve hnsWii/auto.bin when updating. The Homebrew Channel app can launch the disc directly. Use Left/Right for My Stuff and A to play.
- WheelWizard 1.2.23 uses the managed HNS-Plus-Riivolution.zip and WiiCompiled build 11. Keep the launcher open during play for skin sync. The Windows setup uses your own game image.

## Previous releases

### Release 209.1

Update Dolphin or select build 7 in the launcher's WiiCompiled settings. Build 6 remains compatible with room protocol 209. This update checks the correct peer before reporting a track mismatch and restores missing speedometer textures. Run `python3 tools/test-track.py /path/to/native/src/bin` from the PAL checkout to test both payloads.

## Protocol 209

Use the same online version on all clients. WiiCompiled build 6 and the PAL 209 mod add a settings menu with persistent preferences. Set host rules under Froom before starting. Automatic race counts are four for 5 minutes, two for 10 minutes and one for 1 hour. Fixed counts override the timer. Hosts can also restrict brake drifting and Mii heads. Personal settings remain separate from host rules.

## Build the PAL client code

Use devkitPPC r33 in `devkitPPC/` and Python 3 with pyelftools. From the repository root in a POSIX shell, run

```sh
cd src
HNS_PRIVATE_WFC=1 HNS_CUPS=1 python3 make.py
```

This produces `bin/Loader.bin` and `bin/HideNSeekP.bin`. To test changes, replace the matching files under `hns/` and `hns/hns/` in an extracted release. The generated course catalog is checked in. Rebuilding the catalog and UI from scratch requires the original course packs and the development folder layout used by the scripts in `tools/`.

This repository contains the client mod. The [launcher](https://github.com/NITROBOZO/HNS-Plus-Launcher) has its own source and release cycle. Server administration and credentials are separate.

## WiiCompiled build 7

Use a separate clean checkout with the same devkitPPC toolchain. Install pyelftools and unicorn. From src run the following to prepare the fixed-address variant once in that checkout.

```sh
python3 ../tools/native-asm.py
sed -i 's/0x808DD400/0x817D0000/g' payload/mem.ld rmc.ld
HNS_PRIVATE_WFC=1 HNS_CUPS=1 python3 make.py
python3 ../tools/capture-native.py .
```

Use Code.pul and callbacks.txt in the Windows setup archive under HNS-Plus/build/hns. The installer contains the native runtime and builds from your own PAL game. From a regular PAL checkout run python3 tools/test-settings.py /path/to/native/src/bin to test both payloads. To rebuild the UI set HNS_RR_UI to your local Retro Rewind 6.13.4 UIAssets.szs with RaceAssets.szs alongside it. Run python3 tools/settings-ui.py path/to/208.1/hns/UI/Patch.szs Patch.szs.

The existing [tool source supplement](https://github.com/NITROBOZO/HNS-Plus/releases/download/hns-208.1/HNS-Plus-Tool-Sources-Build3.zip) covers the unchanged bundled tools. See the [208.1 source release](https://github.com/NITROBOZO/HNS-Plus/releases/tag/hns-208.1) for the unchanged regional and WFC components.

## Credits and licenses

- Retro Rewind Team and Pulsar contributors for settings and HUD behavior, and Pablo Stebler and mkw-sp for the [input viewer](LICENSE-input-viewer.txt).

- [CLF78 and HideNSeek contributors](https://github.com/CLF78/HideNSeek) â€” [MPL 2.0](LICENSE), [upstream instructions](UPSTREAM-README.md).
- [WiiLink WFC](https://wfc.wiilink.ca) â€” online communications, [integration notice](BUILD-NOTICE.txt) and [license](PRIVATE-WFC-LICENSE).
- MelgMKW and Pulsar contributors â€” [MIT license](PULSAR-LICENSE.txt).
- Ismy, CLF78 and Ro via [Retro Rewind](https://github.com/Retro-Rewind-Team/rr-pulsar) â€” [Hybrid drift license](HYBRID-LICENSE.txt).

## Release source and licensing audit

See the [source verification and licensing audit](docs/licensing/LICENSE-AUDIT.md). The [HNS Plus 208.1 release](https://github.com/NITROBOZO/HNS-Plus/releases/tag/hns-208.1) includes the matching supplemental source archive and binary hashes. The [tool source supplement](docs/licensing/TOOL-SOURCE-REMEDIATION.md) supplies the missing third-party sources and notices. Asset permissions remain separately recorded in the audit.
