# R3 — PC-88VA release preparation

A plain clone selects `main` for PC-88VA development and releases.
`upstream/microsoft` preserves the original Microsoft snapshot at
`2d04cacc5322951f187bb17e017c12920ac8ebe2`.

The [workflow](../.github/workflows/va.yml) runs a clean Japanese build
with `make -j2 all check dev hdd` when a pull request opens, reopens or receives
new commits. Ordinary branch pushes do not start a separate build.
PR jobs have read-only repository access. These checks verify the DOS
tools and disk hashes. They do not require ROMs or boot an emulator.

## Updating an existing clone

R4 retires `release/msdos-va`. Commit or stash local changes, including
untracked files you want to keep, before switching. If your clone fetches
only `release/msdos-va`, first run `git remote set-branches origin main upstream/microsoft`.
Run `git fetch origin`
and `git remote set-head origin -a`, then inspect `git branch -vv`.

If you have an old local `main`, save it under an unused name with
`git branch -m main saved-main`. If it tracked `origin/main`, run
`git branch --unset-upstream saved-main` to prevent pulling VA changes
into that branch. Then create the new local branch with
`git switch -c main --track origin/main`. Keep any local `release/msdos-va`
until you have reviewed its unmerged commits with
`git log main..release/msdos-va`.

## Prepare locally

Use a clean checkout of the intended release commit. See
[BUILD.txt](../BUILD.txt) for dependencies.

```sh
make -j2 all check dev hdd
bash pc88va/build/release.sh 4.0.1-20261230
(cd build/release && sha256sum -c SHA256SUMS)
```

The release script includes the tag in the disk and XZ filenames.
The regular `make` outputs in `out/` keep their unversioned names.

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
git tag -a 4.0.1-20261230 -m 'PC-88VA 4.0.1-20261230'
git push origin refs/tags/4.0.1-20261230
```

The tag runs the clean build and stages the same six files as the
local script. The build checks the XZ against the D88, extracts the
source archive, rebuilds using bundled emu2 with Git transports disabled,
and compares the resulting D88, development ZIP and compressed HDI byte for byte. The draft job downloads
the verified artifact, rechecks the manifest and attaches these files:

- `msdos4-pc88va-2hd-4.0.1-20261230.d88`
- `msdos4-pc88va-2hd-4.0.1-20261230.d88.xz`
- `msdos4-va-4.0.1-20261230-src.tar.xz`
- `msdos4-va-4.0.1-20261230-dev.zip`
- `msdos4-va-4.0.1-20261230-dev-40m.hdi.xz`
- `SHA256SUMS` covering the five files above

Use the attached source tarball for offline builds. GitHub's automatic
source snapshots omit the bundled emu2 checkout. The maintainer reviews
the draft and publishes it manually. A tag alone does not publish a disk.
