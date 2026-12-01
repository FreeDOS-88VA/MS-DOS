# R2 — Build the release disk with `make`

Run `make` in a checkout or in the extracted source tarball. See
[BUILD.txt](../BUILD.txt) for prerequisites. The default Japanese build
writes the 2HD D88, its single-threaded `xz -9e` copy, and `SHA256SUMS`
under `out/`. DOS tool logs and the per-file build record stay in
`build/dos/`. `make check` verifies the locked DOS tools and both output
hashes without rebuilding. `make clean` removes `build/` and `out/`.

The build reads tracked files from the checkout, including local edits
(stage new inputs first). The R1 banner identifies HEAD with its
commit date in JST. A `topic/<milestone>-…` branch supplies the milestone
track; release and other checkouts use `main`. The tarball's `VERSION`
records the checkout identity so the extracted build needs no Git.
Use a clean release checkout when preparing release assets.

`make dist` packages the lock's MS-DOS input paths (including the
original DOS tools), the PC-88VA sources and in-tree builder, `Makefile`,
`BUILD.txt`, `VERSION`, and the locked emu2 build sources and licence.
The single top directory is `msdos4-va-4/` by default. The archive uses
sorted paths, fixed permissions and zero timestamps and owners. MS-DOS
is MIT-licensed (`LICENSE`); the builder is GPL-2.0-or-later
(`pc88va/build/COPYING`); emu2 has its own GPL v2 licence in
`vendor/emu2/LICENSE`. The archive does not contain an emulator binary,
a generated disk, or NEC media or ROMs.

## Builder lineage and verification

The preview-3 FreeDOS builder pin `1ed657b` already has KEY (J0.5),
the release banner (R1), JFP (J3a), DISKCOPY (D1), HDD boot (D4),
SPEED (A1), and Japanese messages (J4), in that upstream integration
order. The accepted D5.1 disk instead uses the D5.1 scratch builder:
J0.5/R1/J3a/J4 plus D1 → D4 → D5, including the menu size/CRC includes
and R1's `VER` in `AUTOEXEC.BAT`, without the A1 addition of
`SPEED.COM`. R2 folds in that D5.1 recipe and selects Japanese messages
by default; reapplying the preview-3 patches on top would not reproduce
the D5.1 disk inventory.

For the R2 gate, compare against the D5.1 scratch builder with the same
commit and track and `--messages ja`, then compare the extracted offline
build against that same D88. Run `make dist` twice and compare archives.
On vaeg m153, check the banner and `A:\>` on both VA and VA2, then run
`DIR`, `MEM`, and `CHKDSK A:`.
