# SPDX-License-Identifier: MPL-2.0
"""Add the release's third-party notices and source links to a Windows kit.

Usage: python tools/package-tool-notices.py --setup HNS-Plus-Windows.zip
       --sources HNS-Plus-Tool-Sources-Build3.zip --output output.zip
Obtain both archives from the HNS Plus 208.1 release. No game dump is needed.
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import zipfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--setup", type=Path, required=True)
parser.add_argument("--sources", type=Path, required=True)
parser.add_argument("--output", type=Path, required=True)
args = parser.parse_args()
if args.output.resolve() in (args.setup.resolve(), args.sources.resolve()):
    parser.error("The output must be a separate archive")
if args.output.exists():
    parser.error("The output already exists")
expected_setup = "920956b45e62f76eaa7607e2e8095aa7f7a839383199f3ec6fc7649271931cf7"
expected_source = "f91c756ecb648ca368fc1f890993550c792b5ef341cc7a307e5607db201447fe"
def sha(path):
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()
if sha(args.setup) != expected_setup or sha(args.sources) != expected_source:
    parser.error("Input hashes differ from the audited build 3 archives")
prefix = "HNS-Plus-Tool-Sources-Build3/"
metadata = {"README.md", "component-sources.json", "binary-source-map.json",
            "source-archives.json", "dependency-versions.json",
            "upstream-binary-verification.json", "nuget-verification.json",
            "THIRD-PARTY-NOTICES-HNS.md"}
shutil.copyfile(args.setup, args.output)
with zipfile.ZipFile(args.sources) as src, zipfile.ZipFile(
        args.output, "a", zipfile.ZIP_DEFLATED, compresslevel=3) as out:
    for name in src.namelist():
        relative = name.removeprefix(prefix)
        if relative.startswith("notices/"):
            dest = "HNS-Plus/licenses/" + relative[len("notices/"):]
        elif relative in metadata:
            dest = "HNS-Plus/licenses/" + relative
        else:
            continue
        out.writestr(dest, src.read(name))
    out.writestr("HNS-Plus/licenses/SOURCE-DOWNLOADS.json", json.dumps({
        "SourceBundle": {
            "Url": "https://github.com/NITROBOZO/HNS-Plus/releases/download/"
                   "hns-208.1/HNS-Plus-Tool-Sources-Build3.zip",
            "Sha256": expected_source,
        },
        "HnsSource": "https://github.com/NITROBOZO/HNS-Plus/releases/download/"
                     "hns-208.1/HNS-Plus-Source-208.1.zip",
    }, indent=2).replace("\n", "\r\n"))
with zipfile.ZipFile(args.setup) as old, zipfile.ZipFile(args.output) as out:
    if out.testzip() is not None:
        raise RuntimeError("Archive integrity check failed")
    for name in old.namelist():
        a, b = old.getinfo(name), out.getinfo(name)
        if (a.CRC, a.file_size) != (b.CRC, b.file_size):
            raise RuntimeError("Original setup entry changed: " + name)
print("Preserved original setup entries and added notices", sha(args.output))
