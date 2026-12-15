# syntax=docker/dockerfile:1.7
#
# Commit image for Shipwright (Ship of Harkinian). The fuzz targets exercise the resource layer of
# the libultraship submodule (archive loading + binary/XML resource factories), which is what reads
# mod archives (.o2r) a user drops into the game.
#
#   DOCKER_BUILDKIT=1 docker build -f mayhem/Dockerfile --build-arg COMMIT=$(git rev-parse HEAD) -t shipwright .
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
ARG SOURCE_DATE_EPOCH
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

# libultraship's build deps (linux-build-deps/apt.txt, the subset libultraship needs).
USER root
RUN [ -n "$SOURCE_DATE_EPOCH" ] && repro-sources-list.sh || true ; \
    apt-get update && apt-get install -yq --no-install-recommends \
        ca-certificates git cmake ninja-build python3 pkg-config \
        libsdl2-dev libpng-dev libglew-dev libgl-dev nlohmann-json3-dev libtinyxml2-dev \
        libspdlog-dev libfmt-dev libzip-dev zipcmp zipmerge ziptool zlib1g-dev libbz2-dev \
 && rm -rf /var/lib/apt/lists/*

# Everything libultraship's CMake would FetchContent / file(DOWNLOAD), pinned by commit, so
# mayhem/build.sh configures offline (FETCHCONTENT_SOURCE_DIR_* + FETCHCONTENT_FULLY_DISCONNECTED).
# ImGui gets libultraship's own patch applied, as its FetchContent PATCH_COMMAND would.
COPY libultraship/cmake/dependencies/patches/imgui-fixes-and-config.patch /tmp/imgui.patch
RUN set -eux; fetch() { d="/opt/toolchains/deps/$1/src"; mkdir -p "$d"; cd "$d"; git init -q; \
        git fetch -q --depth 1 "$2" "$3"; git checkout -q FETCH_HEAD; \
        test "$(git rev-parse HEAD)" = "$3"; rm -rf .git; }; \
    fetch imgui-1.91.9b-docking     https://github.com/ocornut/imgui.git              4806a1924ff6181180bf5e4b8b79ab4394118875; \
    patch -d /opt/toolchains/deps/imgui-1.91.9b-docking/src -p1 < /tmp/imgui.patch; rm /tmp/imgui.patch; \
    fetch thread-pool-4.1.0         https://github.com/bshoshany/thread-pool.git      097aa718f25d44315cadb80b407144ad455ee4f9; \
    fetch prism-1de05445            https://github.com/KiritoDv/prism-processor.git   1de054450e7b3c5f777d2e3dfcb228ad120c329d; \
    fetch monocypher-0d85f98c       https://github.com/LoupVaillant/Monocypher.git    0d85f98c9d9b0227e42cf795cb527dff372b40a4; \
    fetch googletest-1.16.0         https://github.com/google/googletest.git          6910c9d9165801d8827d628cb72eb7ea9dd538c5; \
    d=/opt/toolchains/deps/stb-0bc88af4/src; mkdir -p "$d"; \
    curl -fsSL -o "$d/stb_image.h" https://raw.githubusercontent.com/nothings/stb/0bc88af4de5fb022db643c2d8e549a0927749354/stb_image.h; \
    echo "c54b15a689e6a1f32c75e2ec23afa442e3e0e37e894b73c1974d08679b20dd5c  $d/stb_image.h" | sha256sum -c -; \
    chmod -R a+rX,go-w /opt/toolchains/deps

USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

RUN if [ -x /opt/mayhem/ccache/prefill ]; then /opt/mayhem/ccache/prefill bash mayhem/build.sh; \
    else bash mayhem/build.sh; fi

RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
