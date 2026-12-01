#!/usr/bin/env bash
# mayhem/test.sh — SLADE has no test suite of its own, so this is a known-answer oracle over the same
# entry points the fuzz targets use: build.sh links mayhem/oracle/slade_oracle.cpp against the SLADE
# objects; each case feeds it a committed input (mayhem/oracle/data) and diffs what SLADE parsed
# against the committed expected output (mayhem/oracle/expected). Emits CTRF; exit != 0 iff a case fails.
set -uo pipefail
SRC="${SRC:-/mayhem}"
ORACLE="$SRC/build/fuzz/slade_oracle"
DATA="$SRC/mayhem/oracle/data"
EXP="$SRC/mayhem/oracle/expected"
[ -x "$ORACLE" ] || { echo "missing $ORACLE — run mayhem/build.sh first" >&2; exit 1; }

emit_ctrf() {
	local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
	local tests=$((passed + failed + skipped + pending + other))
	local report="${CTRF_REPORT:-$SRC/ctrf-report.json}"
	local json
	json=$(printf '{"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}' \
		"$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other")
	printf '%s\n' "$json" > "$report" 2>/dev/null || true
	echo "CTRF $json"
	[ "$failed" -eq 0 ]
}

passed=0; failed=0
check() { # name mode input
	local out
	out=$("$ORACLE" "$2" "$DATA/$3" 2>/dev/null)
	if [ "$out" == "$(cat "$EXP/$1.txt")" ]; then
		echo "PASS $1"; passed=$((passed + 1))
	else
		echo "FAIL $1"; diff <(printf '%s\n' "$out") "$EXP/$1.txt" | head -20; failed=$((failed + 1))
	fi
}
check wad_entries archive test.wad   # WadArchiveHandler: directory, names, sizes
check wad_maps    maps    test.wad   # map detection + MapPreviewData::openMap
check zscript_tokens tokens zscript.txt  # Tokenizer
check doom_patch  image   patch.lmp  # SIFormat detection + Doom gfx loader
check mus_midi    mus     mus.lmp    # conversion::musToMidi

emit_ctrf slade-oracle "$passed" "$failed"
