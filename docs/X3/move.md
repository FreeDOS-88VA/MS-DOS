# X3b — MOVE for VA DOS 4

`MOVE [/Y | /-Y] source[,source...] destination`

A source can be a file, directory or pattern. Renaming a directory
requires the same parent directory. MOVE checks this for the entire
list before creating a directory or moving a file. Multiple matches
go into one directory.
MOVE can create missing directory components for multiple files or
a destination ending in a backslash. It asks before creating those
directories and **before replacing an existing file by default**.
The last of /Y (skip confirmation) and /-Y (ask) wins. Only a line
containing Y or y confirms. A declined overwrite skips that match
with status 0. Declining required directory creation or encountering
a move error returns 1. A failure stops the list. Earlier completed
moves stay in effect.

## Origin and decisions

Adapted from [tsupplis/msdos40-kernel commands/move](https://github.com/tsupplis/msdos40-kernel/tree/fb8c489ce38c7f4cfa1958d0c8827cf0b29ffcc7/commands/move)
at `1b6a21e`, `72042f1` and `fb8c489`. Help follows `ec150fa` using
the built-in message catalog. The VA default adds overwrite
confirmation. Scripts expecting unattended replacement should use /Y.

* Resolve and validate source names and targets before changing any
  of them. Reject collisions, device names, UNC paths, names beyond
  8.3, directory moves into themselves, and active directories and
  SUBST roots. A canonical path must stay unchanged when resolved
  again. This catches chained ASSIGN mappings that would otherwise
  select a different drive on the second call to DOS. VAPATH.H
  shares the Shift-JIS and DOS 4 CDS checks with
  [DELTREE](deltree.md). A hidden or system file in the source list
  causes the command to fail. A read-only, hidden
  or system destination file cannot be replaced.
* Within a drive, use DOS rename. For a cross-drive copy, create an
  exclusive sibling with DOS function 5Bh. Check read and write counts,
  confirm EOF at the expected size, save the date and time, check both
  closes and apply attributes before installing the new file. Request
  deny-write sharing while reading. Access through another host process
  can still bypass DOS sharing.
* If replacing a file, rename it to an unused sibling before the final
  rename. On failure restore its name or report its saved location.
  Only after a successful rename can MOVE remove a cross-drive source.
  If source removal fails it reports the retained destination copy
  and any original saved under a temporary name. Do not remove these
  files until their contents have been checked. Names range from
  `~MV000.TMP` through `~MV999.TMP`. This recovery handles reported
  errors. A reset or loss of power can interrupt the sequence.

## Tests

Set VAEG, VAEG_ROMS and VAEG_QA as in [X2a](../X2/fat-read.md).
Use NASM for the small 8086 fault probe. Run in a full checkout.

```sh
make -j2 all check
scratch=$(mktemp -d)
python3 -B pc88va/build/build.py --messages en --output "$scratch/en"
for model in va va2; do
    for cmd in move deltree; do
        python3 -B "tests/pc88va/$cmd-test.py" out/msdos4-pc88va-2hd.d88 \
            "$scratch/$cmd-ja-$model" "$model" || exit 1
        python3 -B "tests/pc88va/$cmd-test.py" "$scratch/en/msdos4-pc88va-2hd.d88" \
            "$scratch/$cmd-en-$model" "$model" || exit 1
    done
done
```

The MOVE test compares the entire live tree on both disposable 2HD
disks and the FAT copies, allocation counts and selected timestamps
and attributes. It checks 47 command results, including the Shift-JIS
second bytes in 表, ソ and Ｂ. Each disk-full case tries replacing a
file and creating a new one. With five clusters free, the test also
checks the first 4,096 bytes written to the subsequently freed space.

On VA and VA2 a mixed list containing a file and a directory used
to move the file first and then fail to move the directory to a
different parent. The two checks use an existing and a missing
destination directory. Both leave the source tree intact.

The ASSIGN test first moves a file through a single mapping.
With H=B and B=A, reading H:\DUP.BIN returns BBB and reading
B:\DUP.BIN returns AAA. Before the second path check, MOVE selected
BBB but moved AAA, deleting the A: copy. The test rejects both a
source and a destination through the chain and checks that both
originals survive.

MOVEFAIL.COM runs five MOVE children and intercepts just the requested
DOS calls. It checks normal error exit and the expected number of faults
and renames. Two cases fail the final rename after moving the existing
destination aside, locally and across drives. Two return premature EOF
or extra data. The last denies deletion of a read-only source after
the copy is installed. It requires the source and its read-only bit,
the new copy, the old destination and an unrelated temporary file to
survive. Earlier commands that skipped the final EOF check incorrectly
published the file in the simulated growth case.

## Footprint and VA checks

The Japanese MOVE.EXE is 12,515 bytes and the English one is 12,483.
Sharing the path routines changes DELTREE.EXE to 9,177 and 9,161
bytes respectively. The resulting disks have 698,368 and 700,416
bytes free. Both kernels and IO.SYS match X3a byte for byte.
On vaeg VA and VA2 at 640 KiB, CHKDSK reported 514,400 bytes free on
Japanese DOS and 514,480 on English DOS.

The Japanese HOSTDRV test uses a new writable folder, moves a binary
file from A: over a file on H:, moves another from a nested folder on
H: to A: and renames a third within H:. It compares the bytes and
checks that the pre-existing ~MV000.TMP remains intact. The 2D D1
test uses BIOS READ ID on synthetic media after unmounting H:.
With a read-only mount, outbound moves and host renames fail.
The inbound move retains the copy on A: and reports that the
original on H: could not be removed. These checks cover emulation only.
