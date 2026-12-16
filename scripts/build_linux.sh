#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${ROOT}"

if [[ "${1:-}" != "" && "${1}" != "--build-only" ]]; then
    echo "Usage: $0 [--build-only]" >&2
    exit 2
fi

if [[ ! -f third_party/cef/include/cef_app.h ]]; then
    python3 scripts/download_cef.py linux
fi

if [[ ! -d ui/node_modules ]]; then
    npm --prefix ui ci
fi
npm --prefix ui run build
cmake -S . -B build/linux -DCMAKE_BUILD_TYPE=Release \
    -DDEUNIC_BUILD_LINUX=ON -DCEF_ROOT="${ROOT}/third_party/cef"
cmake --build build/linux --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-2}"

if [[ ! -f build/linux/unic.png ]]; then
    echo "Warning: build/linux/unic.png (window icon) is missing." >&2
fi

if [[ "${1:-}" == "--build-only" ]]; then
    exit 0
fi

CEF_TMPDIR="${DEUNIC_CEF_TMPDIR:-/tmp}"
if [[ ! -d "${CEF_TMPDIR}" || ! -w "${CEF_TMPDIR}" ]]; then
    echo "CEF temporary directory is not writable: ${CEF_TMPDIR}" >&2
    exit 1
fi
exec env TMPDIR="${CEF_TMPDIR}" ./build/linux/deunic
