# X2d — Read complete EXE relocation batches

Source [tsupplis/msdos40-kernel fa033ee](https://github.com/tsupplis/msdos40-kernel/commit/fa033eed1530106f1d770ea879cf7f9d9fb2a053).
The VA DOS loader keeps relocation inside EXEC. A zero entry count skips
the seek and read. Otherwise it requests the smaller of the buffer
capacity and the remaining number of four-byte entries, and verifies
the exact byte count before applying that batch. This prevents leftover
bytes from earlier reads being used as relocation records.

The 8086 port keeps the existing scratch area. OpenBuf, RenBuf,
SearchBuf and DummyCDS total 128 + 128 + 53 + 88 = 397 bytes, allowing
99 complete entries. Two adjacent VA changes restore the paragraph
count on the MZ image read error path and check carry on the COM
rewind. The latter is also used for raw overlays.

## Gate

Use the [X2a prerequisites](fat-read.md). Each test builds a fresh
2HD disk with 1024-byte sectors outside the checkout.

```sh
scratch=$(mktemp -d)
for model in va va2; do
    for suite in memory reloc; do
        python3 -B tests/pc88va/exec-test.py out/msdos4-pc88va-2hd.d88 \
            "$scratch/$suite-$model" "$model" --suite "$suite" || exit 1
    done
done
```

`memory` repeats [X2c](exec-memory.md). In `reloc` the probe loads
overlays with 0, 1, 99, 100, 198 and 205 entries. It checks all 512
words of each image and 1024 untouched guard bytes. Each relocation
uses the allocated segment as the relocation factor. It separately
requests three overlays with no resident code and short tables.
CUTFIRST and CUTLAST lack one byte of 99 and 205 entries respectively.
MISSING declares 100 but ends after the first 99. Each must return
carry set and AX = 11. The old-kernel control uses the same zero
relocation factor as the corrected run for these truncated inputs.

ZERO, IOERR and BADTAB have an unavailable sector ID on the second
sector of the file, using the method in the B4 FCBAGE test. ZERO
has no entries there, so that sector should never be requested.
For IOERR it contains the resident image and for BADTAB it contains
the relocation records. Both run through normal EXEC and must call
INT 24h once, accept Fail and return error 11. A final normal child
checks all 205 relocated words against its own CS and returns 42.
The test checks that DOS can still allocate the original largest
free block size and that CHKDSK finishes with success.

## Results

With the X2c kernel, both VA and VA2 read the unavailable ZERO table
sector and returned error 11 after INT 24h Fail. All three short tables
were accepted. A second control used these four outcomes as expectations
and passed on both models.

Replacing just MSDOS.SYS on that Japanese disk corrected all four cases.
Both full builds then passed the 13 relocation tests and the 16 X2c tests
on VA and VA2, including the check for zero INT 24h calls on ZERO and
on short reads. The Japanese system passed `make -j2 all check`.
The sector-ID test covers the MZ image and relocation reads. Earlier
complete batches can already have changed a caller's overlay area when
DOS reports a short read. The caller must discard a failed overlay.

In separate diagnostic builds of X2c and X2d, the test forced carry
after the real COM rewind for the FIT.COM test child. Both X2d systems
reported error 11 and continued to pass the other 15 memory cases.
Both X2c systems failed that error check. This simulated the return
status, without forcing an actual failure of the underlying seek. The
diagnostic code is absent from the shipping kernel.

| 640 KiB system | X2c MSDOS.SYS | X2d MSDOS.SYS | X2d CHKDSK free memory |
|---|---:|---:|---:|
| Japanese | 38,992 | 39,024 | 514,400 |
| English | 38,992 | 39,008 | 514,480 |

The isolated Japanese kernel matched the full build byte for byte.
On both models, it passed B4 FCBAGE with both B3/C2 configurations,
D1 2D probing, a writable HOSTDRV round trip and execution of the
FEFEh COM from H:. Both full Japanese systems also loaded PROGRAM.EXE
from H: with HOSTDRV, verified all 205 relocated words in the child
and returned 42. All runs used vaeg.

Other X2 review changes remain outside this kernel. VA CLOCK$ uses
`pc88va/VACLOCK.INC` with the VA calendar service. It does not use the
PC BCD checks changed by `3183fa7`. That commit's UMB allocation and
`4d59802`'s private HMA query are excluded. The `c1fceff` edits chiefly
suppress assembler stack accounting warnings. The line editor portions
of `810e47c` are considered separately in X4.
