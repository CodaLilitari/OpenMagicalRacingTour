#!/usr/bin/env python3
"""One-command Android (arm64-v8a) APK build and packaging tool for OpenMagicalRacingTour.

    python3 tools/package_android.py game.gdi OUT_DIR --sdl-src /path/to/SDL3-3.4.2 [options]

Builds a private, locally signed Android `arm64-v8a` APK (`OpenMagicalRacingTour-arm64.apk`)
from your own verified Dreamcast US V1.001 disc image (.gdi or .chd) with `patches/katana-recomp/`
applied (OpenGL ES 3.0 renderer + multi-touch controls + Android SAF `.chd` disc picker).

Everything written to OUT_DIR stays OUTSIDE any Git checkout:

    OUT_DIR/OpenMagicalRacingTour-arm64.apk   signed arm64-v8a APK for sideloading
    OUT_DIR/options.txt                       optional overrides (--wide --scale 2 by default)
    OUT_DIR/README-Android.txt                quick-start install & .chd guide
    OUT_DIR/local-signing.keystore            auto-generated local signing key (unless --keystore given)

Keep OUT_DIR private: the APK contains code translated from your own Dreamcast disc.
Needs Python 3.10+, Git, JDK 17+ (`javac`, `keytool`), CMake/Ninja (to build SDL3 if needed),
Android SDK (`platforms/android-34`, `build-tools/34.0.0`, `ndk/*`), and SDL3 3.4.x source.
Standard library only.
"""

from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_dc  # noqa: E402
from disc_inputs import gdi_rows  # noqa: E402
import package_player  # noqa: E402

ANDROID_DIR = ROOT / "android"
APP_ID = "io.github.codalilitari.openmagicalracingtour"
PLAY_NAME = build_dc.PLAY_NAME
DISC_NAME = build_dc.DISC_NAME
DEFAULT_API = 26
APK_FILENAME = f"{PLAY_NAME}-arm64.apk"


class AndroidPackageError(RuntimeError):
    """Actionable error during Android APK build or packaging."""


def _run(cmd: list[str | Path], *, cwd: Path | None = None, env: dict[str, str] | None = None,
         timeout: int | None = None) -> None:
    print("+", " ".join(str(part) for part in cmd), flush=True)
    subprocess.run([str(part) for part in cmd], cwd=str(cwd) if cwd else None,
                   env=env, timeout=timeout, check=True)


def _version_key(name: str) -> tuple[int, ...]:
    nums = [int(part) for part in re.findall(r"\d+", name)]
    return tuple(nums) if nums else (0,)


def _exe(path: Path) -> Path:
    if os.name == "nt":
        for ext in (".exe", ".bat", ".cmd"):
            cand = path.with_suffix(ext)
            if cand.is_file():
                return cand
    return path


def find_android_sdk(explicit: Path | None = None) -> Path:
    candidates: list[Path] = []
    if explicit:
        candidates.append(explicit)
    for var in ("ANDROID_SDK_ROOT", "ANDROID_HOME"):
        val = os.environ.get(var)
        if val:
            candidates.append(Path(val))
    candidates.extend([
        Path("/opt/android-sdk"),
        Path.home() / "Android/Sdk",
        Path.home() / "Library/Android/sdk",
    ])
    local_app = os.environ.get("LOCALAPPDATA")
    if local_app:
        candidates.append(Path(local_app) / "Android/Sdk")

    for cand in candidates:
        p = cand.expanduser().resolve()
        if (p / "platforms").is_dir() and (p / "build-tools").is_dir():
            return p
    raise AndroidPackageError(
        "Android SDK not found. Pass --android-sdk or set ANDROID_SDK_ROOT (needs platforms/ and build-tools/)."
    )


