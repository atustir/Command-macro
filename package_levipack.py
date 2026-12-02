#!/usr/bin/env python3
"""Build a .levipack: a zip with manifest.json and the native library at the top level.

    python3 scripts/package_levipack.py --library path/to/libCommandMacro.so \
            --manifest manifest.json --output dist/CommandMacro.levipack
"""
import argparse, json, pathlib, sys, zipfile

p = argparse.ArgumentParser()
p.add_argument("--library", required=True)
p.add_argument("--manifest", required=True)
p.add_argument("--output", required=True)
p.add_argument("--version", help="override the version written into the packaged manifest")
p.add_argument("--icon", help="optional icon.png to include")
a = p.parse_args()

lib = pathlib.Path(a.library)
if not lib.is_file():
    sys.exit(f"library not found: {lib}")

manifest = json.loads(pathlib.Path(a.manifest).read_text(encoding="utf-8"))
if a.version:
    manifest["version"] = a.version

# The "entry" field must name the file we put in the archive.
if manifest.get("entry") != lib.name:
    sys.exit(f'manifest "entry" is {manifest.get("entry")!r} but the library is {lib.name!r}')

out = pathlib.Path(a.output)
out.parent.mkdir(parents=True, exist_ok=True)

with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
    z.writestr("manifest.json", json.dumps(manifest, indent=2) + "\n")
    z.write(lib, lib.name)
    if a.icon:
        z.write(a.icon, "icon.png")

print(f"wrote {out} ({out.stat().st_size} bytes)")
with zipfile.ZipFile(out) as z:
    for n in z.namelist():
        print("  ", n)
