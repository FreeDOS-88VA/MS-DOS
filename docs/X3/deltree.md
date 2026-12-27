# X3a — DELTREE for VA DOS 4

Use `DELTREE [/Y] path ...`. A path can select a directory tree or a file.
Wildcards may appear in the last component. A final backslash requires
a directory. Each match prompts once unless /Y is present. Only Y or y
on its own line confirms. A negative answer, garbage, or end of input
leaves the match alone. The exit code is zero for success or a declined
prompt, one for invalid syntax, no match or a failed operation. Deletion
is permanent and a later error does not undo earlier matches.

## Origin and VA changes

The upstream [command](https://github.com/tsupplis/msdos40-kernel/tree/fb8c489ce38c7f4cfa1958d0c8827cf0b29ffcc7/commands/deltree)
comes from `1b6a21e` with fixes in `72042f1`, `61a37d2` and `fb8c489`.
Help follows `ec150fa` using DOS 4 utility messages in the executable.
The build uses the existing 8086 compiler, packed DOS structures and
the VA Shift-JIS lead-byte table in both languages.

* Reject names DOS would truncate, devices, UNC operands, repeated
  separators, dot leaves and empty targets. Check actual directory
  entries before constructing each child path. The second byte of 表
  (95 5C) must never start a new component.
* Resolve drive-relative paths and aliases with TRUENAME. Check DOS 4
  current directories and SUBST backing paths before descending. Avoid
  probing unrelated floppy drives. Reject whole-volume patterns such
  as `A:\*.*`, including the corresponding SUBST root. A narrower
  pattern such as `A:\*.BAK` is still a request to remove all matching
  entries, including directories with that extension.
* Read responses from standard input, send questions to standard error
  and check redirected files with IOCTL 4406h before each byte. A plain
  read at EOF can bring up DOS 4's critical error prompt. Ctrl-C, Ctrl-Z,
  EOF or a read error stops further confirmations in this invocation.
* Pass only writable attributes to DOS function 4301h. The DOS 4
  SET_FILE_ATTRIBUTE routine rejects the directory bit even when it
  was already set. Before this change, deleting a hidden, system,
  read-only tree could leave the empty top-level directory behind.

## VA and VA2 checks

Set VAEG, VAEG_ROMS and VAEG_QA as in [X2a](../X2/fat-read.md).
Run in the full checkout with a fresh scratch directory.

```sh
make -j2 all check
scratch=$(mktemp -d)
python3 -B pc88va/build/build.py --messages en --output "$scratch/en"
for model in va va2; do
    python3 -B tests/pc88va/deltree-test.py out/msdos4-pc88va-2hd.d88 \
        "$scratch/ja-$model" "$model" || exit 1
    python3 -B tests/pc88va/deltree-test.py "$scratch/en/msdos4-pc88va-2hd.d88" \
        "$scratch/en-$model" "$model" || exit 1
done
```

The first boot creates the entire fixture and checks the bytes of
each file. The host sets read-only, hidden and system bits on TREE and
ALIAS in the root directory. The second boot checks deletions, protected
paths, working directories, prompts, help and CHKDSK. Both boots compare the FATs
and count allocations on 1024-byte sectors. The test uses a disposable
floppy with no shared host directory.

## Footprint

Against X2d (`7e0ab14`), IO.SYS and MSDOS.SYS are byte-identical.
The Japanese and English executables are each 9,129 bytes.
Each disk also contains the 1,102-byte DOS4LIC.TXT, identical to the
upstream MIT notice after CRLF conversion. The Japanese 2HD disk has
711,680 bytes free and the English disk has 713,728. The only changes
to previously shipped files are README.TXT and the COMMAND.COM build
identification. DELTREE installs no resident code.

## Results on vaeg

VA and VA2 at 640 KiB each passed 53 status checks in both languages,
the three current-directory checks and exact comparisons of surviving
paths and data. CHKDSK returned to the prompt with 514,400 bytes free
on Japanese DOS and 514,480 on English DOS. With the previous attribute
mask, the same directory flags on TREE and ALIAS caused checks 4 and
37 to fail on both machines.

On both machines the first confirmation reader stopped at Ctrl-Z or
Ctrl-C and could then accept a trailing Y for the next target. The
two multi-target cases now preserve both files. Interactive N kept
the tree, and Y removed a second one.

On a separate Japanese run, HOSTDRV mounted a fresh writable scratch
directory. A round trip from H: to A: and back matched exactly.
DELTREE removed the requested nested tree and rejected `H:\*.*`.
The two unrelated files survived. With the host folder mounted
read-only, DELTREE failed and the original tree remained intact.
After unmounting, D1's synthetic 2D
d16 READ ID probe returned its expected wrap and no-ID results on
both models. This tests the 2D BIOS interface. The file operations
ran on 2HD and a mapped drive. No physical hardware was tested.
