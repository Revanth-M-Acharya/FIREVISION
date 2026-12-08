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

# 3. Verify plain CMake rejects silent host fallback
echo "[3/5] Verifying CMake rejects silent host fallback..."
TMP_FAIL_DIR="$(mktemp -d)"
if cmake -S "$ROOT_DIR" -B "$TMP_FAIL_DIR" >/dev/null 2>&1; then
  rm -rf "$TMP_FAIL_DIR"
  echo "FAIL: Plain cmake succeeded without QNX toolchain or explicit host-only opt-in."
  exit 1
fi
rm -rf "$TMP_FAIL_DIR"
echo "PASS: Plain cmake rejected silent host fallback as required."

# 4. Host-only CMake configure, build, and CTest (NON-QNX)
echo "[4/5] Running host-only CMake build & CTest (does NOT prove QNX compatibility)..."
cmake --preset host-only-debug
cmake --build --preset host-only-debug
ctest --preset host-only-debug --output-on-failure
rm -rf "$ROOT_DIR/build/host-only-debug"
rmdir "$ROOT_DIR/build" 2>/dev/null || true
echo "PASS: Host-only CMake build and phase0_foundation_test succeeded."

# 5. QNX SDP 8.0 target toolchain check (explicit open gate if unavailable)
echo "[5/5] Checking QNX SDP 8.0 target toolchain availability..."
if [[ -n "${QNX_HOST:-}" && -n "${QNX_TARGET:-}" && -x "${QNX_HOST}/usr/bin/qcc" ]]; then
  echo "QNX SDP 8.0 detected at QNX_HOST=$QNX_HOST; running qnx-sdp8-aarch64 configure..."
  cmake --preset qnx-sdp8-aarch64
  cmake --build --preset qnx-sdp8-aarch64
  rm -rf "$ROOT_DIR/build/qnx-sdp8-aarch64"
  rmdir "$ROOT_DIR/build" 2>/dev/null || true
  echo "PASS: QNX SDP 8.0 aarch64le configure and build succeeded."
else
  echo "OPEN GATE (NOT RUN): QNX SDP 8.0 toolchain (QNX_HOST / QNX_TARGET / qcc) is not available on this host."
  echo "Host-only checks passed, but QNX target verification remains an open Phase 1 prerequisite."
fi

echo "=== Phase 0 Local Verification Complete ==="
