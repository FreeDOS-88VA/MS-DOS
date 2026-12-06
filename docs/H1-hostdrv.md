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

- `make -j2 all check` passed. The baseline root comparison found two
  additions (`HOSTDRV.COM`, `HOSTDRV.TXT`). `README.TXT` and the existing
  build-identity banner in `COMMAND.COM` changed; all other root files
  matched byte for byte. The on-disk COM matched the locked digest.
- Two `make dist` runs produced byte-identical archives. The extracted
  source, built in an isolated network namespace with neither Git nor
  NASM on `PATH`, produced a byte-identical D88. Flipping one byte in
  the vendored COM made the builder reject it before composing a disk.
- vaeg: VA 640 KiB, VA2 640 KiB, and VA2 256 KiB mounted as E:. `DIR`
  and `TYPE` showed the known host text, the copy back to A: matched
  byte for byte, and the reverse copy on a read-only mount copied zero
  files and left the host folder unchanged.
- VA2 with one 2TD drive: A: and C: remained usable. Auto-selection
  still mounted silently as E: (the highest eligible free letter, not
  the first); `HOSTDRV /VAEG D:` explicitly mounted the first free
  letter. The pinned upstream program does not print its drive letter.
- Without `--hostdrv-dir`, HOSTDRV printed its refusal and `VER` still
  ran. Both VA and VA2 booted to A: and completed `VER` and `CHKDSK A:`.

NOT RUN: real hardware (HOSTDRV is vaeg-only), writable host mounts,
and VA3.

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

[vaeg]: https://github.com/FreeDOS-88VA/vaeg
