#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

echo "=== FireVision Phase 0 Verification Gate ==="
echo "Repository root: $ROOT_DIR"

# 1. Secret & accidental artifact check
echo "[1/5] Checking for forbidden secret/credential/IDE files..."
FORBIDDEN_FILES="$(find . -maxdepth 4 \
  \( -name '.env' -o -name '.env.*' -o -name '*.pem' -o -name '*.key' -o -name '*.p12' -o -name '*credentials*.json' \) \
  ! -name '.env.example' ! -path './.git/*' 2>/dev/null || true)"
if [[ -n "$FORBIDDEN_FILES" ]]; then
  echo "FAIL: Forbidden files found:"
  echo "$FORBIDDEN_FILES"
  exit 1
fi
echo "PASS: No forbidden secret/credential files found."

# 2. Markdown relative link validation
echo "[2/5] Validating Markdown relative links..."
python3 - <<'PY'
import pathlib, re, sys

root = pathlib.Path(".").resolve()
link_re = re.compile(r'\[[^\]]+\]\(([^)]+)\)')
errors = []

for md in sorted(root.rglob("*.md")):
    if ".git" in md.parts or "build" in md.parts or "node_modules" in md.parts:
        continue
    text = md.read_text(encoding="utf-8")
    # Strip fenced code blocks before scanning links
    text = re.sub(r"```.*?```", "", text, flags=re.DOTALL)
    for match in link_re.finditer(text):
        target = match.group(1).strip()
        if target.startswith(("http://", "https://", "mailto:", "#")):
            continue
        target_path = target.split("#", 1)[0]
        if not target_path:
            continue
        resolved = (md.parent / target_path).resolve()
        if not resolved.exists():
            errors.append(f"{md.relative_to(root)} -> {target}")

if errors:
    print("FAIL: Broken relative Markdown links:")
    for e in errors:
        print("  -", e)
    sys.exit(1)

print("PASS: All Markdown relative links resolve.")
PY

# 2b. Verify strict unidirectional dependency rule (Applications -> Services -> Shared -> Domain -> Geometry -> Units)
echo "[2b/5] Checking Units -> Geometry -> Domain dependency isolation..."
if grep -rnE '#include\s+["<]firevision/' shared/units/ >/dev/null 2>&1; then
  echo "FAIL: shared/units/ must not depend on any firevision/* headers!"
  grep -rnE '#include\s+["<]firevision/' shared/units/
  exit 1
fi
if grep -rnE '#include\s+["<]firevision/' shared/geometry/ | grep -vE 'firevision/(units|geometry)/' >/dev/null 2>&1; then
  echo "FAIL: shared/geometry/ may only depend on firevision/units/!"
  grep -rnE '#include\s+["<]firevision/' shared/geometry/ | grep -vE 'firevision/(units|geometry)/'
  exit 1
fi
if grep -rnE '#include\s+["<](qnx|gateway|frontend|simulation|firevision/(interfaces|events|ipc|diagnostics|errors|time|config|logger|core))' shared/domain/ >/dev/null 2>&1; then
  echo "FAIL: Forbidden dependency detected inside shared/domain/!"
  grep -rnE '#include\s+["<](qnx|gateway|frontend|simulation|firevision/(interfaces|events|ipc|diagnostics|errors|time|config|logger|core))' shared/domain/
  exit 1
fi
echo "PASS: Units, Geometry, and Domain dependency isolation verified."

# 3. Verify plain CMake rejects non-QNX configures when QNX SDP 8.0 is absent
echo "[3/5] Verifying CMake rejects non-QNX host fallback..."
TMP_FAIL_DIR="$(mktemp -d)"
if (unset QNX_HOST QNX_TARGET; cmake -S "$ROOT_DIR" -B "$TMP_FAIL_DIR" >/dev/null 2>&1); then
  rm -rf "$TMP_FAIL_DIR"
  echo "FAIL: Plain cmake succeeded without QNX SDP 8.0 environment."
  exit 1
fi
rm -rf "$TMP_FAIL_DIR"
echo "PASS: Plain cmake rejected non-QNX configure as required."

# 4. Validate QNX presets & Momentics XML metadata
echo "[4/5] Validating CMakePresets.json and Momentics XML metadata..."
cmake --list-presets=all >/dev/null
python3 - <<'PY'
import pathlib, xml.etree.ElementTree as ET
ET.parse(".project")
ET.parse(".cproject")
ET.parse(".settings/language.settings.xml")
for f in sorted(pathlib.Path("qnx/momentics/launches").glob("*.launch")):
    ET.parse(f)
PY
echo "PASS: QNX CMakePresets and Momentics XML validated."

# 5. QNX SDP 8.0 target toolchain check (explicit open gate if unavailable)
echo "[5/5] Checking QNX SDP 8.0 target toolchain availability..."
if [[ -n "${QNX_HOST:-}" && -n "${QNX_TARGET:-}" && ( -x "${QNX_HOST}/usr/bin/qcc" || -f "${QNX_HOST}/usr/bin/qcc.exe" ) ]]; then
  echo "QNX SDP 8.0 detected at QNX_HOST=$QNX_HOST; configuring, building, and installing x86_64 & aarch64..."
  cmake --preset qnx-sdp8-x86_64
  cmake --build --preset qnx-sdp8-x86_64-install --parallel
  cmake --preset qnx-sdp8-aarch64
  cmake --build --preset qnx-sdp8-aarch64-install --parallel
  rm -rf "$ROOT_DIR/build/qnx-sdp8-x86_64" "$ROOT_DIR/build/qnx-sdp8-aarch64" "$ROOT_DIR/build/install"
  rmdir "$ROOT_DIR/build" 2>/dev/null || true
  echo "PASS: QNX SDP 8.0 x86_64 and aarch64le configure, build, and install succeeded."
else
  echo "OPEN GATE (NOT RUN): QNX SDP 8.0 toolchain (QNX_HOST / QNX_TARGET / qcc) is not available on this host."
  echo "Build-system and metadata checks passed, but live QNX SDP 8.0 binary compilation requires QNX_HOST and QNX_TARGET."
fi

echo "=== Phase 0 Local Verification Complete ==="
