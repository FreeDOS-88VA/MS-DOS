# X2c — EXEC memory limits and ownership

Sources in [tsupplis/msdos40-kernel](https://github.com/tsupplis/msdos40-kernel)
under `kernel/dos/exec.asm` (full hashes in [X0](../X0-commits.tsv)).

- [121e24c](https://github.com/tsupplis/msdos40-kernel/commit/121e24c4eef7d8483bef49bba874f81568ebf68c)
  and [56046f4](https://github.com/tsupplis/msdos40-kernel/commit/56046f4bb86c9d567f0c9fd6c87c5601b63412e7)
  check the required paragraphs and reserve the initial COM stack word.
- [810e47c](https://github.com/tsupplis/msdos40-kernel/commit/810e47c8a8bfcdc826be986fc5cb056df1f72a16)
  clears both ownership slots before IOCTL and keeps the parent's environment
  out of the child cleanup path.
- [41ac2f4](https://github.com/tsupplis/msdos40-kernel/commit/41ac2f4be978a00393aad954c644f8c9e3cfd118)
  checks carry after the actual COM allocation.

The VA implementation keeps the conventional DOS allocator, SFFromHandle,
IFS, overlays and 8086 instructions. For a COM image of size N, the
minimum block is 16 + ceil((N + 2) / 16) paragraphs. The 16 paragraphs
are for the PSP. The read requests one extra byte beyond the allowed
payload so a larger file still fails if the size changes after the SFT
check. A raw overlay uses the caller's address and its own read limit.

The existing entry code uses the child's stack for a far return and
possibly a map restore. At the absolute limit the zero word at FFFEh
is intact, but a few bytes immediately below the stack pointer are
temporary stack space. Programs need space for their own stack and
interrupts. Load-only EXEC also pushes the initial AX.

Three local checks cover cases exposed by reviewing the same paths.
DOS now bounds the two NULs of the environment scan with SUB instead
of DEC (which preserves carry). It retains the high word when computing
MZ pages × 32 minus header paragraphs. When a nonzero maximum is less
than the minimum, the minimum wins. MZ maximum zero retains DOS 4's
existing load-at-top semantics. This does not add upper memory support.

## Gate

Use the prerequisites in [X2a](fat-read.md). The test builds the parent
and its small children with NASM, creates a fresh boot disk, and compares
the redirected log with every expected result. The batch also checks the
probe and CHKDSK exit codes.

```sh
scratch=$(mktemp -d)
for model in va va2; do
    python3 -B tests/pc88va/exec-test.py out/msdos4-pc88va-2hd.d88 \
        "$scratch/$model" "$model" || exit 1
done
```

The following six cases failed with the X2b kernel on both models. A
second run with the old outcomes as expectations confirmed each one.

| Case | X2b | X2c |
|---|---|---|
| OVER.COM, FEFFh bytes | Ran, exit 42 | Error 8 |
| LOWOVER.COM, 2FFh bytes with 40h paragraphs free | Ran, exit 42 | Error 8 |
| PAGES.EXE, 801h declared pages | Ran, exit 42 | Error 8 |
| MAXMIN.EXE, maximum 1 and minimum 32 | Child observed too small a block | At least 32 extra paragraphs |
| ENVLIMIT, second NUL at byte 8000h | Ran, exit 42 | Error 10 |
| PARENT, no free memory for environment copy | Error 8, parent environment MCB marked free | Error 8, owner and contents intact |

The other cases cover the exact COM limits (FEFEh and 2FEh), CS = SS,
initial SP (FFFEh and 3FEh) and the zero word at SS:SP. A 10000h COM
is rejected. NUL returns error 2. A header larger than the declared MZ
pages returns error 11 and overflowing minimum allocation returns error
8. A FEFFh raw overlay fills its last byte without crossing the limit.
A normal MZ executes before and after the failures. The largest free
block is unchanged at the end.

`make -j2 all check` and the English build passed. On vaeg with 640 KiB,
MSDOS.SYS grew from 38,928 to 38,992 bytes in each language. The Japanese
run with just the kernel changed reported 514,432 bytes free after EXEC
(previously 514,496). The English build reported 514,496 bytes free.
The X2a failed chain lookup on VA and X2b multi-cluster rollback on VA2
passed after the shared vaeg boot helper was extracted. Both models
passed B4 FCBAGE with both [B3/C2 configurations](fat-read.md).

The complete Japanese and English rebuilds passed all 16 cases on both
models. A separate 4B01h load-only run on each Japanese system rejected
FEFFh with error 8 and returned CS = SS, IP = 100h, SP = FFFCh and a
zero word at FFFEh for FEFEh. With HOSTDRV mounted, H:FIT.COM also
returned 42 on each model. The writable host round trip, unmount and
D1 synthetic 2D FDPROBE checks passed. Failure between the allocation
query and allocation, and growth between the SFT check and the read,
received source review only. The original COM path also assumes the
rewind succeeds. File reads are a separate follow-up.
No physical VA or VA2 was used.
