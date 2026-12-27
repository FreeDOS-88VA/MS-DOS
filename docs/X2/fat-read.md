# X2a — Reject writes after a failed FAT lookup

Source [tsupplis/msdos40-kernel 810e47c](https://github.com/tsupplis/msdos40-kernel/commit/810e47c8a8bfcdc826be986fc5cb056df1f72a16).
Only the DOS/DISK3.ASM hunk is applied. The independent allocator
rewrite in DOS/ROM.ASM is outside this change.

When a write starts in an existing cluster, HAVSTART calls SKPCLP to
walk the rest of the chain. On reaching EOF, CX can be nonzero and DOS
allocates the remaining clusters. On an unreadable FAT, UNPACK returns
carry set. Previously DOS could continue into allocation even after the
INT 24h handler returned Fail. The new JC takes the same error exit as
the second SKPCLP call in DISK3.ASM. SET_ACC_ERR_DS returns carry set,
AX = 5 and no bytes transferred.

## Reproduction

Use a full VA checkout, NASM, Python 3 and vaeg with the debug script
interface. Set VAEG to the executable, VAEG_ROMS to the private ROM
directory and VAEG_QA to vaeg's tools/qa directory. Use absolute paths.
Each command needs a fresh scratch directory outside the checkout.

```sh
make -j2 all check
python3 -B tests/pc88va/fat-fail.py out/msdos4-pc88va-2hd.d88 /tmp/x2a-va va
python3 -B tests/pc88va/fat-fail.py out/msdos4-pc88va-2hd.d88 /tmp/x2a-va2 va2
```

The driver builds a disposable 2HD disk with a 1024-byte file at cluster
700. Its FAT12 entry starts at byte 1050. FATFAIL.COM opens the file
and requests a 2048-byte write at offset zero. It intercepts VA floppy
reads of sectors 3 and 5 on track zero of A: (the second sector of each
FAT). These reads return CRC errors until the first INT 24h. The handler
chooses Fail. Subsequent reads work again, exposing a spurious retry or
allocation. This tests the DOS error path independently of D88 status
byte emulation.

## Results on vaeg, Japanese 2HD, 640 KiB

| Kernel | VA and VA2 result (hex) | Disk after close |
|---|---|---|
| Before, d5587810 | `CF=0 AX=0800 FAT=06/03 INT24=01` | The original 1024 Q bytes were replaced by 2048 Z bytes and the FAT changed. |
| With the one-line change | `CF=1 AX=0005 FAT=06/03 INT24=01` | Both FATs, file size, starting cluster and all data sectors stayed identical. |

Only the file's modification date/time changed in the fixed run. DOS
marks the SFT dirty before the lookup. A VA control with only MSDOS.SYS
replaced on the old system reproduced the fixed result. After reboot on
each model, a normal append added exactly `APPEND` and CRLF. The FATs
matched and CHKDSK reported 569 free clusters (582,656 bytes) and no
errors. MSDOS.SYS stayed at 38,864 bytes. CHKDSK free memory was 514,560
bytes on the old VA control and both new runs. `make -j2 all check`
passed. These are emulator results. No physical drive was tested.

## Additional checks

With vaeg `e076ea2b`, the same Japanese build on VA and VA2 mounted
a disposable writable host directory on H: via `HOSTDRV /VAEG`.
Both copies (H: to A: and back to H: under a different name) matched
the original host bytes. `HOSTDRV /VAEG /U` removed the mount.

After unmounting H:, both models ran the D1 FDPROBE against the
synthetic 2D `d16` fixture in B:. Each returned the expected seven
complete ID cycles and 21 no-ID cases. This checks BIOS access to 2D
media. The fault injection itself is specific to 2HD.

To repeat the additional checks, add the D1 probe to the boot disk as
in [D1/probe.py](../D1/probe.py), mount the `d16` fixture in B: and
start vaeg with `--hostdrv-dir` pointing to a fresh directory containing
SRC.TXT and `--hostdrv-write`. Run these commands and compare all three
copies. Use D1's `check` to compare IDS.BIN with the fixture.

```bat
HOSTDRV /VAEG
COPY H:SRC.TXT A:X2HOST.TXT
COPY A:X2HOST.TXT H:RETURN.TXT
HOSTDRV /VAEG /U
FDPROBE > IDS.BIN
```

The B4 FCBAGE probe on its normal two-disk setup with FCBS=2,0
returned `FCBAGE PASS, exit 0000` on both VA and VA2 with each of these
configuration pairs. Both boots also listed AGE.LOG and reached the
prompt after DIR /W.

| BUFFERS | BIOSAREA |
|---|---|
| 20,1 | 1340 |
| 20,8 | 1000 |

The English build (`pc88va/build/build.py --messages en`) passed
the same two-boot FATFAIL and append test on both models. It reported
514,624 bytes free. The final test script also verified CHKDSK exit
status zero in both languages on both machines.
