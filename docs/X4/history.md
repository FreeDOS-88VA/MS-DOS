# X4a — Command recall on PC-88VA

Press **Up** at an empty COMMAND prompt to recall the last nonblank
command. Edit the text, then press Return to run it. Up and Ctrl-K
produce the same byte on VA. They still insert `^K` on a nonempty
line or without a template. F1 through F10 and the NEC editing keys
continue to work until you enter [cursor editing](cursor.md).
F7 makes the current text the template for the rest
of that input. Canceling with Ctrl-C discards that temporary change.

Each COMMAND instance remembers one line, up to 127 bytes, for its
lifetime in memory. An empty line, spaces and tabs alone, Ctrl-X or
Ctrl-C do not replace the saved command. A batch file's name can be
recalled. The lines executed inside it do not become the history.
A command typed at the console is saved before parsing, including
any arguments and redirection text. Avoid putting secrets on the
command line.

## Origin and changes

The reference is tsupplis/msdos40-kernel's
[original editor](https://github.com/tsupplis/msdos40-kernel/commit/2e12b21e72c7676eaf73ad1d58355673c8f7c68b),
[blank-line handling](https://github.com/tsupplis/msdos40-kernel/commit/9f5cf93a47ff0f2dc4f116d665a1e25326c9b102)
and [kernel review](https://github.com/tsupplis/msdos40-kernel/commit/810e47c8a8bfcdc826be986fc5cb056df1f72a16).
The VA implementation reuses [J1's DBCS editor](../J1-dbcs-kernel.md)
and [NEC key mappings](../J0.3b-editing-keys.md).

* COMMAND/RDATA.ASM keeps the length, text and final CR in 129 bytes
  of resident storage. The command survives transient reloads.
* COMMAND/TCODE.ASM only seeds and saves history at REGCOM when both
  standard handles report cooked console devices via IOCTL 4400h.
  It checks the length, terminator and Shift-JIS pairs on each copy.
  A redirected or raw prompt begins with an empty input template.
* DOS/KSTRIN.ASM treats BX=5641h and CX=4C45h on DOS function 0Ah
  as a private request to enable Up for that call. It resets a
  one-byte flag on every entry. Cooked handle reads via ConSwap
  cannot request recall. The kernel only copies the caller's own
  template, via the existing F3 path. It rewinds the byte position
  first, so skipping a character with F4 does not shorten the recall.
  The kernel holds no saved history. An application using the same
  register pair could trigger this operation on its own template.
* All three edits are conditional on PC88VA. Assembling RDATA, TCODE
  and CPMIO without PC88VA produced byte-identical objects before
  and after this change. IO.SYS and its key translation are unchanged.

## Reproduction

Use the [X2a environment](../X2/fat-read.md) and NASM. The keyboard
test uses disposable 2HD disks with 1024-byte sectors.

```sh
make -j2 all check
scratch=$(mktemp -d)
python3 -B pc88va/build/build.py --messages en --output "$scratch/en"
for model in va va2; do
    python3 -B tests/pc88va/history-test.py out/msdos4-pc88va-2hd.d88 \
        "$scratch/ja-$model" "$model" || exit 1
    python3 -B tests/pc88va/history-test.py "$scratch/en/msdos4-pc88va-2hd.d88" \
        "$scratch/en-$model" "$model" || exit 1
done
```

On the Japanese X3e control, Up after `ECHO TEST` displayed `^K`.
The test checks recall, the 127-byte limit across two screen rows,
insertion after erasing, F1/F3, F4, F7, blanks and both cancellation
keys. HISTAPI checks application 0Ah with a separate template,
a cooked read on handle 0 and character input via 07h. It overwrites
the top 48 KiB of its own allocation to exercise COMMAND's reload.
A second shell starts with no history. The parent retains its line
after the child exits. A redirected child gets a literal `^K`.

The ROM and project front ends convert `nihon` to 日本. The test recalls
`echo 日本`, erases 本 in one keystroke, submits the edited command,
recalls again and writes 日 to a file. The exact file bytes must be
`93 FA 0D 0A`. Canceling an unconfirmed reading must preserve that
command. COPY CON writes `abc` followed by CRLF, and Up recalls the
COPY command.

HISTMODE switches the inherited console handle to raw and back using
4401h. Up in raw mode must still echo `^K`. After returning to cooked
mode, the command that switched to raw must still be the template.
The test also redirects the input and output of child shells separately.
The output file must contain the literal caret pair.

## Footprint

The table shows bytes on a 640 KiB vaeg machine with the shipped
CONFIG.SYS. MEM /C counts MCBs as part of their allocations. Its
largest executable value measures the space usable by one program.

| Measurement | X3e Japanese | X4a Japanese | X3e English | X4a English |
|---|---:|---:|---:|---:|
| MSDOS.SYS | 39,024 | 39,088 | 39,008 | 39,072 |
| COMMAND.COM | 38,023 | 38,317 | 37,649 | 37,943 |
| Largest executable | 514,400 | 514,208 | 514,480 | 514,288 |
| Free on 2HD | 696,320 | 696,320 | 698,368 | 697,344 |

The new kernel takes 64 extra bytes. The first COMMAND allocation
grows by 128 bytes after alignment. Together they cost 192 bytes.
The English COMMAND.COM now occupies one more disk cluster.
The Japanese FEP test also passed on both 256 KiB models. The
unchanged VAIO passed the VA2 native 2TD read check, the 2D READ ID
probe and writable HOSTDRV file moves. The FCBAGE and SYSINIT
regression cases passed on VA and VA2.
