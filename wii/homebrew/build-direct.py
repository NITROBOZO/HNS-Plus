"""Run with Python in a devkitPro shell with Wii, ARM, ppc-freetype, ppc-libvorbisidec, ppc-libpng, ppc-bzip2, git and make installed."""
import hashlib,io,zipfile,urllib.request,subprocess,shutil,tempfile
from pathlib import Path
home=Path(__file__).resolve().parent
raw=urllib.request.urlopen("https://codeload.github.com/AerialX/rawksd/zip/4ef79e2e234d7c2f19d030c2d9440852b5c73b7a",timeout=60).read()
if hashlib.sha256(raw).hexdigest()!="eac365ce73b07ff56b99ae1540f088dcfcb9847e540a035ef66d3c4a4294301c":raise RuntimeError("Unexpected upstream archive")
with tempfile.TemporaryDirectory(dir=home) as tmp:
    zipfile.ZipFile(io.BytesIO(raw)).extractall(tmp)
    root=next(Path(tmp).glob("rawksd-*"))
    subprocess.run(["git","apply","--whitespace=nowarn",str(home/"direct.patch")],cwd=root,check=True)
    subprocess.run(["make","-C","launcher","-j2"],cwd=root,check=True)
    (home.parent/"out").mkdir(exist_ok=True)
    shutil.copyfile(root/"launcher/launcher.dol", home.parent/"out/direct.dol")
