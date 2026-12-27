#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Run after make -j2 all check from the repository root.
set -euo pipefail

if [[ $# != 1 || ! $1 =~ ^[0-9]+\.[0-9]+\.[0-9]+-[0-9]{8}$ ]]; then
    echo "Usage: $0 MAJOR.MINOR.PATCH-YYYYMMDD" >&2
    exit 2
fi
tag=$1
disk=msdos4-pc88va-2hd.d88
top="msdos4-va-$tag"
archive="$top-src.tar.xz"

make dist VERSION="$tag"
scratch=$(mktemp -d build/release.XXXXXXXX)
trap 'rm -rf -- "$scratch"' EXIT
mkdir "$scratch/files"
cp "out/$disk" "out/$disk.xz" "out/$archive" "$scratch/files/"
(
    cd "$scratch/files"
    xz -dc "$disk.xz" | cmp - "$disk"
    tar -xJf "$archive" -C ..
    # The archive must build with its bundled emu2, without a clone.
    GIT_ALLOW_PROTOCOL='' make -C "../$top" -j2 all check
    cmp "$disk" "../$top/out/$disk"
    sha256sum "$disk" "$disk.xz" "$archive" > SHA256SUMS
    sha256sum -c SHA256SUMS
)
rm -rf -- build/release
mv "$scratch/files" build/release
