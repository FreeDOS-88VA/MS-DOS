# R3 — PC-88VA release preparation

A plain clone selects `release/msdos-va`. The Microsoft source snapshot
stays on `main`. For an existing clone, run `git fetch origin`,
`git remote set-head origin -a` and `git switch release/msdos-va`
when ready to change branches.

The [workflow](../.github/workflows/va.yml) runs a clean Japanese build
with `make -j2 all check` when a pull request opens, reopens or receives
new commits. Ordinary branch pushes do not start a separate build.
PR jobs have read-only repository access. These checks verify the DOS
tools and disk hashes. They do not require ROMs or boot an emulator.

## Prepare locally

Use a clean checkout of the intended release commit. See
[BUILD.txt](../BUILD.txt) for dependencies.

```sh
make -j2 all check
bash pc88va/build/release.sh 4.0.1-20261227
(cd build/release && sha256sum -c SHA256SUMS)
```

A failed run keeps the previous successful files in `build/release/`.
Use them only after the script exits successfully.

The example version denotes VA release 4.0.1 dated December 27, 2026.
Use three decimal components, a hyphen, and a real calendar date as
YYYYMMDD. The DOS version stays 4.00. The boot banner still records the
commit date in Japan and the short commit ID. Old numbered previews
remain valid inputs to `make dist`.

## Prepare a GitHub draft

After the maintainer has selected a release commit and version, push
only the corresponding tag from that commit. On the
verified release branch, use an unused version as shown below.

```sh
git tag -a 4.0.1-20261227 -m 'PC-88VA 4.0.1-20261227'
git push origin refs/tags/4.0.1-20261227
```

The tag runs the clean build and stages the same four files as the
local script. The build checks the XZ against the D88, extracts the
source archive, rebuilds using bundled emu2 with Git transports disabled,
and compares the resulting D88 byte for byte. The draft job downloads
the verified artifact, rechecks the manifest and attaches these files:

- `msdos4-pc88va-2hd.d88`
- `msdos4-pc88va-2hd.d88.xz`
- `msdos4-va-4.0.1-20261227-src.tar.xz`
- `SHA256SUMS` covering the three files above

Use the attached source tarball for offline builds. GitHub's automatic
source snapshots omit the bundled emu2 checkout. The maintainer reviews
the draft and publishes it manually. A tag alone does not publish a disk.
