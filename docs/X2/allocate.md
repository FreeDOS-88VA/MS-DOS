# X2b — Keep partial allocations out of live FAT chains

Source [tsupplis/msdos40-kernel 810e47c](https://github.com/tsupplis/msdos40-kernel/commit/810e47c8a8bfcdc826be986fc5cb056df1f72a16).
This is the allocator portion of the same change as [X2a](fat-read.md).

## Failure before the change

The original DOS allocator temporarily put the first cluster number of
an empty file in FAT entry 0. For an existing file it immediately linked
new clusters to its old tail. It used 001h to mark a pending cluster.
A read error during the scan could return without restoring those entries.

On vaeg VA and VA2, the X2a kernel on Japanese 2HD reported a zero-byte
write after six primary reads, three mirror reads and one INT 24h Fail.
The FAT copies agreed with each other but both contained these errors.
All cluster numbers in the middle column are decimal.

| Case | What was reserved before the fault | On-disk FAT after close |
|---|---|---|
| create | 681 for an empty file | Entry 0 changed from FFEh to 2A9h. Entry 681 held 001h. |
| extend | 681 for a file ending at 680 | Entry 680 pointed to 681 instead of EOF. Entry 681 held 001h. |
| multi | 678 through 681 for an empty file | Entry 0 became 2A6h and the four-cluster chain ended in 001h. |

## Port

ALLOCATE in `v4.0/src/DOS/ROM.ASM` builds an independent chain with an
EOF marker on each new tail and keeps the head on the stack. It publishes
the head to the SFT or links the old tail only on success. On failure
RELEASE frees the pending chain. A null head skips RELEASE, preserving
the D6 fix for a full disk. The FATBYT word stays allocated so the
remaining DOS data offsets do not change.

The VA port retains PACK, UNPACK, RELEASE and the local calling convention.
It checks the upper scan bound before incrementing BX, including for an
FFFFh search hint. It preserves the first cluster in BX across FastSeek_Open
and returns carry clear after successful allocation. No upper-memory or
IFS changes are included.

This does not make disk updates atomic. If a FAT12 entry spans sectors
and both its update and repair fail, the allocator marks the free count
unknown and avoids freeing through an uncertain link. CHKDSK may still
be needed. A power cut or persistent failure during rollback can also
leave orphaned clusters.

## Reproduction

Use the prerequisites in [X2a](fat-read.md). On this FAT12 geometry
entry 682 starts at byte 1023, straddling two FAT sectors. The error
cases keep the second sector cold until the allocation scan reaches
that entry. The full cases disable fault injection. The driver compares
the logical disk before and after the failed write, allowing only the
file timestamp to change. Then it reboots, appends and checks the data,
FAT copies, free space and CHKDSK status. With zero free clusters it
removes the padding file after verifying the failed write.

```sh
scratch=$(mktemp -d)
for model in va va2; do
    for case in create extend multi full exhausted chain; do
        python3 -B tests/pc88va/fat-fail.py out/msdos4-pc88va-2hd.d88 \
            "$scratch/$case-$model" "$model" --case "$case" || exit 1
    done
done
```

### 2HD results on vaeg

VA and VA2 passed all six cases each with the Japanese kernel.
Create, extend and multi returned CF clear and AX zero with INT 24h
called once. The X2a chain case returned CF set and AX = 5.
Full and exhausted had one and zero free clusters respectively for a
two-cluster request. Both wrote zero bytes with no fault injected.
Each failed write preserved both FATs and all other disk bytes except
the timestamp. All twelve normal appends and CHKDSK runs after reboot
passed. For exhausted, deleting PAD.BIN and appending left 1,160,192
bytes free. The space check counts the released padding less the new
cluster, allowing for the boot and test files still on the disk.

A separate instrumentation run on each model set the DPB free count
to the known 593 free clusters before the multi case. Immediately
after the failed write it read FFFFh, as required by the existing FAT
error path. INT 21h AH=36h then returned BX = 0251h (593 clusters)
without a reboot.

The first comparisons used the X2a system with only MSDOS.SYS replaced.
The resulting kernel matches the one in the full rebuild byte for byte.
The corrected exhausted check also passed with the full rebuild.
`make -j2 all check` passed. The Japanese MSDOS.SYS grew from 38,864
to 38,928 bytes. With 640 KiB, CHKDSK reported 514,496 bytes free,
down 64 bytes.

Both models also passed the X2a HOSTDRV round trip, 2D FDPROBE and
FCBAGE tests with the two BUFFERS and BIOSAREA pairs. With the English
build and FASTOPEN A: active, a new directory grew from cluster 681
to a second cluster at 748. A copy of COMMAND.COM used clusters 682
through 718. FC /B found no differences. A host check followed both
chains and verified the copy, the 33 small text files in the directory
and the two FATs. This exercises a successful split FAT12 update.
Failure during the update and repair was not injected.

### FAT16 directory and append across 32 MiB

A 40 MB NEC-layout SASI disk has 1024-byte sectors. The D2 native
FAT16 profile has 512-byte sectors, so it can reach sector 10000h on
the same drive geometry. This also exercises the B2 PD0255 carry
handling. Create a new scratch disk and work on a separate copy.

```sh
python3 -B docs/X2/fat16-boundary.py "$scratch/original.hdi"
cp "$scratch/original.hdi" "$scratch/test.hdi"
```

Boot the 2HD system with the copy as SASI target 0, no 2TD units
and the two floppy letters A: and B:. Run the following commands.

```bat
MD C:\CROSS
ECHO ABCDE>>C:\BOUND.BIN
ECHO GROW>>C:\BOUND.BIN
CHKDSK C:
```

After vaeg exits, compare the result with the pristine fixture.

```sh
python3 -B docs/X2/fat16-boundary.py "$scratch/test.hdi" --check-against "$scratch/original.hdi"
```

The first free cluster is 16337, covering logical sectors 65533–65536.
The script initializes these sectors to nonzero bytes. The new directory
must clear all four, leaving just the dot entries, and the boot sector
must stay intact. The file starts seven bytes short of 32 MiB. The first
ECHO including CRLF brings it to exactly 32 MiB, the second adds six bytes
in a new cluster. The verifier checks the file length and final data,
both complete FATs, the root entries, subdirectory and boot prefix.
Both VA and VA2 passed. CHKDSK reported 3,860 free allocation units
on each model. The corresponding 64 MiB carry with 1024-byte sectors
and FASTOPEN mid-extent truncation remain untested.

### Native 2TD disk full

On VA2 a synthetic native 2TD had one file occupying all 2,270
clusters. COPY from A: to a new file on C: reported zero files copied.
CHKDSK C: reported no free clusters. Both FATs and the original file's
directory entry matched the pre-test image byte for byte.
