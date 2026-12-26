# HNS Plus

**HNS Plus is an unofficial fork of [CLF78’s HideNSeek](https://github.com/CLF78/HideNSeek).** CLF78 created the original Mario Kart Wii mod. HNS Plus is maintained independently.

This fork adds quality-of-life improvements and a private server that lets you play without importing a Wii NAND.

[Download HNS Plus Launcher](https://github.com/NITROBOZO/HNS-Plus-Launcher/releases/latest) · [Mod downloads](https://github.com/NITROBOZO/HNS-Plus/releases/latest) · [Original HideNSeek](https://github.com/CLF78/HideNSeek)

HNS Plus is a fork of CLF78’s Mario Kart Wii HideNSeek mod. The PAL build connects to BOZO WFC. You still need your own game dump. Dolphin and WiiCompiled create local save data.

## Play

- **Windows** — Install the [launcher](https://github.com/NITROBOZO/HNS-Plus-Launcher), select a clean PAL RMCP01 ISO or WBFS, and choose WiiCompiled or Dolphin.
- **Dolphin with Riivolution** — Extract the Riivolution ZIP, right-click your PAL game, choose Start with Riivolution Patches and open `riivolution/HNS-Plus.xml`. Enable HNS Plus. Use the same build as your friends.

## Changes

- Scroll through console cups. Press + or Start to switch between races and five-row arena pages.
- Random voting includes races and arenas. Change or randomize your character and vehicle in a friend room.
- Enable Showdown in room messages to reveal everyone on the minimap during the last minute.
- Use Hybrid drift, My Stuff and optional launcher-managed patches.

## Build the PAL client code

Use devkitPPC r33 in `devkitPPC/` and Python 3 with pyelftools. From the repository root in a POSIX shell, run

```sh
cd src
HNS_PRIVATE_WFC=1 HNS_CUPS=1 python3 make.py
```

This produces `bin/Loader.bin` and `bin/HideNSeekP.bin`. To test changes, replace the matching files under `hns/` and `hns/hns/` in an extracted release. The generated course catalog is checked in. Rebuilding the catalog and UI from scratch requires the original course packs and the development folder layout used by the scripts in `tools/`.

This repository contains the client mod. The [launcher](https://github.com/NITROBOZO/HNS-Plus-Launcher) has its own source and release cycle. Server administration and credentials are separate.

## Credits and licenses

- [CLF78 and HideNSeek contributors](https://github.com/CLF78/HideNSeek) — [MPL 2.0](LICENSE), [upstream instructions](UPSTREAM-README.md).
- [WiiLink WFC](https://wfc.wiilink.ca) — online communications, [integration notice](BUILD-NOTICE.txt) and [license](PRIVATE-WFC-LICENSE).
- MelgMKW and Pulsar contributors — [MIT license](PULSAR-LICENSE.txt).
- Ismy, CLF78 and Ro via [Retro Rewind](https://github.com/Retro-Rewind-Team/rr-pulsar) — [Hybrid drift license](HYBRID-LICENSE.txt).

## Release source and licensing audit

See the [source verification and licensing audit](docs/licensing/LICENSE-AUDIT.md). The [HNS Plus 208.1 release](https://github.com/NITROBOZO/HNS-Plus/releases/tag/hns-208.1) includes the matching supplemental source archive and binary hashes. The [tool source supplement](docs/licensing/TOOL-SOURCE-REMEDIATION.md) supplies the missing third-party sources and notices. Asset permissions remain separately recorded in the audit.