def find_android_ndk(sdk: Path, explicit: Path | None = None) -> Path:
    candidates: list[Path] = []
    if explicit:
        candidates.append(explicit)
    for var in ("ANDROID_NDK_HOME", "ANDROID_NDK_ROOT", "NDK_HOME"):
        val = os.environ.get(var)
        if val:
            candidates.append(Path(val))
    ndk_parent = sdk / "ndk"
    if ndk_parent.is_dir():
        versions = sorted([p for p in ndk_parent.iterdir() if p.is_dir()],
                          key=lambda p: _version_key(p.name), reverse=True)
        candidates.extend(versions)
    if (sdk / "ndk-bundle").is_dir():
        candidates.append(sdk / "ndk-bundle")

    for cand in candidates:
        p = cand.expanduser().resolve()
        if (p / "build/cmake/android.toolchain.cmake").is_file():
            return p
    raise AndroidPackageError(
        f"Android NDK not found under {sdk / 'ndk'}. Install it with:\n"
        f"  sdkmanager --sdk_root={sdk} \"ndk;27.3.13750724\""
    )


def find_build_tools(sdk: Path) -> Path:
    parent = sdk / "build-tools"
    versions = sorted([p for p in parent.iterdir() if p.is_dir()],
                      key=lambda p: _version_key(p.name), reverse=True)
    for cand in versions:
        if _exe(cand / "aapt2").is_file() and _exe(cand / "d8").is_file() and _exe(cand / "apksigner").is_file():
            return cand
    raise AndroidPackageError(f"no usable Android build-tools (aapt2, d8, apksigner) found under {parent}")


def find_platform_jar(sdk: Path, min_api: int = 30) -> Path:
    parent = sdk / "platforms"
    versions = sorted([p for p in parent.iterdir() if p.is_dir() and p.name.startswith("android-")],
                      key=lambda p: _version_key(p.name), reverse=True)
    for cand in versions:
        api = _version_key(cand.name)[0]
        jar = cand / "android.jar"
        if api >= min_api and jar.is_file():
            return jar
    raise AndroidPackageError(f"no Android platform >= android-{min_api} found under {parent}")


def find_ndk_host_bin(ndk: Path) -> Path:
    prebuilt = ndk / "toolchains/llvm/prebuilt"
    if not prebuilt.is_dir():
        raise AndroidPackageError(f"NDK LLVM prebuilt directory missing: {prebuilt}")
    for host in ("linux-x86_64", "darwin-x86_64", "darwin-arm64", "windows-x86_64"):
        cand = prebuilt / host / "bin"
        if cand.is_dir():
            return cand
    for child in prebuilt.iterdir():
        if (child / "bin").is_dir():
            return child / "bin"
    raise AndroidPackageError(f"no LLVM toolchain bin directory found under {prebuilt}")


def find_sdl_src(explicit: Path | None = None) -> Path:
    candidates: list[Path] = []
    if explicit:
        candidates.append(explicit)
    env_src = os.environ.get("SDL3_SRC")
    if env_src:
        candidates.append(Path(env_src))
    for cand in candidates:
        p = cand.expanduser().resolve()
        if (p / "include/SDL3/SDL.h").is_file() and (
            p / "android-project/app/src/main/java/org/libsdl/app/SDLActivity.java"
        ).is_file():
            return p
    raise AndroidPackageError(
        "SDL3 source directory not found. Unpack SDL3-3.4.2.tar.gz from "
        "https://github.com/libsdl-org/SDL/releases and pass --sdl-src PATH (or set SDL3_SRC)."
    )


