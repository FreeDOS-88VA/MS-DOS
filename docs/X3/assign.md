# X3e — ASSIGN on VA DOS 4

`ASSIGN B=A` redirects B to A. `ASSIGN /STATUS` and `ASSIGN /STA`
list the active mappings. `ASSIGN` resets the mappings and leaves the
resident part installed. Successful operations now return 0. A bad
argument or switch produces an ASSIGN diagnostic on standard error
and a nonzero exit code. The message service has a 40-byte field
for the offending argument.

## Origin and VA details

The FCB, environment and return-code changes come from
[4c84712](https://github.com/tsupplis/msdos40-kernel/commit/4c847126d80a51929b8773a3c2fc83621489fdd6).
The parser diagnostics follow
[c45dc4f](https://github.com/tsupplis/msdos40-kernel/commit/c45dc4fb9674dddbc50787a2547d9fc6e5087dec).
The local code also keeps the PSP segment on the stack across DOS
function 49h, points ES back to the message data after a drive check,
and keeps an unpaired drive in the diagnostic for `ASSIGN B /STA`.
The VA private IOCTL handling from D6 (`169ec1a`) stays in place.

For an ordinary or extended file control block, save the drive byte
before resolving drive zero to the current drive. Restore the original
byte after the DOS call. On the first installation only, release the
environment before staying resident and clear the PSP environment
pointer if DOS accepted the release. Transient invocations leave memory
cleanup to DOS.

## Verification

Set VAEG, VAEG_ROMS and VAEG_QA as in [X2a](../X2/fat-read.md).
Use NASM and a vaeg with native VA2 2TD support.

```sh
make -j2 all check
scratch=$(mktemp -d)
python3 -B pc88va/build/build.py --messages en --output "$scratch/en"
for model in va va2; do
    python3 -B tests/pc88va/assign-test.py out/msdos4-pc88va-2hd.d88 \
        "$scratch/ja-$model" "$model" || exit 1
    python3 -B tests/pc88va/assign-test.py "$scratch/en/msdos4-pc88va-2hd.d88" \
        "$scratch/en-$model" "$model" || exit 1
done
```

The Japanese X3d control reported failure even on installation, status
and reset. Its resident PSP still pointed to the old environment and
the FCB check failed. Each new build runs 24 commands on two synthetic
1024-byte-sector 2HD disks. The files on A and B have different data.
The test checks both status switches, the active mapping after errors,
the result after a reset, stderr diagnostics with redirected stdout,
and the contents of both disks. ASGTEST.COM checks the PSP and MCB
using INT 2Fh, then tests FCB find first, open, sequential read and
close with default and explicit B drive numbers in both FCB formats.

On VA2, TDTEST.COM must fail on the unassigned floppy, succeed with
`B=C`, then fail again after reset. It asks for the BD0 identity via
08F6h and reads the first FAT sector via 08F7h. CHKDSK checks C and
the entire synthetic full 2TD image must remain unchanged.

## Footprint and related checks

ASSIGN.COM is 5,913 bytes in Japanese and 5,881 in English. After
installation, MEM /C reports the same 1,600 bytes as X3d, including
the MCB. The full report stays identical through updates and reset.
Both kernels and IO.SYS match X3d. The 2HD disks retain 696,320 and
698,368 bytes free. The MOVE drive mapping and LABEL tests run on
both models and languages. On Japanese VA and VA2, writable
HOSTDRV moves passed while B=A was active. The 2D READ ID probe
passed after reset. FCBAGE and SYSINIT checks also passed.
