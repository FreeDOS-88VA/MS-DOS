# X4b — Editing inside a VA command line

Type a command or recall it with [Up](history.md). With text on the
line, press **Ctrl+B** to move back one character or **Ctrl+A** to
move to the beginning. Either key starts cursor editing for this line.
For example, type `ECHO AC`, press Ctrl+B, type B and press Return.
COMMAND runs `ECHO ABC`.

| In cursor editing | Effect |
|---|---|
| Ctrl+B, Ctrl+F | Move left or right by one character |
| Ctrl+A, Ctrl+E | Move to the beginning or end |
| Backspace, Left | Delete the preceding character |
| Ctrl+D, Del | Delete the character under the cursor |
| Ins or F8 | Toggle insertion and overwrite. Editing starts in insert mode. |
| F9 | Switch to overwrite |
| Ctrl+X | Cancel and start again with the previous command available |
| Ctrl+C | Abort the draft and return to the prompt |
| Return | Submit the whole command, including text to the right of the cursor |

The VA's Left key and Backspace both deliver 08h. The control keys
let the keyboard retain its [NEC definitions](../J0.3b-editing-keys.md).
The usual template functions are available before entering cursor
editing. In cursor editing, unassigned escape-key pairs are consumed.
Return or cancellation ends this mode. Applications, raw console
prompts, redirected input and redirected output keep their normal
DOS input paths.

## Implementation

The editing operations follow the 8086 portions of
[2e12b21](https://github.com/tsupplis/msdos40-kernel/commit/2e12b21e72c7676eaf73ad1d58355673c8f7c68b)
and [810e47c](https://github.com/tsupplis/msdos40-kernel/commit/810e47c8a8bfcdc826be986fc5cb056df1f72a16).
VA uses its own input codes, Shift-JIS table and console driver.

* Interactive COMMAND requests the extension via DOS 0Ah with
  BX=5641h, CX=4C46h and a 128-byte buffer. KSTRIN still accepts the
  X4a recall-only request. The two versions share the same history
  mechanism. The new request allows KSTRIN to pass a nonempty draft
  back to COMMAND when Ctrl+A or Ctrl+B arrives. Bit 7 of the length
  signals this handoff. The slot normally used by CR carries the
  logical column modulo 80 and a high bit for Ctrl+B. COMMAND clears
  the length flag and reinstates CR on submission.
* VACUR.INC runs in the transient part of COMMAND. The cooked command
  buffer supplies scratch space until parsing. Insertion, replacement
  and deletion move complete Shift-JIS characters. The new byte count
  must fit before the existing suffix moves. The limit is 127 bytes.
* VA Askloc supplies the physical screen coordinates. Redraw uses
  the VA console's escape position command, taking account of a
  delayed wrap after column 80, the extra cell before a full-width
  character at the right edge, and a stale suffix after deletion.
  The DOS logical column controls tab stops.

## Reproduction

Use the [X2a environment](../X2/fat-read.md) and NASM.

```sh
make -j2 all check
scratch=$(mktemp -d)
python3 -B pc88va/build/build.py --messages en --output "$scratch/en"
for model in va va2; do
    for test in cursor history mem; do
        python3 -B "tests/pc88va/$test-test.py" out/msdos4-pc88va-2hd.d88 \
            "$scratch/$test-ja-$model" "$model" || exit 1
        python3 -B "tests/pc88va/$test-test.py" "$scratch/en/msdos4-pc88va-2hd.d88" \
            "$scratch/$test-en-$model" "$model" || exit 1
    done
done
```

The X4a control echoed Ctrl+B as `^B`. EDBYTES checks that a normal
application still receives 02h and 01h. The cursor tests check editing
and actual file bytes, including the limit of 127 text bytes, both
Japanese front ends, and a kanji starting in column 80. The ROM and
project FEP trials produce `93 FA 96 7B 0D 0A` for 日本 followed by CRLF.
On both 256 KiB models an additional trial filled the screen, inserted
a character on the bottom row, removed it and wrote the edited line
to a file after another scroll.

The intermediate build left an extra `ECH` before the edited line
with `PROMPT $E[0m$P$G`. COMMAND now reads the physical column at
the prompt, separately from the logical position DOS uses for tabs.
A tab after a full-width character that wrapped over the last column
keeps its original spacing. The same applies to the single-cell
graphics echoed for Ctrl+T and Ctrl+U.

## Footprint

| Bytes, 640 KiB configuration | X4a Japanese | X4b Japanese | X4a English | X4b English |
|---|---:|---:|---:|---:|
| MSDOS.SYS | 39,088 | 39,168 | 39,072 | 39,152 |
| COMMAND.COM | 38,317 | 39,040 | 37,943 | 38,666 |
| Largest executable | 514,208 | 514,128 | 514,288 | 514,208 |
| Free on 2HD | 696,320 | 695,296 | 697,344 | 697,344 |

The extra 80 bytes of resident kernel code account for the reduction
in the largest executable. The editor adds 723 bytes to COMMAND.COM
on disk. The Japanese file crosses one cluster boundary. The X4b
disk keeps the previous IO.SYS and all other files byte-identical.