def ensure_sdl3_arm64(
    sdl_src: Path,
    ndk: Path,
    work: Path,
    *,
    prebuilt_sdl: Path | None = None,
    api: int = DEFAULT_API,
    jobs: int = 4,
) -> tuple[Path, Path | None]:
    """Return (libSDL3.so path, optional generated include-config dir)."""
    if prebuilt_sdl is not None:
        lib = prebuilt_sdl.resolve()
        if not lib.is_file():
            raise AndroidPackageError(f"prebuilt libSDL3.so not found: {lib}")
        cfg_dir = lib.parent / "include-config-release"
        return lib, (cfg_dir if cfg_dir.is_dir() else None)

    sibling_build = sdl_src.parent / "sdl3-build-arm64"
    if (sibling_build / "libSDL3.so").is_file():
        cfg_dir = sibling_build / "include-config-release"
        return sibling_build / "libSDL3.so", (cfg_dir if cfg_dir.is_dir() else None)

    cmake = shutil.which("cmake")
    if not cmake:
        raise AndroidPackageError("cmake is required to cross-compile libSDL3.so for Android (or pass --sdl-lib)")
    build_dir = work / "sdl3-build-arm64"
    build_dir.mkdir(parents=True, exist_ok=True)
    toolchain = ndk / "build/cmake/android.toolchain.cmake"
    cmd = [
        cmake, "-S", sdl_src, "-B", build_dir,
        f"-DCMAKE_TOOLCHAIN_FILE={toolchain}",
        "-DANDROID_ABI=arm64-v8a",
        f"-DANDROID_PLATFORM=android-{api}",
        "-DCMAKE_BUILD_TYPE=Release",
        "-DSDL_SHARED=ON",
        "-DSDL_STATIC=OFF",
        "-DSDL_TEST_LIBRARY=OFF",
        "-DCMAKE_SHARED_LINKER_FLAGS=-Wl,-z,max-page-size=16384",
    ]
    if shutil.which("ninja"):
        cmd[1:1] = ["-G", "Ninja"]
    _run(cmd)
    _run([cmake, "--build", build_dir, "-j", str(jobs)])
    lib = build_dir / "libSDL3.so"
    if not lib.is_file():
        raise AndroidPackageError(f"SDL3 build succeeded but {lib} was not created")
    cfg_dir = build_dir / "include-config-release"
    return lib, (cfg_dir if cfg_dir.is_dir() else None)


def c_string(text: str) -> str:
    out = []
    for byte in text.encode("utf-8"):
        out.append(f"\\{byte:03o}" if byte < 0x20 or byte >= 0x7F or byte in (0x22, 0x5C, 0x3F) else chr(byte))
    return '"' + "".join(out) + '"'


def build_libmain(
    boot: Path,
    toolkit: Path,
    work: Path,
    *,
    ndk_bin: Path,
    sdl_src: Path,
    sdl_lib: Path,
    sdl_cfg_dir: Path | None,
    api: int = DEFAULT_API,
    opt: str = "-O2",
    jobs: int = 4,
    baseline: bool = False,
    no_cleanroom: bool = False,
    strip: bool = True,
) -> Path:
    gen = work / "generated"
    gen.mkdir(parents=True, exist_ok=True)

    recomp_cmd: list[str | Path] = [
        sys.executable, "-I", "-B", toolkit / "tools/recompile.py",
        boot, "--out", gen, "--base", "0x8c010000", "--per-file", "300",
    ]
    native_sources: list[Path] = []
    if not baseline:
        flags = build_dc.native_build_flags(clean_room=not no_cleanroom)
        it = iter(flags)
        for tok in it:
            if tok == "--overrides":
                recomp_cmd.extend(["--overrides", next(it)])
            elif tok == "--native":
                native_sources.append(Path(next(it)))

    _run(recomp_cmd, cwd=work, timeout=180)

    clang = _exe(ndk_bin / f"aarch64-linux-android{api}-clang")
    if not clang.is_file():
        raise AndroidPackageError(f"NDK compiler not found: {clang}")

    chd = toolkit / "third_party/libchdr"
    chd_own_flags = [
        "-w",
        "-I", str(chd / "deps/lzma-26.02/include"),
        "-I", str(chd / "deps/miniz-3.1.2"),
        "-I", str(chd / "deps/zstd-1.6.0"),
    ]

    names = work / "play_names.c"
    names.write_text(
        "/* written by tools/package_android.py */\n"
        f"const char kr_play_name[] = {c_string(PLAY_NAME)};\n"
        f"const char kr_play_disc[] = {c_string(DISC_NAME)};\n",
        encoding="utf-8",
    )

    runtime_src = [p for p in sorted((toolkit / "runtime/src").glob("*.c")) if p.name != "kr_headless.c"]
    sources = (
        sorted(gen.glob("*.c"))
        + runtime_src
        + sorted((toolkit / "runtime/lib").glob("*.c"))
        + sorted((toolkit / "runtime/play").glob("*.c"))
        + native_sources
        + [chd / "unity.c", names]
    )

    common_flags = [
        "-std=c11", opt, "-fPIC",
        "-ffp-contract=off", "-fno-strict-aliasing",
        "-mbranch-protection=none",
        "-DKR_GLES=1", "-DKR_WITH_CHD", "-D_DEFAULT_SOURCE",
        "-I", str(toolkit / "runtime/include"),
        "-I", str(toolkit / "runtime/src"),
        "-I", str(toolkit / "runtime/play"),
        "-I", str(gen),
        "-I", str(chd / "include"),
        "-I", str(sdl_src / "include"),
    ]
    if sdl_cfg_dir is not None:
        common_flags.extend(["-I", str(sdl_cfg_dir)])

    obj_dir = work / "obj"
    obj_dir.mkdir(exist_ok=True)
    objects = {src: obj_dir / f"unit-{i}.o" for i, src in enumerate(sources)}

    def compile_one(src: Path) -> None:
        if src.parent == gen:
            extra = ["-w"]
        elif src.parent == chd:
            extra = chd_own_flags
        else:
            extra = ["-w"]
        subprocess.run([str(clang), *common_flags, *extra, "-c", str(src), "-o", str(objects[src])],
                       check=True, timeout=600)

    print(f"Cross-compiling {len(sources)} C files for arm64-v8a ({clang.name} {opt}, -j {jobs})...", flush=True)
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        futs = [pool.submit(compile_one, src) for src in sources]
        try:
            for fut in as_completed(futs):
                fut.result()
        finally:
            for fut in futs:
                fut.cancel()

    rsp = work / "objects.rsp"
    rsp.write_text("".join(f"{obj}\n" for obj in objects.values()), encoding="utf-8")

    libmain = work / "libmain.so"
    link_cmd = [
        clang, "-shared", f"@{rsp}",
        "-Wl,-z,max-page-size=16384",
        "-Wl,-soname,libmain.so",
        f"-L{sdl_lib.parent}", "-lSDL3",
        "-lz", "-lm", "-llog", "-landroid", "-lGLESv3", "-lEGL",
        "-o", libmain,
    ]
    _run(link_cmd, cwd=work, timeout=180)

    if strip:
        llvm_strip = _exe(ndk_bin / "llvm-strip")
        if llvm_strip.is_file():
            _run([llvm_strip, "--strip-unneeded", libmain])
    return libmain


