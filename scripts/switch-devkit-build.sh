#!/usr/bin/env bash
set -euo pipefail

IMAGE="${MOONLIGHT_SWITCH_DEVKIT_IMAGE:-docker.io/devkitpro/devkita64:20260219}"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

docker run --rm -i \
  --userns=keep-id \
  -e HOME=/tmp \
  -v "$ROOT:/work:rw" \
  -w /work \
  "$IMAGE" \
  bash -s <<'CONTAINER'
set -euo pipefail
source /opt/devkitpro/switchvars.sh

# devkitPro portlibs also ships ENet headers. Moonlight-common-c vendors a
# newer ENet fork with a different API, so make its local include non-system
# and BEFORE the portlibs include path before configuring.
perl -0pi -e 's/include_directories\(\$\{PROJECT_SOURCE_DIR\}\/include\)/include_directories(BEFORE \$\{PROJECT_SOURCE_DIR\}\/include)/; s/target_include_directories\(enet SYSTEM PUBLIC include\)/target_include_directories(enet BEFORE PUBLIC include)/' \
  extern/moonlight-common-c/enet/CMakeLists.txt

cmake -B build/switch -DPLATFORM_SWITCH=ON -DUSE_DEKO3D=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/switch --target Moonlight.nro -j"$(nproc)"

# Some incremental CMake runs report the custom target as complete while the
# output name is stale/missing. Re-run elf2nro explicitly so Moonlight.nro is
# always refreshed for SD-card copying.
cd build/switch
/opt/devkitpro/tools/bin/elf2nro Moonlight.elf Moonlight.nro \
  --icon=/work/resources/img/moonlight_icon.jpg \
  --nacp=Moonlight.nacp \
  --romfsdir=/work/build/switch/resources
CONTAINER

DIST_DIR="$ROOT/dist/switch/Moonlight-Switch"
mkdir -p "$DIST_DIR"
cp "$ROOT/build/switch/Moonlight.nro" "$DIST_DIR/Moonlight.nro"
if [[ -f "$ROOT/resources/img/moonlight_icon_preview.png" ]]; then
  cp "$ROOT/resources/img/moonlight_icon_preview.png" "$DIST_DIR/polaris-switch-icon-preview.png"
fi
(
  cd "$DIST_DIR"
  sha256sum Moonlight.nro > SHA256SUMS
  if [[ -f polaris-switch-icon-preview.png ]]; then
    sha256sum polaris-switch-icon-preview.png >> SHA256SUMS
  fi
)
tar -C "$ROOT/dist/switch" -czf "$ROOT/dist/switch/Moonlight-Switch-polaris.tar.gz" Moonlight-Switch
