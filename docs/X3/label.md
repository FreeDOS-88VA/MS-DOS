# X3d — LABEL on VA DOS 4

`LABEL [drive:][label]` accepts a space after the drive, as in
`LABEL B: DISK ONE`. The label may contain up to 11 bytes. Without a
label the command prompts for one. A blank response followed by a
single Y or y deletes the old label. N or n keeps it. Surrounding
ASCII blanks and tabs are allowed in the answer. Bad input, a missing
answer or a DOS error returns 1. A completed change or refusal returns
0. `LABEL /?` prints a usage line.

## Origin and VA details

Ported from [tsupplis/msdos40-kernel commands/label](https://github.com/tsupplis/msdos40-kernel/tree/fb8c489ce38c7f4cfa1958d0c8827cf0b29ffcc7/commands/label)
at `fb8c489`, with local help following `ec150fa`. The VA version keeps
the DOS 4 message service and adds Japanese and English diagnostics.

* The PSP length bounds command processing. Validate the entire label
  before deleting the old one. Invalid command lines fail even if
  another name could be read from redirected input. Reject a dangling
  lead byte, invalid Shift-JIS trail bytes and pairs exceeding the
  11-byte limit. Preserve pairs spanning the eight-byte boundary.
  DOS/FCB.ASM and DOS/DIR2.ASM handle the inserted dot specially
  for volume IDs. An old name uses the same format during recovery.
* Input through a cooked console handle reads the whole line including
  the final LF. DOS/DISK.ASM retains that byte for the next read if
  only the CR has been consumed. On redirected files, check DOS input
  status before each byte. A read at EOF can trigger INT 24h on DOS 4.
  Accept CR, LF or CRLF. A nonempty final line may end at file EOF.
  Ctrl-C and Ctrl-Z cancel the operation. An empty file cannot request
  deletion.
* Check the FCB delete result and the DOS create and close results.
  A failed creation triggers an attempt to recreate the old label.
  If that also fails, LABEL reports the failed restoration. A close
  failure after creation returns an error and the new label may remain.
  Inspect the result with VOL before retrying. There is no protection
  against an intervening reset or power loss.
* VAIO implements the get-media-ID request. It has no corresponding
  set-media-ID handler. LABEL changes the DOS root directory entry.
  The boot sector, including its format-time label and serial number,
  stays unchanged.

## Verification

Set VAEG, VAEG_ROMS and VAEG_QA as in [X2a](../X2/fat-read.md). The
tests use NASM and two synthetic 1024-byte-sector 2HD disks.

```sh
make -j2 all check
scratch=$(mktemp -d)
python3 -B pc88va/build/build.py --messages en --output "$scratch/en"
for model in va va2; do
    python3 -B tests/pc88va/label-test.py out/msdos4-pc88va-2hd.d88 \
        "$scratch/ja-$model" "$model" || exit 1
    python3 -B tests/pc88va/label-test.py "$scratch/en/msdos4-pc88va-2hd.d88" \
        "$scratch/en-$model" "$model" || exit 1
done
```

The X3c Japanese control set the label to the redirected answer
UNWANTED when given `LABEL B: TRIAL`. A question mark prompted again
and a 12-byte argument silently lost its last byte. The first VA
adaptation could read a Y after whitespace and Ctrl-Z, and could stop
at the critical error prompt on an empty file. Another intermediate
version left a pending console LF. The next invocation asked for
deletion before the user had pressed Return.

LABVIEW.COM captures the 11-byte FCB name after each command.
The batch checks redirection, status codes and Shift-JIS labels
including 藹 (first byte E5h) and 表 (second byte 5Ch). It verifies
SUBST and ASSIGN mappings by reading different files, and checks both
physical disks after undoing the mappings. A file named TRIAL retains
its original data. No raw byte outside the initial volume entry may
change on B:. The keyboard test creates TRIAL, declines deletion and
then accepts it, with a VOL check after each choice.

LABELERR.COM intercepts five cases while a LABEL child is running.
The read and delete errors keep the old name. A failed create with
DOS error 4 restores `ABCDEFG表AB`. A close error leaves NEWLABEL
in the directory. Failing both creation attempts leaves no label and
produces the separate restoration diagnostic. The parent checks the
child's failure status and the number of injected errors, then restores
the interrupt vector.

## Footprint and related checks

LABEL.COM is 5,036 bytes in Japanese and 4,955 in English. Both
still fit in five 2HD clusters. The disks retain 696,320 and
698,368 bytes free, respectively. IO.SYS and MSDOS.SYS match X3c.
On Japanese DOS, LABEL refused to change a writable HOSTDRV share,
after which host file moves and the 2D READ ID probe succeeded.

On both models the Japanese build also set `FAT16 NAME`, then
`ABCDEFG表AB`, on a fresh copy of the 40 MiB SASI image from
[X2b](../X2/allocate.md). Both VOL and CHKDSK completed. A comparison
of the full image found changes only in the 32-byte volume entry
after BOUND.BIN. All results in this section are from vaeg.

On the X2b full native 2TD fixture on VA2, setting `FULL VOLUME`
and then `ABCDEFG表AB` succeeded with all 2,270 clusters allocated.
The sector data outside that directory entry was identical, including
both FATs and the original file. CHKDSK still reported zero free clusters.
