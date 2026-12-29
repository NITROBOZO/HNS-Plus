#!/bin/bash
set -eu
cd "$(dirname "$0")"/..
root=$PWD
out="$root/wii/out"
extra=""
if [ "${1:-}" = standalone ]; then
    out="$root/wii/dolphin/standalone"
    extra="'-DHNS_DOLPHIN_DIRECT',"
fi
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cp -r src "$tmp/"
ln -s "$root/../../HideNSeek/devkitPPC" "$tmp/devkitPPC"
cp wii/dolphin/{cache,slots}.h wii/mystuff.h wii/stock_parts.h "$tmp/src/include/"
cp wii/loose_bridge.h "$tmp/src/include/"
cp wii/transfer.c "$tmp/src/payload/main/"
cp wii/vendor/sha256.h "$tmp/src/include/"
cp wii/vendor/sha256.c "$tmp/src/payload/main/"
cp wii/vendor/monocypher.h "$tmp/src/include/"
cd "$tmp/src"
# Compile only the authenticated encryption implementation and dependencies.
gcc=../devkitPPC/bin/powerpc-eabi-gcc
python3 "$root/wii/make_loose.py" "$gcc" "$root/wii"
"$gcc" -DBLAKE2_NO_UNROLLING -Os -ffunction-sections -fdata-sections -ffreestanding -c "$root/wii/vendor/monocypher.c" -o crypto.o
../devkitPPC/bin/powerpc-eabi-ld -r --gc-sections -u crypto_blake2b -u crypto_x25519 -u crypto_wipe -u crypto_aead_lock -u crypto_aead_unlock crypto.o -o aead.o
sed -i "s/cc_command += filelist/cc_command += filelist\n        if not isBootStrap: cc_command += [$extra'-DHNS_WII_TRANSFER','-ffreestanding','-I..\/devkitPPC\/powerpc-eabi\/include','-I..\/devkitPPC\/lib\/gcc\/powerpc-eabi\/' + os.popen(gcc + ' -dumpversion').read().strip() + '\/include','aead.o']/" make.py
HNS_PRIVATE_WFC=1 HNS_CUPS=1 "$root/../../hns-venv/bin/python" make.py
mkdir -p "$out"
cp loose.bin loose.elf include/loose_meta.h bin/* "$out/"
