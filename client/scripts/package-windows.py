"""Copy Qt deployment plus recursively resolve MinGW DLL imports."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--toolchain", type=Path,
                        default=Path.home() / ".cache/rm-client-toolchain/msys64/ucrt64")
    args = parser.parse_args()
    prefix = args.toolchain
    binary = prefix / "bin"
    out = ROOT / "dist" / "RMTerminal"
    out.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    env["PATH"] = str(binary) + os.pathsep + env["PATH"]
    shutil.copy2(ROOT / "build" / "RMTerminal.exe", out)
    deploy = binary / "windeployqt6.exe"
    if not deploy.exists():
        deploy = binary / "windeployqt.exe"
    subprocess.run([str(deploy), "--release", "--no-translations",
                    "--no-system-d3d-compiler", "--no-opengl-sw", str(out / "RMTerminal.exe")],
                   env=env, check=True)
    available = {p.name.lower(): p for p in binary.glob("*.dll")}
    queue = [out / "RMTerminal.exe", *out.rglob("*.dll")]
    seen = set()
    imports = {}
    while queue:
        p = queue.pop()
        if p in seen:
            continue
        seen.add(p)
        result = subprocess.run([str(binary / "objdump.exe"), "-p", str(p)],
                                env=env, check=True, capture_output=True, text=True)
        names = re.findall(r"DLL Name:\s*(\S+)", result.stdout)
        imports[str(p.relative_to(out))] = names
        for name in names:
            source = available.get(name.lower())
            if source is not None:
                dest = out / source.name
                if not dest.exists():
                    shutil.copy2(source, dest)
                if dest not in seen:
                    queue.append(dest)
    # All package licenses are small, and include the transitive DLL dependencies.
    licenses = prefix / "share" / "licenses"
    if licenses.exists():
        shutil.copytree(licenses, out / "licenses", dirs_exist_ok=True)
    (out / "qt.conf").write_text("[Paths]\nPlugins=.\n", encoding="utf-8")
    (out / "dll-imports.json").write_text(json.dumps(imports, indent=2), encoding="utf-8")
    print(f"Packaged {len(seen)} PE files: {out}")


if __name__ == "__main__":
    main()
