"""Opt-in release checks and side-by-side installation. No persistent worker."""

from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path, PureWindowsPath
import re
import shutil
import ssl
import stat
import tempfile
import time
import urllib.parse
import urllib.request
import zipfile

import build_dc as bd

PROJECT = "OpenMagicalRacingTour"
REPOSITORY = "CodaLilitari/" + PROJECT
LATEST = "https://api.github.com/repos/" + REPOSITORY + "/releases/latest"
HOSTS = {"api.github.com", "github.com", "objects.githubusercontent.com", "release-assets.githubusercontent.com"}
MODES = ("off", "check", "stage")
LIMIT = 512 << 20
UI_ACTIONS = ("update-mode", "update-check", "update-start", "update-stage", "update-open")
DEVICE = re.compile(r"(?i)^(con|prn|aux|nul|com[1-9¹²³]|lpt[1-9¹²³])(?:\.|$)")


def version(tag):
    if not isinstance(tag, str) or not re.fullmatch(r"v(0|[1-9][0-9]{0,5})(\.(0|[1-9][0-9]{0,5})){2}", tag):
        raise ValueError("Expected a stable release tag")
    return tuple(int(x) for x in tag[1:].split("."))


def trusted(url):
    p = urllib.parse.urlsplit(url)
    if p.scheme != "https" or p.netloc not in HOSTS or p.fragment:
        raise ValueError("Unexpected update location")
    return url


class _Redirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return super().redirect_request(req, fp, code, msg, headers, trusted(newurl))


def fetch(url):
    req = urllib.request.Request(trusted(url), headers={"User-Agent": PROJECT + "-Setup",
                                                        "Accept": "application/vnd.github+json" if url == LATEST
                                                        else "application/octet-stream"})
    handler = urllib.request.HTTPSHandler(context=ssl.create_default_context())
    response = urllib.request.build_opener(_Redirect(), handler).open(req, timeout=12 if url == LATEST else 35)
    try:
        trusted(response.geturl())
        if response.status != 200:
            raise ValueError("Incomplete response from the release service")
    except Exception:
        response.close()
        raise
    return response


def archive_name(tag, full):
    version(tag)
    return f"{PROJECT}-{tag}-" + ("windows-x64-full.zip" if full else "source.zip")


def download_url(tag, full):
    return f"https://github.com/{REPOSITORY}/releases/download/{tag}/{archive_name(tag, full)}"


def latest(current, full):
    with fetch(LATEST) as response:
        encoded = response.read((2 << 20) + 1)
    if len(encoded) > 2 << 20:
        raise ValueError("Release description too large")
    release = json.loads(encoded)
    tag = release["tag_name"]
    if (release.get("draft") is not False or release.get("prerelease") is not False
            or version(tag) <= version(current)):
        return None
    files = [entry for entry in release["assets"] if entry.get("name") == archive_name(tag, full)]
    if len(files) != 1:
        raise ValueError("The complete release bundle is not available yet")
    asset = files[0]
    if (asset.get("state") != "uploaded" or type(asset.get("size")) is not int or not 0 < asset["size"] <= LIMIT
            or asset.get("browser_download_url") != download_url(tag, full)
            or not re.fullmatch(r"sha256:[a-f0-9]{64}", asset.get("digest") or "")):
        raise ValueError("The release asset or its SHA-256 digest could not be verified")
    return dict(tag=tag, bytes=asset["size"], digest=asset["digest"][7:])


def download(offer, full, archive):
    digest = hashlib.sha256()
    total = 0
    deadline = time.monotonic() + 900
    with fetch(download_url(offer["tag"], full)) as response, archive.open("xb") as out:
        while True:
            body = response.read(1 << 18)
            if not body:
                break
            total += len(body)
            if total > offer["bytes"] or time.monotonic() > deadline:
                raise ValueError("Unexpected download size or time limit exceeded")
            digest.update(body)
            out.write(body)
    if total != offer["bytes"] or digest.hexdigest() != offer["digest"]:
        raise ValueError("The download does not match the release. Your current files are intact.")


def folder_name(tag, full):
    version(tag)
    return f"{PROJECT}-Setup-{tag}" if full else f"{PROJECT}-{tag}-source"


def member_path(name, top):
    parts = name.split("/")
    if (len(parts) < 2 or parts[0] != top or len(name) > 246 or "\\" in name or ":" in name
            or any(not p or p.endswith((" ", ".")) or DEVICE.match(p) or PureWindowsPath(p).drive
                   or any(ord(c) < 32 or c in '<>"|?*' for c in p) for p in parts)):
        raise ValueError("Unexpected file path in the update")
    return Path(*parts)


def unpack(archive, work, top, full):
    names = set()
    total = 0
    with zipfile.ZipFile(archive) as z:
        files = z.infolist()
        if not files or len(files) > 8192:
            raise ValueError("Unexpected number of files")
        for entry in files:
            if entry.orig_filename != entry.filename:
                raise ValueError("Unexpected path normalization in update")
            rel = member_path(entry.filename, top)
            total += entry.file_size
            mode = stat.S_IFMT(entry.external_attr >> 16)
            if (mode not in (0, stat.S_IFREG) or entry.filename.casefold() in names
                    or entry.flag_bits & 1 or entry.is_dir() or total > (1 << 30)):
                raise ValueError("Unsupported update archive")
            names.add(entry.filename.casefold())
            dest = work / rel
            dest.parent.mkdir(exist_ok=True, parents=True)
            if dest.resolve() != dest:
                raise ValueError("Linked update path")
            with z.open(entry) as source, dest.open("xb") as out:
                shutil.copyfileobj(source, out, 256 << 10)
            if dest.stat().st_size != entry.file_size:
                raise ValueError("Truncated update")
            if os.name != "nt" and entry.external_attr >> 16 & 0o111:
                dest.chmod(0o755)
    package = work / top
    required = ["omrt-source.json", "tools/setup_player.py", "Setup.pyw", "tools/desktop.py"]
    if full:
        required += ["Setup.exe", "python/python.exe", "windows-x64.zip"]
    if not all((package / path).is_file() for path in required):
        raise ValueError("Incomplete update. Keep using your existing player.")
    return package


