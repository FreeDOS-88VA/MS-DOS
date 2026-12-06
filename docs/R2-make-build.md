# R2 — Build the release disk with `make`

Run `make` in a checkout or in the extracted source tarball. See
[BUILD.txt](../BUILD.txt) for prerequisites. The default Japanese build
writes the 2HD D88, its single-threaded `xz -9e` copy, and `SHA256SUMS`
under `out/`. DOS tool logs and the per-file build record stay in
`build/dos/`. `make check` verifies the locked DOS tools and both output
hashes without rebuilding; `make check all` checks after the build even
with parallel make. A new build invalidates the previous disk outputs.
`make clean` removes `build/` and `out/`.

The build reads tracked files from the checkout, including local edits
(stage new inputs first). The R1 banner identifies HEAD with its
commit date in JST. A `topic/<milestone>-…` branch supplies the milestone
track; release, detached HEAD, and other checkouts use `main`. The tarball's `VERSION`
records the checkout identity so the extracted build needs no Git.
Use a clean release checkout when preparing release assets.

`make dist` packages the lock's MS-DOS input paths (including the
original DOS tools), the PC-88VA sources and in-tree builder, `Makefile`,
`BUILD.txt`, `VERSION`, the locked emu2 build sources and licence, and
`vendor/hostdrv/` (source, prebuilt `HOSTDRV.COM`, licence and provenance).
The single top directory is `msdos4-va-4/` by default. The archive uses
sorted paths, fixed permissions and zero timestamps and owners. The
MS-DOS sources and PC-88VA port code are MIT (`LICENSE`); `pc88va/build/`
and the top-level `Makefile` are GPL-2.0-or-later (`pc88va/build/COPYING`).
Emu2 retains its own licence in `vendor/emu2/LICENSE`. HOSTDRV is
BSD-2-Clause (`vendor/hostdrv/LICENSE`); the disk includes the same
licence in `HOSTDRV.TXT`. The builder verifies the prebuilt binary
against `lock.json` and does not require NASM. The archive does not
contain an emulator binary, a generated disk, or NEC media or ROMs.

## Builder lineage and verification

The preview-3 FreeDOS builder pin `1ed657b` already has KEY (J0.5),
the release banner (R1), JFP (J3a), DISKCOPY (D1), HDD boot (D4),
SPEED (A1), and Japanese messages (J4). The in-tree recipe retains these
alongside the D5/D5.1 HDD menu build (including generated size and CRC
includes). The release disk keeps preview 3's `AUTOEXEC.BAT`, without a
startup `VER`, so only the R1 sign-on appears. The default disk uses
Japanese messages and has a Shift-JIS `README.TXT` with DOS line endings.

The R2 gate is a superset of the shipped `msdos4-va.3` disk: compare
all FAT root files byte for byte, including hidden/system files.
The only changed files are `COMMAND.COM` (R1 identity), `IO.SYS` (J3d/K1),
`MSDOS.SYS` (B4), `FORMAT.COM` and `SYS.COM` (D5/D5.1), and `README.TXT`
(R2 disk README refresh). `SPEED.COM` and `AUTOEXEC.BAT` match preview 3.

Build with `make` in Git, run `make check`, and run `make dist` twice
and compare archive hashes. Check `VERSION` against Git's commit and
track and verify that the extracted offline build produces the same
D88. Verify the topic banner and the `main` banner from a detached
release checkout. On VAEG m153, boot VA and VA2 to `A:\>` and run
`DIR`, `MEM`, `CHKDSK A:`, `SPEED`, and `SPEED 9600`.
