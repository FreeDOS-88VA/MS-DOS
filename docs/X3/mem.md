# X3c — MEM for VA DOS 4

Use `MEM /C` or `MEM /CLASSIFY` to see conventional memory by module in
bytes, followed by the usual summary. `MEM`, `MEM /PROGRAM` and
`MEM /DEBUG` remain available. `/D` is short for `/DEBUG` and `/?`
displays the switches. A successful report returns 0. Invalid arguments,
a broken arena chain or insufficient memory for classification return 1.
Diagnostics go to standard error. If the heap runs out, MEM drops the
partial table and still writes the summary to standard output.

Adapted from [tsupplis/msdos40-kernel commands/mem](https://github.com/tsupplis/msdos40-kernel/tree/60f83cf66d3ec421cc0f66b86d22f3c64c334359/commands/mem)
at `14d1978`, `ec150fa`, `89b8684` and `60f83cf`. Retains the DOS 4
parser and localizes the new text through the existing message catalogs.
No new extended or upper memory code is included. VA uses the end of
the last conventional MCB for the total, even when a resident allocation
above the program prevents MEM from loading all the way to the top.

## Reading the numbers

Each paragraph belongs to one row. The system row covers memory before
the first MCB and DOS-owned allocations including the JFP dictionary.
Named DEVICE and IFS suballocations with matching segment and length
records count separately. The program row includes its environment,
other allocations and all their MCB headers. Modules with the same
name share a row. The reserved system and free rows stay separate even
if a program has one of these names. A missing program name falls back
to the owner segment. Only ASCII letters are capitalized and complete
Shift-JIS pairs survive even if the second byte looks like ASCII.

The free row counts free blocks and MEM's own allocations with headers.
The last line of the traditional summary gives the largest executable
size using MEM's initial PSP allocation. On the Japanese 640 KiB test
boot, the table shows 134,848 system, 6,016 COMMAND and 514,496 free.
The summary shows 514,400 bytes for a program. The 96-byte difference
is MEM's environment plus two MCBs. The English values are 134,832,
5,952, 514,576 and 514,480 bytes.

The detail reports look for a program path only within an actual
environment block belonging to its PSP. They read the environment
segment at PSP offset 2Ch. /DEBUG now locates installed device headers
by physical address in the DOS device list. The old check truncated
the header pointers to one byte and omitted the test device.

## Reproduction

Set the three vaeg variables as in [X2a](../X2/fat-read.md). NASM is
needed for the 8086 probes. From a full checkout run

```sh
make -j2 all check
scratch=$(mktemp -d)
python3 -B pc88va/build/build.py --messages en --output "$scratch/en"
for model in va va2; do
    python3 -B tests/pc88va/mem-test.py out/msdos4-pc88va-2hd.d88 \
        "$scratch/ja-$model" "$model" || exit 1
    python3 -B tests/pc88va/mem-test.py "$scratch/en/msdos4-pc88va-2hd.d88" \
        "$scratch/en-$model" "$model" || exit 1
done
```

The 640 KiB boot uses the shipped CONFIG.SYS. The 256 KiB boot sets
BIOSAREA=1000, loads TESTDEV.SYS, keeps a block above JFP's one-entry
dictionary, and runs three tiny resident programs. Two have the same
Shift-JIS name with trail bytes 5Ch and 61h and a truncated final lead
byte. The third uses the name SYSTEM. The probe records DOS allocation
headers separately from MEM. The host checks every row and the overall
total, then checks that JFP OFF frees 48 bytes. /DEBUG lists VADEV
under TESTDEV. /PROGRAM omits device names. The detail reports use
the three programs' actual KEEP.COM path from the environments.

TAIL.COM passes valid three-byte and 127-byte tails, a count of 128,
an embedded NUL and an embedded CR. It also substitutes a private
wrapping MCB for the first block seen through INT 21h AH=52h.
OOM.COM constructs 96 distinct temporary owners and leaves just
32 paragraphs above the EXE's calculated minimum for the environment,
headers and heap. The test checks the status and separate output
channels and repeats the normal report after both children exit.
It checks the two FAT copies, cluster counts and CHKDSK status on each
disposable 2HD disk. The original X3b MEM returned an error after all
three successful reports in the Japanese control run.

## Footprint

Both builds of MEM.EXE are 22,107 bytes. The Japanese disk has
696,320 bytes free and the English disk has 698,368. IO.SYS and
MSDOS.SYS match X3b byte for byte.

The Japanese VA and VA2 checks also mounted a writable scratch folder
using HOSTDRV. MEM /C showed 12,240 bytes for HOSTDRV, 502,256
free and 655,360 total. Both reports completed before copying and
moving files and unmounting the drive. The synthetic 2D READ ID
and FCBAGE checks ran separately from the command matrix. These are
vaeg results. Physical hardware was not tested.