def ensure_keystore(out_dir: Path, explicit: Path | None, alias: str, password: str) -> Path:
    if explicit is not None:
        ks = explicit.expanduser().resolve()
        if not ks.is_file():
            raise AndroidPackageError(f"keystore not found: {ks}")
        return ks
    ks = out_dir / "local-signing.keystore"
    if ks.is_file():
        return ks
    keytool = shutil.which("keytool")
    if not keytool:
        raise AndroidPackageError("keytool not found (install JDK 17+ or pass --keystore)")
    _run([
        keytool, "-genkeypair", "-v",
        "-keystore", ks,
        "-storetype", "PKCS12",
        "-alias", alias,
        "-keyalg", "RSA", "-keysize", "2048", "-validity", "10000",
        "-storepass:env", "OMRT_SIGN_PASS", "-keypass:env", "OMRT_SIGN_PASS",
        "-dname", "CN=OpenMagicalRacingTour Local,O=Local Build,C=US",
    ], env={**os.environ, "OMRT_SIGN_PASS": password})
    return ks


def assemble_and_sign_apk(
    *,
    work: Path,
    out_apk: Path,
    sdl_src: Path,
    sdl_lib: Path,
    libmain: Path,
    build_tools: Path,
    platform_jar: Path,
    keystore: Path,
    key_alias: str,
    key_pass: str,
    api: int = DEFAULT_API,
    strip_sdl: Path | None = None,
) -> Path:
    aapt2 = _exe(build_tools / "aapt2")
    d8 = _exe(build_tools / "d8")
    zipalign = _exe(build_tools / "zipalign")
    apksigner = _exe(build_tools / "apksigner")
    javac = shutil.which("javac")
    if not javac:
        raise AndroidPackageError("javac not found (install JDK 17+)")

    apk_stage = work / "apk"
    res_flat = apk_stage / "res.zip"
    gen_java = apk_stage / "gen-java"
    classes_dir = apk_stage / "classes"
    dex_dir = apk_stage / "dex"
    for d in (apk_stage, gen_java, classes_dir, dex_dir):
        d.mkdir(parents=True, exist_ok=True)

    # 1. Compile and link Android resources + Manifest.
    _run([aapt2, "compile", "--dir", ANDROID_DIR / "res", "-o", res_flat])
    base_apk = apk_stage / "base.apk"
    _run([
        aapt2, "link",
        "-o", base_apk,
        "-I", platform_jar,
        "--manifest", ANDROID_DIR / "AndroidManifest.xml",
        "--java", gen_java,
        "--min-sdk-version", str(api),
        "--target-sdk-version", "34",
        res_flat,
    ])

    # 2. Compile Java sources (SDL3 Android runtime + OpenMagicalRacingTourActivity + R.java).
    sdl_java_dir = sdl_src / "android-project/app/src/main/java/org/libsdl/app"
    java_sources = (
        sorted(sdl_java_dir.glob("*.java"))
        + sorted((ANDROID_DIR / "src").rglob("*.java"))
        + sorted(gen_java.rglob("*.java"))
    )
    if not java_sources:
        raise AndroidPackageError("no Java sources found for Android package")
    java_list = apk_stage / "java-sources.rsp"
    java_list.write_text("".join(f"{src}\n" for src in java_sources), encoding="utf-8")
    _run([
        javac, "--release", "8",
        "-classpath", platform_jar,
        "-d", classes_dir,
        f"@{java_list}",
    ])

    # 3. Dex compiled classes with d8.
    class_files = sorted(classes_dir.rglob("*.class"))
    _run([d8, "--min-api", str(api), "--lib", platform_jar, "--output", dex_dir, *class_files])
    dex_file = dex_dir / "classes.dex"
    if not dex_file.is_file():
        raise AndroidPackageError("d8 did not produce classes.dex")

    # 4. Strip a working copy of libSDL3.so so the APK stays compact.
    staged_sdl = apk_stage / "libSDL3.so"
    shutil.copy2(sdl_lib, staged_sdl)
    if strip_sdl and strip_sdl.is_file():
        _run([strip_sdl, "--strip-unneeded", staged_sdl])

    # 5. Pack classes.dex + native arm64-v8a libraries into unsigned APK.
    unsigned_apk = apk_stage / "unsigned.apk"
    shutil.copy2(base_apk, unsigned_apk)
    with zipfile.ZipFile(unsigned_apk, "a", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        zf.write(dex_file, "classes.dex")
        zf.write(staged_sdl, "lib/arm64-v8a/libSDL3.so")
        zf.write(libmain, "lib/arm64-v8a/libmain.so")

    # 6. Align and sign (APK Signature Scheme v1 + v2 + v3).
    aligned_apk = apk_stage / "aligned.apk"
    _run([zipalign, "-f", "4", unsigned_apk, aligned_apk])
    _run([
        apksigner, "sign",
        "--ks", keystore,
        "--ks-key-alias", key_alias,
        "--ks-pass", "env:OMRT_SIGN_PASS",
        "--key-pass", "env:OMRT_SIGN_PASS",
        "--v1-signing-enabled", "true",
        "--v2-signing-enabled", "true",
        "--v3-signing-enabled", "true",
        "--out", out_apk,
        aligned_apk,
    ], env={**os.environ, "OMRT_SIGN_PASS": key_pass})
    _run([apksigner, "verify", "--verbose", out_apk])
    return out_apk


def format_android_readme(*, apk_name: str, scale: int, wide: bool) -> str:
    res = f"{(854 if wide else 640) * scale} x {480 * scale}" + (" (16:9 widescreen)" if wide else " (4:3)")
    return (
        f"{PLAY_NAME} — Android (arm64-v8a) Private Build\n"
        f"{'=' * (len(PLAY_NAME) + 37)}\n\n"
        f"IMPORTANT: {apk_name} contains code translated from your own Dreamcast disc.\n"
        f"Keep it private and never upload or redistribute it.\n\n"
        f"How to install & play on Android (layout designed for Samsung Galaxy S24 Ultra):\n"
        f"  1. Copy {apk_name} to your phone (or run `adb install -r {apk_name}`).\n"
        f"  2. Copy your single-file Dreamcast .chd disc image to your phone's Downloads folder.\n"
        f"     Use the verified CHD if supplied. For GDI input, add --make-chd to the\n"
        f"     tools/package_android.py build. Direct conversion may ignore offsets and\n"
        f"     shift the last data track by 225 sectors (529,200 bytes) on this disc.\n"
        f"  3. Install and open {PLAY_NAME}. On first launch, tap your .chd file in the picker.\n"
        f"     (Alternatively, place the .chd in:\n"
        f"      Android/data/{APP_ID}/files/disc/)\n\n"
        f"Default configuration:\n"
        f"  - Video: {res}, OpenGL ES 3.0, fullscreen immersive landscape\n"
        f"  - Touch controls: Floating left analog thumbstick + A/B/X/Y + L / R HOP shoulders\n"
        f"    + slim top bar (START, GAS auto-accel toggle, SAVE, LOAD, DISC, HUD opacity)\n"
        f"  - Bluetooth / USB-C gamepads: Supported automatically; touch controls auto-hide\n"
        f"    on gamepad input. Tap to return to touch. Switching to a pad or leaving the app\n"
        f"    turns off auto-gas. Braking also suppresses auto-gas while held.\n\n"
        f"Saves & custom options (accessible over USB-C):\n"
        f"  Android/data/{APP_ID}/files/\n"
        f"    saves/A1.bin     Dreamcast VMU saves\n"
        f"    states/          Quick save states (SAVE / LOAD top-bar buttons)\n"
        f"    options.txt      Optional overrides (e.g. --scale 3, --msaa 4, --no-touch)\n"
        f"    textures/        Optional Windows texture pack (enable with `--textures textures`)\n"
        f"    last-run.log     Startup and runtime diagnostics\n"
    )


def stage_gdi(gdi: Path, stage: Path, output: Path) -> Path:
    """Normalize track offsets in a new, private directory without writing through links."""
    try:
        rows = gdi_rows(gdi)
    except ValueError as exc:
        raise AndroidPackageError(str(exc)) from exc
    if output.resolve() == gdi.resolve() or (output.exists() and output.samefile(gdi)):
        raise AndroidPackageError("CHD output would replace the input GDI")
    out_lines = [str(len(rows))]
    for index, (num, lba, ctrl, sec, src, off) in enumerate(rows, 1):
        if output.resolve() == src or (output.exists() and output.samefile(src)):
            raise AndroidPackageError(f"CHD output would replace input track {index}")
        # Slices of a shared BIN end where the next slice begins.
        size = src.stat().st_size
        end = min((row[5] for row in rows if row[4] == src and row[5] > off), default=size)
        dst = stage / f"track{index:02d}.bin"
        if off == 0 and end == size:
            try:
                dst.symlink_to(src)
            except OSError:
                with src.open("rb") as fi, dst.open("xb") as fo:
                    shutil.copyfileobj(fi, fo, length=4 << 20)
        else:
            with src.open("rb") as fi, dst.open("xb") as fo:
                fi.seek(off)
                remaining = end - off
                while remaining:
                    data = fi.read(min(remaining, 4 << 20))
                    if not data:
                        raise AndroidPackageError(f"track {index} changed during conversion")
                    fo.write(data)
                    remaining -= len(data)
        out_lines.append(f"{num} {lba} {ctrl} {sec} {dst.name} 0")
    staged_gdi = stage / "game.gdi"
    staged_gdi.write_text("\n".join(out_lines) + "\n", encoding="utf-8")
    return staged_gdi


def build_chd_from_gdi(gdi: Path, out_chd: Path, work: Path, *, tools: Path | None = None) -> Path:
    """Stage zero-offset tracks afresh. Replace a prior CHD only after verification."""
    chdman = shutil.which("chdman")
    if not chdman:
        raise AndroidPackageError("chdman not found (install mame-tools to use --make-chd)")
    work.mkdir(parents=True, exist_ok=True)
    out_chd.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="chd-gdi-", dir=work) as stage:
        staged_gdi = stage_gdi(gdi, Path(stage), out_chd)
        # Keep the temporary image on the destination filesystem for atomic replacement.
        with tempfile.TemporaryDirectory(prefix=".chd-out-", dir=out_chd.parent) as dest:
            candidate = Path(dest) / "disc.chd"
            _run([chdman, "createcd", "-i", staged_gdi, "-o", candidate, "-np", "1"])
            _run([chdman, "verify", "-i", candidate])
            if tools is not None:
                build_dc.verified_boot(candidate, tools, Path(dest))
            candidate.replace(out_chd)
    return out_chd


