# PC-Engine EDIT for DOS 4.00

Run `EDIT NOTE.TXT` to open or create a file. As in PC-Engine, the
filename is required. F10 (終了) saves and returns to COMMAND. If you
want to decide whether to discard changes at exit, use
[KEDIT](X5/edit.md), the previous EDIT.

DOS supplies EDIT.EXE as an external command. The actual editing screen,
keys and function labels come from the machine's ROM. No PC-Engine disk
or resident program is required. Keep the default `BIOSAREA=1340`.
The launcher allocates 128 KiB for text and scratch space in addition
to the program and its runtime.

The launcher uses the single-segment INT 98h interface shared by VA
and VA2. It initializes the editor (AH=00h), runs it (01h) and restores
the display (04h). DOS handles paths and files. The launcher accepts
writable Shift-JIS text with DOS 8.3 names, CRLF or LF, and an optional
final Ctrl-Z. It limits input to 254 bytes per line and 65,279 bytes
after converting line breaks to single NULs. Use KEDIT for longer lines.

Unchanged existing files keep their original bytes. On changes each ROM
row gets a CRLF, including an empty final row. New files end with Ctrl-Z.
Existing files retain their Ctrl-Z convention. Saving uses the same
temporary-file and original-file checks as KEDIT. The disk needs free
space for the edited copy. A failed write can lose unsaved changes.
If EDIT reports a recovery filename, keep it until you check the contents.

## Verification

With the vaeg test environment set, use a new scratch directory outside
the source tree for each run.

    python3 -B tests/pc88va/rom-edit-test.py out/msdos4-pc88va-2hd.d88 /tmp/edit-va va
    python3 -B tests/pc88va/rom-edit-test.py out/msdos4-pc88va-2hd.d88 /tmp/edit-va2 va2

The test uses disposable 2HD media and checks input rejection, Shift-JIS
text, F10, new files, reopening, the DOS prompt, both FATs and saved bytes.

Both tests passed in vaeg with 640 KiB on VA and VA2. On a copy of the
complete 2HD build, both models saved a new file with EDIT, displayed
it with TYPE, opened it with KEDIT and returned to COMMAND. The SASI
image contains both programs. Physical hardware remains untested.
