#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Run after make -j2 all check dev hdd from the repository root.
set -euo pipefail

if [[ $# != 1 || ! $1 =~ ^[0-9]+\.[0-9]+\.[0-9]+-[0-9]{8}$ ]]; then
    echo "Usage: $0 MAJOR.MINOR.PATCH-YYYYMMDD" >&2
    exit 2
fi
tag=$1
base=msdos4-pc88va-2hd
disk="$base-$tag.d88"
top="msdos4-va-$tag"
archive="$top-src.tar.xz"

dev="$top-dev.zip"
hdd="$top-dev-40m.hdi.xz"
make dist VERSION="$tag"
scratch=$(mktemp -d build/release.XXXXXXXX)
trap 'rm -rf -- "$scratch"' EXIT
mkdir "$scratch/files"
cp "out/$base.d88" "$scratch/files/$disk"
cp "out/$base.d88.xz" "$scratch/files/$disk.xz"
cp out/msdos4-va-dev.zip "$scratch/files/$dev"
cp out/msdos4-va-dev-40m.hdi.xz "$scratch/files/$hdd"
cp "out/$archive" "$scratch/files/"
(
    cd "$scratch/files"
    xz -dc "$disk.xz" | cmp - "$disk"
    if (( ${#tag} <= 16 )); then
        printf '%s' "$tag" | cmp -n "${#tag}" - "$disk"
    fi
    LC_ALL=C grep -aFq "Release $tag" "$disk"
    tar -xJf "$archive" -C ..
    # The archive must build with its bundled emu2, without a clone.
    GIT_ALLOW_PROTOCOL='' make -C "../$top" -j2 all check dev hdd
    cmp "$disk" "../$top/out/$base.d88"
    cmp "$dev" "../$top/out/msdos4-va-dev.zip"
    cmp "$hdd" "../$top/out/msdos4-va-dev-40m.hdi.xz"
    xz -dc "$hdd" | cmp - "../$top/out/msdos4-va-dev-40m.hdi"
    sha256sum "$disk" "$disk.xz" "$archive" "$dev" "$hdd" > SHA256SUMS
    sha256sum -c SHA256SUMS
)
rm -rf -- build/release
mv "$scratch/files" build/release
