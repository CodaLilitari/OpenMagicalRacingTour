"""Build the Windows x64 setup window using the in-box .NET Framework compiler."""
from __future__ import annotations

import argparse
import os
from pathlib import Path
import struct
import subprocess
import tempfile

import build_dc as bd


def build(output, *, previews=False):
    if os.name != "nt":
        raise SystemExit("Build the optional Windows setup window on Windows x64.")
    csc = Path(os.environ["SystemRoot"]) / "Microsoft.NET/Framework64/v4.0.30319/csc.exe"
    if not csc.is_file():
        raise SystemExit("Windows x64 setup requires .NET Framework 4.8 and its C# compiler.")
    output = bd.external_folder(Path(output).absolute())
    target = output / "Setup.exe"
    if os.path.lexists(target) or (previews and os.path.lexists(output / "previews")):
        raise ValueError("Choose a fresh output folder outside any checkout.")
    source = Path(__file__).resolve().parents[1] / "launcher"
    with tempfile.TemporaryDirectory(prefix=".omrt-launcher-", dir=output) as temp:
        work = Path(temp)
        env = dict(os.environ, TEMP=temp, TMP=temp, TMPDIR=temp)

        def call(*args):
            subprocess.run(args, cwd=work, check=True, env=env, timeout=120)

        def compile_cs(name, *args):
            call(csc, "/nologo", "/warn:4", "/warnaserror", "/codepage:65001", "/platform:x64", "/optimize+",
                 "/out:" + name, "/r:System.Drawing.dll", "/r:System.Windows.Forms.dll",
                 "/r:System.Web.Extensions.dll", *args, source / "Artwork.cs", source / "Launcher.cs")

        compile_cs("Preview.exe", "/target:exe", "/main:Racing.Preview", source / "Preview.cs")
        call(work / "Preview.exe", "previews" if previews else "icons")
        sizes = (16, 24, 32, 48, 64, 128, 256)
        images = [(work / f"{size}.png").read_bytes() for size in sizes]
        # PNG entries in an ICO. A zero size byte means 256 pixels.
        with (work / "racing.ico").open("xb") as ico:
            ico.write(struct.pack("<HHH", 0, 1, len(images)))
            offset = 6 + 16 * len(images)
            for size, image in zip(sizes, images):
                ico.write(struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(image), offset))
                offset += len(image)
            for image in images:
                ico.write(image)

        compile_cs("Setup.exe", "/target:winexe", "/win32icon:racing.ico",
                   "/win32manifest:" + str(source / "Setup.manifest"))
        if previews:
            (work / "previews").rename(output / "previews")
        (work / "Setup.exe").rename(target)
    print(f"{target}  {bd.file_hash(target)}")
    return target


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--previews", action="store_true", help="Render demo screens with fictional filenames")
    args = parser.parse_args()
    build(args.output, previews=args.previews)
