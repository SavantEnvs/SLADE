# syntax=docker/dockerfile:1.7
#
# Commit-image Dockerfile (SMALL form, PREFERRED) — builds ON TOP of the org C/C++ base
# image (ghcr.io/savantenvs/base). The base already provides debian + clang/llvm +
# libFuzzer/afl++ + the identities + the build-contract ENV, so this only adds the
# per-commit build (built on top of the prebuilt base, rather than building the toolchain in-image).
#
# Build (from the repo root):
#   DOCKER_BUILDKIT=1 docker build -f mayhem/Dockerfile \
#       --build-arg COMMIT=$(git rev-parse HEAD) \
#       [--build-arg SOURCE_DATE_EPOCH=$(date +%s)] \
#       -t mytag .

# The org base, pinned to a fixed DATE-tagged base (YYYYMMDD; shared by all integrations
# minted against it). Use the current dated tag; pin by digest in production: ...base@sha256:<digest>.
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
# SOURCE_DATE_EPOCH stays an ARG (available to build.sh); do NOT bake it as an ENV — an
# empty value breaks clang ("must be a non-negative decimal integer") both here and for
# any in-image rebuild. build.sh unsets it when empty.
ARG SOURCE_DATE_EPOCH

# Sanitizer override: the base exports SANITIZER_FLAGS (ASan+UBSan, halting) as the default.
# To change it for a build (e.g. ASan-only, or add MSan): --build-arg SANITIZER_FLAGS="...".
# Declare it WITHOUT a default (no '='): an undefaulted ARG lets the base ENV flow through to
# build.sh when not passed, and an explicit --build-arg overrides it. (An empty default — `=` —
# would instead shadow the base ENV and silently wipe the sanitizers.)
ARG SANITIZER_FLAGS
# Coverage (optional, off by default): instrument the TEST build to measure how much of the project
# the suite exercises — --build-arg COVERAGE_FLAGS="-fprofile-instr-generate -fcoverage-mapping".
# Empty by default (no effect on the normal oracle build); build.sh appends it to the test build only.
ARG COVERAGE_FLAGS=
# Build parallelism (optional). build.sh falls back to nproc when unset: --build-arg MAYHEM_JOBS=8
ARG MAYHEM_JOBS=

# If mayhem/build.sh needs EXTRA apt packages, install them as root before the build
# (re-pin to SOURCE_DATE_EPOCH first for reproducibility — repro-sources-list.sh ships
# in the base):
#   USER root
#   RUN [ -n "$SOURCE_DATE_EPOCH" ] && repro-sources-list.sh || true ; \
#       apt-get update && apt-get install -yq --no-install-recommends <pkgs> \
#    && rm -rf /var/lib/apt/lists/*
#   USER mayhem

# Anything the upstream build would download, or a library apt lacks or ships at the wrong version, is
# built once from pinned source into a static prefix under /opt/toolchains/deps/<name>-<version>/
# (root-owned, world-readable, no .so); build.sh just points at it, e.g. via PKG_CONFIG_PATH
# (SPEC §6.2 item 19). The source stays in $d/src and the build runs out of tree with -gdwarf-3, so
# backtraces show /opt/toolchains/deps/... paths and the harness binary stays DWARF <= 3. Example:
#   USER root
#   ARG JANSSON_VER=2.14.1
#   ARG JANSSON_SHA256=<sha256 of the tarball>
#   RUN d=/opt/toolchains/deps/jansson-${JANSSON_VER} && mkdir -p "$d/src" /tmp/dep-build \
#    && curl -fsSL --retry 5 --retry-all-errors -o /tmp/dep.tgz \
#         https://github.com/akheron/jansson/releases/download/v${JANSSON_VER}/jansson-${JANSSON_VER}.tar.gz \
#    && echo "${JANSSON_SHA256}  /tmp/dep.tgz" | sha256sum -c - \
#    && tar -xzf /tmp/dep.tgz --strip-components=1 -C "$d/src" && cd /tmp/dep-build \
#    && "$d/src/configure" --prefix="$d" --disable-shared --enable-static CFLAGS="-O2 -g -gdwarf-3" \
#    && make -j"$(nproc)" install \
#    && cd / && rm -rf /tmp/dep-build /tmp/dep.tgz && chmod -R a+rX "$d"
#   USER mayhem