def contents(folder):
    digest = hashlib.sha256()
    for path in sorted(folder.rglob("*"), key=lambda p: p.relative_to(folder).as_posix()):
        if path.is_symlink() or path.resolve() != path:
            raise ValueError("Linked path in downloaded release")
        if path.parent == folder and path.name in {"omrt-last-player.json", "omrt-updates.json",
                                                     "omrt-staged-windows.json", "omrt-staged-source.json"}:
            continue
        if path.is_file():
            digest.update(path.relative_to(folder).as_posix().encode("utf-8") + b"\0")
            digest.update(bytes.fromhex(bd.file_hash(path)))
    return digest.hexdigest()


class Updater:
    def __init__(self, root, current):
        self.root = Path(root).resolve(strict=True)
        self.current = current
        self.full = (self.root / "Setup.exe").is_file() and (self.root / "windows-x64.zip").is_file()
        self.base = self.root.parent if (self.root / ".git").exists() else self.root
        self.prefs = self.base / "omrt-updates.json"
        self.proof = self.base / ("omrt-staged-" + ("windows" if self.full else "source") + ".json")

    def _file(self, path):
        if not os.path.lexists(path):
            return {}
        if path.is_symlink() or path.resolve() != path or not path.is_file() or path.stat().st_size > 4096:
            raise ValueError("Preserving an unexpected file at " + path.name)
        obj = json.loads(path.read_text("utf8"))
        expected = {"schema", "mode"} if path == self.prefs else {"schema", "release", "tree"}
        if (not isinstance(obj, dict) or set(obj) != expected or obj.get("schema") != 1
                or (path == self.prefs and obj.get("mode") not in MODES)
                or (path == self.proof and (not isinstance(obj.get("release"), dict)
                    or not re.fullmatch(r"[a-f0-9]{64}", obj.get("tree") or "")))):
            raise ValueError("Unrecognized update settings")
        return obj

    def _save(self, path, **data):
        self._file(path)
        bd.external_folder(self.base)
        with tempfile.TemporaryDirectory(dir=self.base) as work:
            f = Path(work) / "settings"
            f.write_text(json.dumps(dict(schema=1, **data), indent=2) + "\n", encoding="utf8")
            os.replace(f, path)

    def mode(self):
        mode = self._file(self.prefs).get("mode", "off")
        return mode if mode in MODES else "off"

    def target(self, offer):
        return self.root.parent / folder_name(offer["tag"], self.full)

    def verified(self, offer):
        folder = self.target(offer)
        proof = self._file(self.proof)
        return (proof.get("release") == offer and folder.is_dir() and not folder.is_symlink()
                and folder.resolve() == folder and proof.get("tree") == contents(folder))

    def stage(self, offer):
        parent = bd.external_folder(self.root.parent)
        dest = self.target(offer)
        if os.path.lexists(dest):
            if self.verified(offer):
                return
            raise ValueError("The target folder exists. Keep it and open it separately or choose a fresh location.")
        if shutil.disk_usage(parent).free < 3 * offer["bytes"] + (150 << 20):
            raise ValueError("Not enough space for a side-by-side update")
        with tempfile.TemporaryDirectory(prefix=".omrt-update-", dir=parent) as tmp:
            work = Path(tmp)
            zip_path = work / "download.zip"
            download(offer, self.full, zip_path)
            package = unpack(zip_path, work, dest.name, self.full)
            tree = contents(package)
            if os.path.lexists(dest):
                raise ValueError("The update folder changed. Existing files were preserved.")
            package.rename(dest)
            self._save(self.proof, release=offer, tree=tree)

    def run(self, action, mode="", tag="", digest=""):
        if action not in UI_ACTIONS:
            raise ValueError("Unknown update action")
        if action == "update-mode":
            if mode not in MODES:
                raise ValueError("Unknown update preference")
            self._save(self.prefs, mode=mode)
        mode = self.mode()
        result = dict(mode=mode, full=self.full, ready=False, tag="", digest="", size=0, path="")
        if action == "update-mode" or (action == "update-start" and mode == "off"):
            return result
        if action == "update-open":
            offer = self._file(self.proof).get("release")
            if (not offer or offer.get("tag") != tag or offer.get("digest") != digest
                    or version(tag) <= version(self.current) or not self.verified(offer)):
                raise ValueError("The staged copy changed. Open your existing player or check the release again.")
            return dict(result, ready=True, tag=tag, digest=digest, size=offer["bytes"], path=str(self.target(offer)))
        found = latest(self.current, self.full)
        if not found:
            return result
        if action == "update-stage" and (tag, digest) != (found["tag"], found["digest"]):
            raise ValueError("A different build is now available. Check again before downloading.")
        if action == "update-stage" or (action == "update-start" and mode == "stage"):
            self.stage(found)
        ready = self.verified(found)
        return dict(result, tag=found["tag"], digest=found["digest"], size=found["bytes"], ready=ready)
