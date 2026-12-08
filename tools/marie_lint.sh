#!/bin/bash
# SPDX-License-Identifier: Apache-2.0
# Deterministic AI guardrail checks for Marie fork code:
#   1. Ruff strict lint (complexity, branch count, simplify, annotations)
#   2. Mypy --strict (type safety + exhaustive discriminated unions)
#   3. C -Wswitch-enum check on custom services (if build/compile_commands.json exists)
#   4. Fork Python unit tests

set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"

py_files=(
  tools/marie_release.py
  tools/font/pbf.py
  tools/font/subset_tumbled.py
  tools/font/add_block_elements.py
  tools/font/add_korean_symbols.py
)

echo "==> ruff (strict AI rules)"
ruff check --config tools/marie_ruff.toml "${py_files[@]}"

echo "==> mypy (--strict)"
if command -v mypy >/dev/null 2>&1; then
  mypy --strict --ignore-missing-imports --explicit-package-bases "${py_files[@]}"
elif command -v uvx >/dev/null 2>&1; then
  uvx mypy --strict --ignore-missing-imports --explicit-package-bases "${py_files[@]}"
else
  echo "mypy/uvx not installed; skipping mypy" >&2
fi

if [ -f build/compile_commands.json ]; then
  echo "==> C -Wswitch-enum check (custom services)"
  python3 - <<'PY'
import json, shlex, subprocess, sys
from pathlib import Path

targets = {
    "pebble/services/battery/battery_charge_limit.c",
    "pebble/services/speaker/key_sounds.c",
    "pebble/services/clock/hourly_chime.c",
    "pebble/services/notifications/work_mode.c",
}
entries = json.loads(Path("build/compile_commands.json").read_text())
checked = 0
for e in entries:
    rel = str(Path(e["file"]).resolve().relative_to(Path.cwd().resolve()))
    if rel not in targets:
        continue
    cmd = shlex.split(e["command"])
    out_idx = cmd.index("-o")
    cmd[out_idx + 1] = "/dev/null"
    cmd.extend(["-Wswitch-enum", "-Werror=switch-enum"])
    res = subprocess.run(cmd, cwd=e["directory"], capture_output=True, text=True)
    if res.returncode != 0:
        sys.stderr.write(res.stdout + res.stderr)
        sys.exit(res.returncode)
    print(f"  ok: {rel}")
    checked += 1
if checked != len(targets):
    print(f"expected {len(targets)} custom C files, checked {checked}", file=sys.stderr)
    sys.exit(1)
PY
fi

echo "==> python unit tests"
python3 -m unittest tools/tests/test_marie_release.py
