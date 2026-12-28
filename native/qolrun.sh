export PYTHONDONTWRITEBYTECODE=1
set -eu
cd "$(dirname "$0")"/HideNSeek
here=$PWD
tmp=$(mktemp -d)
echo "$tmp" > ../qol-temp.txt
cp -r src "$tmp/"
ln -s "$here/../../HideNSeek/devkitPPC" "$tmp/devkitPPC"
cd "$tmp/src"
export HNS_PRIVATE_WFC=1 HNS_CUPS=1
"$here/../../hns-venv/bin/python" make.py
cp -r bin "$here/src/"
python3 "$here/../../wc/native-asm.py"
sed -i 's/0x808DD400/0x817D0000/g' payload/mem.ld rmc.ld
"$here/../../hns-venv/bin/python" make.py
mkdir -p "$here/../qol-native"
cp -r bin "$here/../qol-native/"
