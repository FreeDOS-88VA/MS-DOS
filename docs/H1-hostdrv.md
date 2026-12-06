# H1 — HOSTDRV on the release disk

`HOSTDRV.COM` lets DOS access a host folder under vaeg. Start vaeg with
`--hostdrv-dir <folder>`, then run `HOSTDRV /VAEG` in DOS. The mount is
read-only unless vaeg is also started with `--hostdrv-write`. This is a
manual opt-in; neither `AUTOEXEC.BAT` nor `CONFIG.SYS` runs HOSTDRV. See
`HOSTDRV.TXT` on the disk for Japanese instructions and the BSD licence.

The source and binary in `vendor/hostdrv/` come from [vaeg][vaeg] commit
`57275e4c09f9a0702c709b943625faa8807d71f2`, `tools/pc88va/hostdrv/`,
Copyright (c) 2026 Nakata Maho, BSD-2-Clause. NASM reproduces the M193
binary (`43de17e00d3264447b455552d6febdf7b74f39ba539fb144e91cdf1119a8f557`).
The disk builder checks the prebuilt binary against the lock; NASM is
not a build dependency. `make dist` includes the entire vendor directory.

## Verification

Early implementation runs used `LASTDRIVE=E` (HOSTDRV took E:); the
results below are for the final disk with `LASTDRIVE=H`.

- `make -j2 all check` passed. Root inventory against the preview
  candidate (c0c332a1…): `HOSTDRV.COM` and `HOSTDRV.TXT` added;
  `README.TXT`, `CONFIG.SYS` and the build-identity banner in
  `COMMAND.COM` changed; everything else byte-identical. The on-disk COM
  matches the locked digest.
- Two `make dist` runs produced byte-identical archives. The extracted
  source, built in an isolated network namespace with neither Git nor
  NASM on `PATH`, produced a byte-identical D88. Both the disk build and
  `make dist` refuse a vendored COM that does not match the lock.
- HOSTDRV deviates from the original brief in two ways, both upstream
  behaviour kept unchanged: a successful mount prints nothing, and the
  default letter is the highest free CDS up to `LASTDRIVE` (not the
  first free one). `HOSTDRV /VAEG X:` picks a letter explicitly.
- `/U` refuses while the host drive is current. After `/U`, vaeg revokes
  the export; mounting again needs a vaeg restart with `--hostdrv-dir`.
- `LASTDRIVE=H` is set in the distribution floppy's `CONFIG.SYS` only.
  `SYS` and `FORMAT /S` transfer the system files, not `CONFIG.SYS` or
  `HOSTDRV.COM`; installed 2TD or SASI systems need `LASTDRIVE=H` in
  their own `CONFIG.SYS` (on a menu disk, the MS-DOS one). The review
  confirmed that such systems mount on H: after that edit and may have
  no free letter without it. `HOSTDRV.TXT` says this.
- `SUBST H: A:\` makes HOSTDRV take G:. `ASSIGN` before HOSTDRV made the
  install refuse (review run); not a supported combination.

## LASTDRIVE=H (maintainer, 2026-12-06)

HOSTDRV takes the highest free CDS above the physical drives and up to
`LASTDRIVE`. With `LASTDRIVE=E`, a VA2 with two floppies, two 2TD drives
and SASI (A:–E:) had no free letter. The disk's `CONFIG.SYS` now sets
`LASTDRIVE=H`; `HOSTDRV.TXT` names H: as the default.

Checked by Opus on vaeg main with the rebuilt disk: VA 640 KiB, VA2 640
and 256 KiB, VA2 with one 2TD, and VA2 with two floppies, two 2TD drives
and one SASI unit all mounted the host folder as H:; `DIR`, `TYPE` and
`COPY H:→A:` worked, a read-only copy to H: copied 0 files and left the
host folder unchanged, `HOSTDRV /VAEG /U` removed the drive, and with
`--hostdrv-write` a copy to H: created the host file. In the full
configuration C: (2TD) and E: (SASI) stayed readable. Without
`--hostdrv-dir`, HOSTDRV refused and DOS kept running. CHKDSK free
memory drops by 256 bytes (523,952 → 523,696 at 640 KiB; 130,736 →
130,480 at 256 KiB).

NOT RUN: real hardware (HOSTDRV is vaeg-only), Windows hosts, VA3.
Pre-existing, not H1: at 256 KiB, floppy `SYS` and `FORMAT /S` report
insufficient memory (same on the 1ae6ce6 disk); 2TD and SASI transfers
work at 256 KiB.

[vaeg]: https://github.com/FreeDOS-88VA/vaeg
