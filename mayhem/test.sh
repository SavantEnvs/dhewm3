#!/usr/bin/env bash
#
# mayhem/test.sh — run the idlib known-answer self-test that mayhem/build.sh built
# (build-test/idlib_selftest, normal flags). dhewm3 ships no unit tests of its own, so the self-test
# asserts concrete outputs of the code the fuzzers reach: charset conversion, the preprocessor
# (macros, #if, $evalint), .map / .lang / .ase parsing, compressor round-trips and idBitMsg.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SRC:=/mayhem}"
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

EXPECTED=15   # number of CHECKs in mayhem/selftest/idlib_selftest.cpp
runner="$SRC/build-test/idlib_selftest"
if [ ! -x "$runner" ]; then
  echo "test.sh: $runner missing — mayhem/build.sh should have built it" >&2
  emit_ctrf idlib-selftest 0 "$EXPECTED"
  exit 1
fi

out=$("$runner" 2>&1); rc=$?
echo "$out"
passed=$(grep -c '^PASS ' <<<"$out")
failed=$(grep -c '^FAIL ' <<<"$out")
# Checks that never reported (the runner died or was neutered) count as failures.
missing=$(( EXPECTED - passed - failed ))
[ "$missing" -gt 0 ] && failed=$(( failed + missing ))
[ "$rc" -ne 0 ] && [ "$failed" -eq 0 ] && failed=1
emit_ctrf idlib-selftest "$passed" "$failed"
