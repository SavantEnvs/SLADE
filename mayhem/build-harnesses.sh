#!/usr/bin/env bash
# Builds every mayhem/harnesses/fuzz_*.cpp against the SLADE objects that mayhem/build.sh's CMake build
# produced. Compile flags are slade's own (from build/compile_commands.json); the link reuses slade's
# own link command (`ninja -t commands slade`), with Application/SLADEWxApp.cpp rebuilt with main renamed.
# Each harness is linked twice: libFuzzer binary /mayhem/<name> and run-once /mayhem/<name>-standalone.
set -euo pipefail
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
cd "${SRC:-/mayhem}"
B=build/fuzz
mkdir -p "$B"

python3 - "$B" <<'PY'
import json, shlex, subprocess, sys
out = sys.argv[1]
cmds = json.load(open("build/compile_commands.json"))
ref = next(c for c in cmds if c["file"].endswith("src/Archive/Archive.cpp"))
args = shlex.split(ref["command"])[1:]
keep, skip = [], False
for i, a in enumerate(args):
    if skip:
        skip = False; continue
    if a in ("-o", "-c", "-MF", "-MT", "-include", "-include-pch"):
        skip = True; continue
    if a in ("-MD", "-Winvalid-pch") or a.endswith(".cpp") or a == "-Xclang":
        continue
    if a.startswith("-Xclang") or a.endswith("cmake_pch.hxx") or a.endswith(".pch"):
        continue
    keep.append(a)
open(f"{out}/cxxflags", "w").write(" ".join(shlex.quote(a) for a in keep) + "\n")

link = subprocess.run(["ninja", "-C", "build", "-t", "commands", "slade"], capture_output=True, text=True, check=True).stdout.strip().splitlines()[-1]
link = link.split("&&")[1] if "&&" in link else link
largs = shlex.split(link)[1:]
objs, libs, flags, i = [], [], [], 0
while i < len(largs):
    a = largs[i]
    if a == "-o":
        i += 2; continue
    if a.endswith(".o"):
        if not a.endswith("SLADEWxApp.cpp.o"):
            objs.append("build/" + a if not a.startswith("/") else a)
    elif a.endswith(".a") or ".so" in a or a.startswith("-l") or a.startswith("-Wl,") or a.startswith("-L") or a == "-pthread":
        libs.append("build/" + a if (a.endswith(".a") and not a.startswith("/")) else a)
    i += 1
open(f"{out}/objs", "w").write("\n".join(objs) + "\n")
open(f"{out}/libs", "w").write(" ".join(shlex.quote(a) for a in libs) + "\n")
PY

CXXFLAGS_SLADE=$(cat "$B/cxxflags")
LIBS=$(cat "$B/libs")
# All slade objects except the wxApp into one archive, so each harness pulls only what it references.
rm -f "$B/libslade_fuzz.a"
ar rcs "$B/libslade_fuzz.a" $(cat "$B/objs")

# $B/lsan_off.o (mayhem/lsan_off.cc, LeakSanitizer off) is compiled by mayhem/build.sh.
# SLADEWxApp.cpp also defines what the rest of SLADE links against (slade::global::*, wxGetApp(), the
# SLADEWxApp class). Rebuild it unmodified with its IMPLEMENT_APP main() renamed, so the harness's own
# main (libFuzzer / standalone driver) is the entry point. The app object is never created or run.
eval "$CXX $CXXFLAGS_SLADE $SANITIZER_FLAGS $DEBUG_FLAGS -Dmain=slade_wxapp_main -c src/Application/SLADEWxApp.cpp -o $B/SLADEWxApp_nomain.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/standalone_main.o"

for h in mayhem/harnesses/fuzz_*.cpp; do
	name=$(basename "$h" .cpp)
	eval "$CXX $CXXFLAGS_SLADE $SANITIZER_FLAGS $DEBUG_FLAGS -Imayhem/harnesses -c $h -o $B/$name.o"
	eval "$CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE $B/$name.o $B/lsan_off.o $B/SLADEWxApp_nomain.o -Wl,--start-group $B/libslade_fuzz.a $LIBS -Wl,--end-group -o /mayhem/$name"
	eval "$CXX $SANITIZER_FLAGS $DEBUG_FLAGS $B/$name.o $B/standalone_main.o $B/lsan_off.o $B/SLADEWxApp_nomain.o -Wl,--start-group $B/libslade_fuzz.a $LIBS -Wl,--end-group -o /mayhem/$name-standalone"
done

# Functional oracle driver for mayhem/test.sh (links the same SLADE objects; no fuzzing engine).
eval "$CXX $CXXFLAGS_SLADE $SANITIZER_FLAGS $DEBUG_FLAGS -Imayhem/harnesses -c mayhem/oracle/slade_oracle.cpp -o $B/slade_oracle.o"
eval "$CXX $SANITIZER_FLAGS $DEBUG_FLAGS $B/slade_oracle.o $B/lsan_off.o $B/SLADEWxApp_nomain.o -Wl,--start-group $B/libslade_fuzz.a $LIBS -Wl,--end-group -o $B/slade_oracle"
