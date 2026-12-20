"""Generate a clangd database and check the native Sonix source set on macOS."""

import json
import os
import shlex
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

DATABASE = Path("compile_commands.json")
REPORT = Path("build_macos/audit.log")


def generate(cc, cxx, flags, gb_flags, *sources):
    common = shlex.split(flags)
    cpp = [cxx, *common, *shlex.split(gb_flags)]
    c = [cc, *common]
    entries = []
    for source in sources:
        compiler = cpp if source.endswith(".cpp") else c
        output = "build_macos/" + os.path.splitext(source)[0] + (".opp" if source.endswith(".cpp") else ".o")
        entries.append({
            "directory": os.getcwd(),
            "file": source,
            "arguments": [*compiler, "-MMD", "-MP", "-c", source, "-o", output],
        })
    data = json.dumps(entries, indent=2) + "\n"
    if not DATABASE.exists() or DATABASE.read_text() != data:
        DATABASE.write_text(data)
        print(f"Generated {DATABASE} for {len(entries)} files.")


def check(entry):
    args = entry["arguments"]
    flags = args[:args.index("-MMD")]
    result = subprocess.run(
        [*flags, "-fsyntax-only", entry["file"]],
        cwd=entry["directory"], capture_output=True, text=True,
    )
    if result.returncode:
        return f"--- {entry['file']} ---\n{result.stderr}\n"


def audit():
    entries = [e for e in json.loads(DATABASE.read_text()) if not e["file"].startswith("lvgl/")]
    with ThreadPoolExecutor(max_workers=min(8, os.cpu_count() or 1)) as pool:
        failures = list(filter(None, pool.map(check, entries)))
    summary = f"macOS syntax audit: {len(failures)} of {len(entries)} files failed."
    REPORT.write_text(summary + "\n\n" + "".join(failures))
    print(f"{summary} See {REPORT}")
    if failures:
        sys.exit(1)


if __name__ == "__main__":
    if sys.argv[1:] == ["--audit"]:
        audit()
    else:
        generate(*sys.argv[1:])
