"""Stage a pinned local Gen 41 ZIP in the unsigned APK before zipalign and signing."""
import hashlib
import io
import json
from pathlib import Path
import sys
import zipfile

ASSET = "assets/drivers/turnip-gen41-performance.zip"
SHA256 = "d333493a3d6895da72c3074cc9bf77f033bd4ea176e36c0abffeba9865c97ba8"


def verify(data):
    if hashlib.sha256(data).hexdigest() != SHA256:
        raise ValueError("Unexpected Gen 41 archive")
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        meta = json.loads(z.read("meta.json"))
        binary = z.read(meta["libraryName"])
        if binary[:5] != b"\x7fELF\x02" or binary[18:20] != b"\xb7\x00":
            raise ValueError("Not an ARM64 driver")


def stage(apk, archive):
    data = Path(archive).read_bytes()
    verify(data)
    with zipfile.ZipFile(apk, "r") as z:
        if ASSET in z.namelist():
            verify(z.read(ASSET))
            return
        if "AndroidManifest.xml" not in z.namelist() or b"APK Sig Block 42" in Path(apk).read_bytes()[max(0,z.start_dir-16):z.start_dir]:
            raise ValueError("Expected unsigned APK")
    with zipfile.ZipFile(apk, "a") as z:
        z.writestr(ASSET, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=1)
    with zipfile.ZipFile(apk) as z:
        verify(z.read(ASSET))


if __name__ == "__main__":
    stage(*sys.argv[1:])
