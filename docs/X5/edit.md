# KEDIT on the PC-88VA

Run `KEDIT NOTES.TXT` to open or create a file, or `KEDIT` for an
untitled document. Use `KEDIT /?` at COMMAND or F1 in the editor.
The interface is English on both disks. Document text can be Japanese.
Set `JFP FEP` or `JFP ROM` at the prompt before starting KEDIT.

| Key | Action |
|---|---|
| Ctrl+B / Right | Move one character left / right |
| Up / Down | Move one displayed row |
| Ctrl+A / Ctrl+E | Beginning / end of the logical line |
| Ctrl+P / Ctrl+W | Page up / down |
| Backspace or Left / Ctrl+D or Del | Delete before / at the cursor |
| Ctrl+N then movement | Select text |
| Ctrl+C / Ctrl+X / Ctrl+V | Copy / cut / paste |
| Ctrl+U | Undo, up to five edits |
| Ctrl+F / Ctrl+R | Find / replace all within lines |
| F3 / F4 | Next / previous match |
| F5 in a search pattern | Toggle ASCII case folding |
| Ctrl+G | Cancel a prompt or clear selection |
| Ctrl+O | Open another document |
| Ctrl+S / F2 | Save / save as |
| Ctrl+Q | Quit. Repeat to discard unsaved changes. |

The bindings assume the default VA key definitions. Left and Backspace
both generate 08h. Use Ctrl+B for a nondestructive move. KEDIT uses
DOS CON for both input and display, so it needs no ANSI.SYS or IBM
video BIOS. In the normal 80×25 mode it uses 22 document rows and two
status rows, leaving the bottom row available for the VA labels.
The last status cell stays blank to avoid scrolling.
The Col counter includes tab expansion and the empty cell left when
a two-cell character would start in column 80. The padding never
enters the file.

## Files and recovery

Use DOS 8.3 names and Shift-JIS text. KEDIT checks byte boundaries,
including a 5Ch trail byte as in 表. It accepts ASCII, half-width
kana, structurally valid CP932 pairs, tabs, LF or CRLF line endings
and an optional final Ctrl-Z. It rejects dangling lead bytes and
embedded binary controls. Saving converts LF to CRLF, preserves a
final Ctrl-Z and leaves a missing final newline alone. The line
limit is 32,766 bytes. Available conventional memory limits document
size and undo history.

Save requires space for a temporary file in the same directory.
If the destination has changed, check the name and contents before
confirming with Ctrl+S. On failure, keep the editor open and use
F2 to save elsewhere. If a rollback also fails, the message names
the recovery files. A normal quit restores the console mode.
KEDIT adds no resident code.

## Source and checks

The starting point is the [EDIT source at 9556781](https://github.com/tsupplis/msdos40-kernel/tree/9556781e4dd5fc131a5f21117b8a0591e26a4832/edit)
in the [X0 snapshot](../X0-upstream.md), including the
[search and replace](https://github.com/tsupplis/msdos40-kernel/commit/bf8545d3c650f2e73e58777b5da5afbb5454b772)
and [wrapping](https://github.com/tsupplis/msdos40-kernel/commit/66dcf77e9cb1b3bc8088684e1e761b49c37ca75f)
changes. The Kilo-derived editor carries its own
[BSD-2-Clause notice](../../v4.0/src/CMD/EDIT/EDITLIC.TXT).
The build copies it to EDITLIC.TXT on the disk. The compact-model
8086 build uses the bundled C compiler. SCREEN.C replaces the PC
adapter. EDCORE.C and EDCMD.C move, select, search and replace on
character boundaries.

With the [vaeg environment](../X2/fat-read.md) set up, run

```sh
make -j2 all check
scratch=$(mktemp -d)
python3 -B pc88va/build/build.py --messages en --output "$scratch/en"
for model in va va2; do
    python3 -B tests/pc88va/edit-test.py out/msdos4-pc88va-2hd.d88 \
        "$scratch/ja-$model" "$model" || exit 1
    python3 -B tests/pc88va/edit-test.py "$scratch/en/msdos4-pc88va-2hd.d88" \
        "$scratch/en-$model" "$model" || exit 1
done
```

Each run uses disposable 2HD disks, checks both FATs and compares saved
bytes. It exercises help, paste and undo, CRLF conversion, disk-full
recovery, Japanese search and replacement, both input methods, and
256 KiB operation with a Japanese filename and read-only destination.
The tests use vaeg. Physical hardware and editing directly on 2D or
2TD media remain unverified.

## Original X5 footprint

Before the rename both builds produced the same 37,037-byte EDIT.EXE and 1,386-byte
EDITLIC.TXT. Together they occupied 39 clusters of 1,024 bytes.
The Japanese 2HD image had 655,360 bytes free and the English image
had 657,408. IO.SYS and MSDOS.SYS match X4b byte for byte. The
COMMAND.COM difference is the generated version banner and its length.
