#!/bin/bash
set -eu
cd "$(dirname "$0")"/..
root=$PWD
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cp -r src "$tmp/"
ln -s "$root/../../HideNSeek/devkitPPC" "$tmp/devkitPPC"
cd "$tmp/src"
mkdir -p bin
sed -i "s/cc_command.append('-O2')/cc_command += ['-O2','-DHNS_AUTO_PLATFORM']/" make.py
HNS_PRIVATE_WFC=1 HNS_CUPS=1 "$root/../../hns-venv/bin/python" -c 'import make; make.build(True)'
mkdir -p "$root/wii/out"
cp bin/Loader.bin "$root/wii/out/AutoLoader.bin"
cp bin/Loader.o "$root/wii/out/AutoLoader.o"