def package_android(
    image: Path,
    out_dir: Path,
    *,
    sdl_src: Path | None = None,
    sdl_lib: Path | None = None,
    android_sdk: Path | None = None,
    android_ndk: Path | None = None,
    keystore: Path | None = None,
    key_alias: str = "omrtlocal",
    key_pass: str = "omrtlocal",
    api: int = DEFAULT_API,
    opt: str = "-O2",
    jobs: int = 4,
    keep_build: bool = False,
    baseline: bool = False,
    no_cleanroom: bool = False,
    install: bool = False,
    make_chd: bool = False,
) -> Path:
    if jobs < 1:
        raise AndroidPackageError(f"jobs must be >= 1, got {jobs}")
    image = image.resolve()
    if not image.is_file():
        raise AndroidPackageError(f"Dreamcast disc image not found: {image}")
    if image.suffix.lower() not in (".gdi", ".chd"):
        raise AndroidPackageError(f"expected a .gdi or .chd Dreamcast image, got {image.name}")

    out = package_player.outside_checkouts(out_dir)
    sdk = find_android_sdk(android_sdk)
    ndk = find_android_ndk(sdk, android_ndk)
    ndk_bin = find_ndk_host_bin(ndk)
    build_tools = find_build_tools(sdk)
    platform_jar = find_platform_jar(sdk)
    sdl_root = find_sdl_src(sdl_src)
    ks = ensure_keystore(out, keystore, key_alias, key_pass)

    if keep_build:
        work = build_dc.work_subdir(out, ".android-build-work")
        temp_ctx = None
    else:
        temp_ctx = tempfile.TemporaryDirectory(prefix=".omrt-android-", dir=out)
        work = Path(temp_ctx.name)

    try:
        toolkit = build_dc.patched_toolkit(work)
        boot = build_dc.verified_boot(image, toolkit / "tools", work)
        # The C generator, Java compiler and dexer consume whole directories.
        # Stale outputs from an earlier mode must never enter a new package.
        if keep_build:
            work = Path(tempfile.mkdtemp(prefix="run-", dir=work))
        lib_sdl, sdl_cfg_dir = ensure_sdl3_arm64(sdl_root, ndk, work, prebuilt_sdl=sdl_lib, api=api, jobs=jobs)
        libmain = build_libmain(
            boot, toolkit, work,
            ndk_bin=ndk_bin, sdl_src=sdl_root, sdl_lib=lib_sdl, sdl_cfg_dir=sdl_cfg_dir,
            api=api, opt=opt, jobs=jobs, baseline=baseline, no_cleanroom=no_cleanroom,
        )

        out_apk = out / APK_FILENAME
        assemble_and_sign_apk(
            work=work,
            out_apk=out_apk,
            sdl_src=sdl_root,
            sdl_lib=lib_sdl,
            libmain=libmain,
            build_tools=build_tools,
            platform_jar=platform_jar,
            keystore=ks,
            key_alias=key_alias,
            key_pass=key_pass,
            api=api,
            strip_sdl=_exe(ndk_bin / "llvm-strip"),
        )

        # Write sample options.txt and quick-start README.
        (out / "options.txt").write_text(
            f"# {PLAY_NAME} Android options (copy to Android/data/{APP_ID}/files/options.txt to override defaults)\n"
            "--wide\n"
            "--scale 2\n"
            "# --msaa 2\n"
            "# --textures textures\n"
            "# --no-touch\n",
            encoding="utf-8",
        )
        (out / "README-Android.txt").write_text(
            format_android_readme(apk_name=out_apk.name, scale=2, wide=True),
            encoding="utf-8",
        )

        if make_chd:
            if image.suffix.lower() == ".chd":
                target = out / "MagicalRacingTour.chd"
                if not (target.exists() and image.samefile(target)):
                    with tempfile.TemporaryDirectory(prefix=".chd-copy-", dir=out) as dest:
                        staged = Path(dest) / "disc.chd"
                        shutil.copy2(image, staged)
                        staged.replace(target)
            else:
                build_chd_from_gdi(image, out / "MagicalRacingTour.chd", work, tools=toolkit / "tools")

        if install:
            adb = _exe(sdk / "platform-tools/adb")
            if not adb.is_file():
                raise AndroidPackageError(f"adb not found at {adb}")
            _run([adb, "install", "-r", out_apk])

        size_mb = out_apk.stat().st_size / (1024 * 1024)
        print(
            f"\nAndroid APK ready in {out}:\n"
            f"  APK:     {out_apk} ({size_mb:.1f} MiB, arm64-v8a, signed v2/v3)\n"
            f"  App ID:  {APP_ID}\n"
            f"  Install: adb install -r {out_apk}",
            flush=True,
        )
        return out_apk
    finally:
        if temp_ctx is not None:
            temp_ctx.cleanup()


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("image", type=Path, help="Dreamcast US V1.001 .gdi or .chd image")
    parser.add_argument("out_dir", type=Path, help="Output folder OUTSIDE any Git checkout")
    parser.add_argument("--sdl-src", type=Path, help="Unpacked SDL3 3.4.x source folder (or set SDL3_SRC)")
    parser.add_argument("--sdl-lib", type=Path, help="Optional prebuilt arm64-v8a libSDL3.so")
    parser.add_argument("--android-sdk", type=Path, help="Android SDK root (or ANDROID_SDK_ROOT)")
    parser.add_argument("--android-ndk", type=Path, help="Android NDK root (or ANDROID_NDK_HOME)")
    parser.add_argument("--keystore", type=Path, help="Optional PKCS12/JKS keystore for signing")
    parser.add_argument("--key-alias", default="omrtlocal", help="Keystore alias (default: omrtlocal)")
    parser.add_argument("--key-pass", default="omrtlocal", help="Keystore & key password (default: omrtlocal)")
    parser.add_argument("--api", type=int, default=DEFAULT_API, help=f"Android minSdk / NDK API level (default: {DEFAULT_API})")
    parser.add_argument("--opt", default="-O2", choices=("-O1", "-O2", "-O3"), help="C optimisation level (default: -O2)")
    parser.add_argument("-j", "--jobs", type=int, default=min(8, os.cpu_count() or 1), help="Parallel compile jobs")
    parser.add_argument("--keep-build", action="store_true", help="Keep intermediate build files under OUT_DIR/.android-build-work")
    parser.add_argument("--baseline", action="store_true", help="Build everything as it is on the disc, without native/ or cleanroom/")
    parser.add_argument("--no-cleanroom", action="store_true", help="Keep the camera from the disc")
    parser.add_argument("--make-chd", action="store_true",
                        help="Also build a verified single-file MagicalRacingTour.chd in OUT_DIR using chdman")
    parser.add_argument("--install", action="store_true", help="Install onto connected device via `adb install -r`")
    args = parser.parse_args(argv)
    try:
        package_android(
            args.image,
            args.out_dir,
            sdl_src=args.sdl_src,
            sdl_lib=args.sdl_lib,
            android_sdk=args.android_sdk,
            android_ndk=args.android_ndk,
            keystore=args.keystore,
            key_alias=args.key_alias,
            key_pass=args.key_pass,
            api=args.api,
            opt=args.opt,
            jobs=args.jobs,
            keep_build=args.keep_build,
            baseline=args.baseline,
            no_cleanroom=args.no_cleanroom,
            install=args.install,
            make_chd=args.make_chd,
        )
        return 0
    except (AndroidPackageError, package_player.PackageError, subprocess.SubprocessError, OSError, ValueError) as exc:
        print(f"package_android: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
