#!/usr/bin/env python3
"""Build oam_config.json (device secrets) from the Git-ignored config/secrets.local.json.

Usage:
  python tools/make_config.py                 -> src/firmware/data/oam_config.json  (then PlatformIO "Upload Filesystem Image")
  python tools/make_config.py E:/oam_config.json   -> straight onto the microSD card

The device imports the file into NVS on its next boot and deletes it. Never commit the output.
"""
import json, pathlib, sys

root = pathlib.Path(__file__).resolve().parents[1]
sec = json.loads((root / "config" / "secrets.local.json").read_text())
out = {
    "wifi": [{"ssid": w["ssid"], "password": w["password"]} for w in sec.get("wifi", []) if "<" not in w.get("password", "<")],
    "ha_host": sec["ha"]["url"].split("//")[-1].strip("/"),
}
tok = sec["ha"].get("token", "")
if tok and "<" not in tok:
    out["ha_token"] = tok
wh = sec["ha"].get("webhook_id", "").strip()
if not wh or "<" in wh:
    sys.exit("Nothing written: ha.webhook_id is missing in config/secrets.local.json.\n"
             "Use the same webhook_id as the Home Assistant bridge automation (see docs/sop.md, section 3).\n"
             "Without it a new device never appears in Home Assistant.")
out["ha_webhook"] = wh
dest = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else root / "src" / "firmware" / "data" / "oam_config.json"
dest.parent.mkdir(parents=True, exist_ok=True)
dest.write_text(json.dumps(out))
print(f"wrote {dest} ({len(out['wifi'])} Wi-Fi networks, HA token {'included' if 'ha_token' in out else 'missing'})")
