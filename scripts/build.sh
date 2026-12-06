#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."

JOBS="${JOBS:-$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 1)}"
VERSION="${VERSION:-$(git describe --tags --always --dirty 2>/dev/null || git rev-parse --short HEAD 2>/dev/null || echo unknown)}"
VERSION="${VERSION//\//-}"

ROM="pokeemerald_modern.gba"
TARGET="modern-emerald-wild-${VERSION}.gba"

mkdir -p dist

arm-none-eabi-gcc --version | head -n 1

make clean
make tools -j"${JOBS}"
make modern -j"${JOBS}"

test -s "${ROM}"

cp "${ROM}" "dist/${TARGET}"
python3 scripts/validate-rom.py "dist/${TARGET}"

if command -v sha256sum >/dev/null 2>&1; then
    (cd dist && sha256sum "${TARGET}" > "${TARGET}.sha256")
else
    (cd dist && shasum -a 256 "${TARGET}" > "${TARGET}.sha256")
fi

echo "Built dist/${TARGET}"
