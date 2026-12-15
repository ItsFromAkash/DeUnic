#!/usr/bin/env python3
import hashlib
import json
import pathlib
import subprocess
import sys
import tarfile
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parents[1]
DEST = ROOT / "third_party" / "cef"
BASE_URL = "https://cef-builds.spotifycdn.com"


def main() -> None:
    if len(sys.argv) != 2 or sys.argv[1] not in {"linux", "windows"}:
        raise SystemExit("Usage: download_cef.py linux|windows")
    key = "linux64" if sys.argv[1] == "linux" else "windows64"
    with urllib.request.urlopen(f"{BASE_URL}/index.json", timeout=120) as response:
        builds = json.load(response)[key]["versions"]
        stable = next((build for build in builds if build.get("channel") == "stable"), None)
    if stable is None:
        raise RuntimeError(f"No stable CEF build listed for {key}")
    package = next((item for item in stable.get("files", [])
                    if item.get("type") == "standard"), None)
    if package is None:
        raise RuntimeError(f"No standard CEF package listed for {stable.get('cef_version')}")

    archive = ROOT / "build" / package["name"]
    archive.parent.mkdir(parents=True, exist_ok=True)
    url = f"{BASE_URL}/{package['name']}"
    print(f"Downloading CEF {stable['cef_version']} ({key}) from Spotify's CEF CDN")
    subprocess.run(
        ["curl", "-L", "--fail", "--retry", "5", "--retry-all-errors",
        "--continue-at", "-", "--output", str(archive), url],
        check=True,
    )

    hasher = hashlib.sha1()
    with archive.open("rb") as downloaded:
        for chunk in iter(lambda: downloaded.read(1024 * 1024), b""):
            hasher.update(chunk)
    digest = hasher.hexdigest()
    if digest != package["sha1"]:
        archive.unlink()
        raise RuntimeError(f"CEF archive checksum mismatch: expected {package['sha1']}, got {digest}")

    DEST.mkdir(parents=True, exist_ok=True)
    with tarfile.open(archive, "r:*") as bundle:
        root = next(
            (member for member in bundle.getmembers()
                if member.name.endswith("/include/cef_app.h")),
            None,
        )
        if root is None:
            raise RuntimeError("CEF archive does not contain include/cef_app.h")
        prefix = root.name.removesuffix("include/cef_app.h")
        for member in bundle.getmembers():
            if not member.name.startswith(prefix):
                continue
            member.name = member.name[len(prefix):]
            if member.name:
                bundle.extract(member, DEST, filter="data")
    print(f"CEF installed at {DEST}")


if __name__ == "__main__":
    main()
