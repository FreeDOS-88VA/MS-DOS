# C2 — IO.SYS at 1340h and CONFIG.SYS `BIOSAREA=`

## Choosing a value

Use a hexadecimal paragraph address, `1000` through `1340` inclusive.
An optional trailing `H` is accepted. Case does not matter. DOS can use
RAM from the selected segment through physical address `133FFh`; the
ROM keeps everything below the selected segment. There is no change to
RAM below `10000h`, including the low JFP and gaiji areas.

| Setting | Effect |
|---|---|
| Omitted, `1340`, `DEFAULT`, or `NEC` | Leave the whole `10000h–133FFh` range to the ROM. This is the shipped default. |
| `1140` | Keep `10000h–113FFh`, including the ROM hook tables and VA2 printer-expansion state; give the graphics work area to DOS. |
| `1120` | Keep `10000h–111FFh`, including the hook tables; give the VA2 printer-expansion state and graphics work area to DOS. |
| `1000` | Give the whole 13 KiB range to DOS. |

Known ROM users include the fixed hooks and defaults at
`10400h–111E3h`, including animation (`INT 88h`), editor initialization
(`INT 94h`, writes at `10408h`) and VA2 extension hooks. VA2 printer
expansion (`INT 98h`) writes in `112B4h–113E1h`. Extended graphics
(`INT 87h`) uses workspace from `11400h` up to about `130ABh`.

SYSINIT allocates disk buffers from the bottom of the RAM given to DOS,
then the SFT, FCBS and CDS as space permits. A ROM service that writes
into RAM given to DOS can overwrite cached sectors or file tables and
damage files. Leave the default if you need all the ROM services. The
observed RAM ranges are not a complete service compatibility map.
Keeping the range intact does not initialize graphics or install any
PC-Engine extensions.

A malformed or out-of-range value gets the usual CONFIG.SYS command
error and line number and selects `1340`. If more than one `BIOSAREA`
line is present, the last one determines the setting.

## Boot and allocation

All the new IPLs load IO.SYS at `1340:0`, before CONFIG.SYS is available.
The 2HD IPL caps track reads at both the track and the 64 KiB DMA page
boundary. The 2TD IPL still fits in 512 bytes and reads kernel data in
512-byte sectors; SASI reads 1 KiB logical sectors. Both are aligned to
those sizes, so neither transfer crosses a DMA page. The build checks
that the two kernel files, rounded to 1 KiB, end below `30000h`. The
Step 1 and Step 2 load extents ended at `25400h` and `25800h` exclusive.
The IPL, stack and boot buffers above the load area fit below 256 KiB.
Update bootable media with the new `SYS` or `FORMAT /S`: the IPL and
IO.SYS must match. C2 IO.SYS reports a mismatch and halts if entered at
an old load address. `SYS` updates recognized va.4 2TD and SASI IPLs
without a replacement prompt; it also refreshes the SASI DOS-loader
blocks when upgrading a recognized old menu IPL.

VAIO passes the bounds to SYSINIT; this CONFIG.SYS command and allocator
are VA-only. SYSINIT uses the existing final allocation code with a
bounded, paragraph-aligned cursor for the hole. Final conventional disk
buffers get first choice, including the hash and read-ahead cache. If the
whole cache does not fit, it stays in the arena; `/X` stays on the usual
EMS path (or its conventional-memory fallback), never in the hole.
SYSINIT next tries the `FILES`, `FCBS`, and `LASTDRIVE` tables individually.
The hole is in one DMA page, so cached sectors placed in it cannot cross
a page boundary. DOS still uses the original arena for devices, stacks,
programs and MCBs. `MEM /DEBUG` shows the conventional arena; it does not
list the off-arena tables separately.

## Gate results on vaeg

**Step 1:** `make -j2 all check` passed. Cold boot, `VER`, `DIR` and
`CHKDSK A:` ran on VA and VA2 640 KiB and VA2 256 KiB from 2HD, on VA2
640/256 KiB from 2TD, and on 640/256 KiB plain SASI and via the D5 menu.
`SYS C:` installed/refreshed the 2TD and SASI disks. On non-floppy boots
the tool disk was inserted after boot to run CHKDSK. Physical
`10400h–130AFh` matched byte-for-byte at pre-IPL, IO.SYS entry and after
the smoke workload on every tested path. Free conventional bytes:

| Boot | 640 KiB | 256 KiB |
|---|---:|---:|
| 2HD | 510,384 | 117,168 |
| 2TD | 499,568 | 116,784 |
| Plain SASI | 504,912 | 122,128 |
| D5 SASI menu | 503,792 | 121,008 |

