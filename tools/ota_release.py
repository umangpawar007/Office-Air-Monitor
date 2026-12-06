"""Prepare an OTA release of the Waveshare build (see waveshare-esp32-s3-lcd-2/docs/sop.md section 7).

usage: python tools/ota_release.py <path/to/firmware.bin> <version, e.g. 0.4.2-ws>
Copies the image to waveshare-esp32-s3-lcd-2/releases/oam_ws_<version>_<sha16>.bin (Git-ignored) and prints the
retained MQTT payload for oam/office/ota/latest. Refuses if the version text is not inside the image.
"""
import hashlib, json, pathlib, shutil, sys

src, ver = pathlib.Path(sys.argv[1]), sys.argv[2]
data = src.read_bytes()
if ver.encode() not in data:
    sys.exit(f"version '{ver}' not found in {src} - did you raise OAM_FW_VERSION and rebuild?")
sha = hashlib.sha256(data).hexdigest()
out = pathlib.Path(__file__).resolve().parent.parent / "waveshare-esp32-s3-lcd-2" / "releases" / f"oam_ws_{ver}_{sha[:16]}.bin"
out.parent.mkdir(exist_ok=True)
shutil.copyfile(src, out)
print("release file :", out)
print("upload to    : HA /config/www/oam/  (File editor add-on)")
print("then publish : topic oam/office/ota/latest, retain on, payload:")
print(json.dumps({"v": ver, "url": f"/local/oam/{out.name}", "sha": sha, "size": len(data)}))