# SLADE's system deps (unix.cmake): wxWidgets (std aui gl stc propgrid html), SFML, FluidSynth,
# mpg123, PNG, glm, Freetype, libxmp, libarchive, zlib, bzip2, OpenGL. wxWidgets is built below:
# SLADE requires wx >= 3.3.2 (SLADEWxApp.cpp #error) and Debian trixie only ships 3.2.
USER root
RUN [ -n "$SOURCE_DATE_EPOCH" ] && repro-sources-list.sh || true ; \
    apt-get update && apt-get install -yq --no-install-recommends \
      cmake ninja-build pkg-config zip xz-utils \
      libgtk-3-dev libcurl4-openssl-dev libsfml-dev libfluidsynth-dev libmpg123-dev libpng-dev \
      libglm-dev libfreetype-dev libxmp-dev libarchive-dev zlib1g-dev libbz2-dev \
      libgl-dev libglu1-mesa-dev libzstd-dev \
 && rm -rf /var/lib/apt/lists/*

# The two CMake FetchContent deps, pinned + cached so build.sh runs offline (SPEC 6.2 item 19):
# cpptrace v1.0.4 (unix.cmake), nlohmann json v3.12.0 and md4c v0.6.0 (thirdparty/CMakeLists.txt).
ARG CPPTRACE_VER=1.0.4
ARG CPPTRACE_SHA256=5c9f5b301e903714a4d01f1057b9543fa540f7bfcc5e3f8bd1748e652e24f9ea
ARG JSON_VER=3.12.0
ARG JSON_SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
ARG MD4C_VER=0.6.0
ARG MD4C_SHA256=4d151298125a81da3b2efa2e0eed8bdb7a9318569804e4fa4d7a2375ab83ef70
RUN d=/opt/toolchains/deps/cpptrace-${CPPTRACE_VER} && mkdir -p "$d/src" \
 && curl -fsSL --retry 5 --retry-all-errors -o /tmp/cpptrace.tgz https://github.com/jeremy-rifkin/cpptrace/archive/refs/tags/v${CPPTRACE_VER}.tar.gz \
 && echo "${CPPTRACE_SHA256}  /tmp/cpptrace.tgz" | sha256sum -c - \
 && tar -xzf /tmp/cpptrace.tgz --strip-components=1 -C "$d/src" && rm /tmp/cpptrace.tgz \
 && j=/opt/toolchains/deps/json-${JSON_VER} && mkdir -p "$j/src" \
 && curl -fsSL --retry 5 --retry-all-errors -o /tmp/json.tar.xz https://github.com/nlohmann/json/releases/download/v${JSON_VER}/json.tar.xz \
 && echo "${JSON_SHA256}  /tmp/json.tar.xz" | sha256sum -c - \
 && tar -xJf /tmp/json.tar.xz --strip-components=1 -C "$j/src" && rm /tmp/json.tar.xz \
 && m=/opt/toolchains/deps/md4c-${MD4C_VER} && mkdir -p "$m/src" \
 && curl -fsSL --retry 5 --retry-all-errors -o /tmp/md4c.tgz https://github.com/mity/md4c/archive/refs/tags/v${MD4C_VER}.tar.gz \
 && echo "${MD4C_SHA256}  /tmp/md4c.tgz" | sha256sum -c - \
 && tar -xzf /tmp/md4c.tgz --strip-components=1 -C "$m/src" && rm /tmp/md4c.tgz \
 && chmod -R a+rX /opt/toolchains/deps

# wxWidgets 3.3.4 (the version upstream's BUILD_WX fetches), static, GTK3, uninstrumented, -gdwarf-3.
ARG WX_VER=3.3.4
ARG WX_SHA256=815c16cafa4fcbfcf25c5c0a3418309c62257b8a3b6f91d85a1367a134f98c98
RUN d=/opt/toolchains/deps/wxWidgets-${WX_VER} && mkdir -p "$d/src" /tmp/wx-build \
 && curl -fsSL --retry 5 --retry-all-errors -o /tmp/wx.tar.bz2 https://github.com/wxWidgets/wxWidgets/releases/download/v${WX_VER}/wxWidgets-${WX_VER}.tar.bz2 \
 && echo "${WX_SHA256}  /tmp/wx.tar.bz2" | sha256sum -c - \
 && tar -xjf /tmp/wx.tar.bz2 --strip-components=1 -C "$d/src" && rm /tmp/wx.tar.bz2 \
 && cd /tmp/wx-build \
 && "$d/src/configure" --prefix="$d" --disable-shared --with-gtk=3 --with-opengl \
      --with-libpng=sys --with-zlib=sys --with-expat=builtin --with-libjpeg=builtin --with-libtiff=builtin \
      --with-regex=builtin --with-libcurl --without-liblzma --disable-webview --disable-mediactrl \
      --disable-secretstore \
      CC=clang CXX=clang++ CFLAGS="-O2 -g -gdwarf-3" CXXFLAGS="-O2 -g -gdwarf-3" \
 && make -j"$(nproc)" && make install \
 && cd / && rm -rf /tmp/wx-build && chmod -R a+rX "$d"
USER mayhem

# Source enters from the build CONTEXT (the CI checkout): the FULL repo (incl. .git
# history) is copied to /mayhem as `mayhem`; build.sh builds in place.
USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

# Anything a Dockerfile step materializes into the tree (downloaded fixtures, generated headers,
# vendored deps) MUST be committed or (re)created by build.sh: rlenv's patch grader runs
# `git clean -ffdX` before every graded build, so a gitignored, untracked file is gone by then and
# every honest patch scores zero (SPEC §6.2 item 16; verify-repo.sh checks it).
#
# OPTIONAL compile-cache pre-fill (SPEC §6.2 item 18). Bases minted with /opt/mayhem/ccache/prefill
# run the build under rlenv's pinned ccache, so the patch grader's first (otherwise cold) rebuild is
# warm — this is what keeps large C/C++ targets inside the build time limit. Older bases fall back to
# the plain build; a missing or stale pre-fill only costs a cold cache. Never enable ccache in
# build.sh or via ENV/PATH, and keep the compiler resolving by name (CC=clang) or nothing is cached.
RUN if [ -x /opt/mayhem/ccache/prefill ]; then /opt/mayhem/ccache/prefill bash mayhem/build.sh; \
    else bash mayhem/build.sh; fi

# Run the project's functional tests at build time IF the repo ships them (mayhem/test.sh is
# optional — omit it only when the repo has no tests meaningful for RL). A failing suite fails the
# image build, so the commit image is guaranteed to build AND pass its own tests.
RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh — repo ships no functional tests"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
