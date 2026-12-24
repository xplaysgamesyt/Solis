#!/usr/bin/env python3
"""Download fixed upstream Linux packaging tool releases for GitHub Actions.

This is separate from the local Makefile; it neither installs software on a
console nor reads user data. Extract only the required native executable.
"""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path, PurePosixPath
import struct
import tarfile
import urllib.request
import zipfile

RELEASES = (
    # MakeROM 0.19.0 loses the minor version (Project_CTR issue #169).
    # 0.18.4 preserves it; keep exact CIA verification enabled.
    ("makerom", "3DSGuy/Project_CTR", "makerom-v0.18.4",
     "makerom-v0.18.4-ubuntu_x86_64.zip"),
    ("bannertool", "carstene1ns/3ds-bannertool", "1.2.3",
     "bannertool-1.2.3-linux.tar.gz"),
)
MAX_DOWNLOAD = 32 * 1024 * 1024


def fetch(url, *, api=False):
    headers = {"User-Agent": "Solis-CI-builder"}
    if api:
        headers["Accept"] = "application/vnd.github+json"
        headers["X-GitHub-Api-Version"] = "2022-11-28"
        if os.environ.get("GH_TOKEN"):
            headers["Authorization"] = "Bearer " + os.environ["GH_TOKEN"]
    with urllib.request.urlopen(urllib.request.Request(url, headers=headers), timeout=90) as response:
        data = response.read(MAX_DOWNLOAD + 1)
    if len(data) > MAX_DOWNLOAD:
        raise ValueError("Upstream response exceeds size limit")
    return data


def asset_for(release, name):
    matches = [a for a in release.get("assets", []) if a.get("name") == name]
    if len(matches) != 1:
        raise ValueError("Expected one upstream release asset: " + name)
    return matches[0]


def verify_download(data, asset):
    if len(data) != asset["size"]:
        raise ValueError("Upstream asset size mismatch")
    digest = asset.get("digest")
    if digest and digest != "sha256:" + hashlib.sha256(data).hexdigest():
        raise ValueError("Upstream asset digest mismatch")
    if not digest:
        print("Upstream release does not provide a digest; using the pinned HTTPS release asset.")


def executable_from(data, filename, tool):
    def desired(path):
        return PurePosixPath(path).name == tool

    if filename.endswith(".zip"):
        with zipfile.ZipFile(io.BytesIO(data)) as archive:
            members = [x for x in archive.infolist() if not x.is_dir() and desired(x.filename)]
            if len(members) != 1 or members[0].file_size > MAX_DOWNLOAD:
                raise ValueError("Unexpected ZIP executable layout")
            binary = archive.read(members[0])
    elif filename.endswith(".tar.gz"):
        with tarfile.open(fileobj=io.BytesIO(data), mode="r:gz") as archive:
            members = [x for x in archive.getmembers() if x.isfile() and desired(x.name)]
            if len(members) != 1 or members[0].size > MAX_DOWNLOAD:
                raise ValueError("Unexpected tar executable layout")
            binary = archive.extractfile(members[0]).read()
    else:
        raise ValueError("Unknown upstream archive format")
    if len(binary) < 64 or binary[:7] != b"\x7fELF\x02\x01\x01" or struct.unpack_from("<H", binary, 18)[0] != 62:
        raise ValueError("Expected a Linux x86-64 ELF tool")
    return binary


def install(output):
    output.mkdir(parents=True, exist_ok=True)
    for tool, repo, tag, asset_name in RELEASES:
        release = json.loads(fetch(f"https://api.github.com/repos/{repo}/releases/tags/{tag}", api=True))
        if release.get("tag_name") != tag or release.get("draft"):
            raise ValueError("Unexpected upstream release metadata")
        asset = asset_for(release, asset_name)
        url = f"https://github.com/{repo}/releases/download/{tag}/{asset_name}"
        if asset["browser_download_url"] != url:
            raise ValueError("Unexpected asset URL")
        data = fetch(url)
        verify_download(data, asset)
        binary = executable_from(data, asset_name, tool)
        destination = output / tool
        with destination.open("xb") as f:
            f.write(binary)
        destination.chmod(0o755)
        print(f"Prepared {tool} from {repo} {tag}: sha256 {hashlib.sha256(data).hexdigest()}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    install(parser.parse_args().output)