These are separate boot fixtures; installed CONFIG.SYS, device count and
resident device code can affect the numbers.

**Step 2:** Floppy boots with the then-shipped `FILES=20`, `BUFFERS=10`,
`LASTDRIVE=H` showed:

| BIOSAREA | CHKDSK free at 640 KiB | 256 KiB |
|---|---:|---:|
| Omitted / `1340` / `NEC` / `default` | 510,384 | 117,168 (omitted) |
| `1120h` | 512,288 | — |
| `1000` | 522,768 | 129,552 |

`MEM` agreed with CHKDSK. The full option gained back 12,384 bytes and
finished 928 bytes below va.4's free-memory figures at both RAM sizes.
For the default and its aliases `10400h–130AFh` was unchanged through
boot and the measured workload. `XYZ`, `0FFF`, `1341`, and an empty value
reported line 4, booted and matched the default. At `1120h` with ten
buffers only tables fit; with `BUFFERS=7` the hash was at `1121:0` and
the first bucket at `1122:0`, as read via the DOS list of lists and a RAM
snapshot. `10400h–111FFh` remained unchanged. `BUFFERS=30` booted and kept
the cache in the arena. The no-EMS `/X` fallback and secondary cache
(`BUFFERS=8,4`) also booted.

100 KiB floppy round trips and 2TD and SASI copies matched with `FC /B`
under the default, each alias, `1000`, and `1120` with seven buffers.
`DISKCOPY A: B: /V` produced identical 2HD sector data with the default,
`1000`, and `1120` on stock vaeg. A `BUFFERS=1` floppy round trip and
`FC /B` also passed with BIOSAREA omitted and with `1000` on a batch-file
rerun. The earlier interactive "did not return" result was an early
capture while `FC` was still running, not a hang.
`JFP ROM` and `JFP FEP` both converted and echoed `日本` with the default
and `1000`.

A scratch `INT 88h` SetLine/GetLine probe returned the first coordinate
`(2,3)` under the default and did not return with `1000`. A scratch
`INT 87h` unsupported-function status probe returned `AX=FFFFh` in both
modes. A raw `Point` attempt without a qualified graphics environment did
not return in the default either; successful pixel reads are **not**
qualified by this gate.

`make -j2 all check` passed. Two `make dist` runs gave identical archives;
with networking disabled, a fresh extraction reproduced the D88, XZ and
SHA256SUMS byte-for-byte.

## Distribution CONFIG.SYS: BUFFERS=6

Maintainer decision (2026-12-14), from the C3 survey: the distribution
`CONFIG.SYS` now has `BUFFERS=6` instead of `BUFFERS=10`. Each buffer holds
one 1,024-byte sector plus a 20-byte header; six use 6,288 bytes, ten
10,464. On vaeg (2HD, VA2) the C3 benchmark measured a 200 KiB `COPY` 1.3%
slower and a full-root `DIR` 3.7% slower than with ten buffers. Removing
DOS's EMS-backed buffers (`BUFFERS /X`, 896 bytes in C3's prototype) was
deferred.

CHKDSK free bytes, 2HD boot, distribution `CONFIG.SYS`
(`FILES=20`, `BUFFERS=6`, `LASTDRIVE=H`):

| BIOSAREA | VA 640 KiB | VA2 640 KiB | VA2 256 KiB |
|---|---:|---:|---:|
| Omitted (default `1340`) | 514,560 | 514,560 | 121,344 |
| `1140` | 522,048 | 522,048 | 128,832 |
| `1120` | 522,768 | 522,768 | 129,552 |
| `1000` | 522,768 | 522,768 | 129,552 |

With `1000` or `1120` the six buffers, the additional SFT, FCBS and CDS
all fit in the area given to DOS (ten buffers also fit with `1000`; see
Step 2). `1120` preserves the hook tables, but gives the VA2 `INT 98h`
state to DOS. `1140` preserves both while giving DOS the graphics work
area, at a cost of 720 free bytes relative to `1120`. With `1140` on all
three configurations, the DOS list of lists and RAM captures showed the
hash at `1141:0`, buffers from `1142:0`, the additional SFT at `12CB:0`,
and FCBS at `1304:0`. The CDS did not fit and were in the arena at
`1EE2:0`. `10000h–113FFh` was unchanged from before the IPL through
`CHKDSK A:` on all three configurations. va.4 (`BUFFERS=10`, IO.SYS at
`1000h`) had 523,696 and 130,480 free bytes at 640 and 256 KiB respectively.

**NOT RUN:** physical VA/VA2/VA3, an EMS-backed `/X` allocation, exhaustive
ROM graphics/editor or expansion BIOS tests, and a dedicated non-VA build.
