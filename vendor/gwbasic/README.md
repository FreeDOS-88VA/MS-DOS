# Microsoft GW-BASIC for PC-88VA

Start with `GWBASIC` from the 2HD system disk or from `C:\WORK` on the
40 MB SASI disk. The latter finds `C:\DOS\GWBASIC.EXE` via PATH. Try
these lines at the BASIC prompt.

```basic
10 FOR I=1 TO 5
20 PRINT I,I*I
30 NEXT I
RUN
SAVE "SQUARES",A
SYSTEM
```

At DOS, `GWBASIC SQUARES` loads and runs SQUARES.BAS. F1 types LIST
and F2 runs the program in memory. Use `SYSTEM` to leave GW-BASIC.
The existing `BASIC` command launches N88 Japanese BASIC V3 in ROM.

## PC-88VA target

This is an 8086 text build. The default 80×25 display has 24 text
rows and one function-key row. GW-BASIC replaces the DOS labels on
that row until `SYSTEM` returns to DOS. Use `KEY OFF` to hide the
BASIC labels and `KEY ON` to show them again. OEM.ASM maps the VA text and
attribute planes via port 0152h, restores the mapping after each
operation and uses INT 83h for the cursor. INT 82h reads primitive
keys before DOS expands them to command strings. Use alphanumeric
input. The editor has no Shift-JIS or JFP conversion support.

Use SCREEN 0. The eight text colors use VA mode 1, with reverse video
for black text on a colored background. Intensity, blinking and arbitrary
foreground/background pairs are unavailable. Graphics modes, PC display
pages, sound, serial and printer devices, joystick, light pen, cassette
and ON TIMER interrupts are unsupported. Some of these operations return
an error and others have no effect. Programs using PEEK, POKE, INP, OUT
or machine code address the VA itself. IBM PC hardware is not emulated.

## Sources and build

The interpreter derives from Microsoft's [1983 GW-BASIC release](https://github.com/microsoft/GW-BASIC/tree/edf82c2ebf6bfe099c2054e0ae125c3efe5769c4).
It uses the buildable source in [tsupplis/msdos40-kernel](https://github.com/tsupplis/msdos40-kernel/tree/5e06c96d40bf5779f24425ea5aa5be9fa89f6788/gwbasic),
including its MASM fixes and language extensions. That tree builds on
[Diomidis Spinellis's reconstruction](https://github.com/dspinellis/GW-BASIC)
and [TK Chia's fork](https://codeberg.org/tkchia/GW-BASIC/commit/1432e385776554e43784b411eda7b8b2a9709e73).
Stjepan Gros and TK Chia wrote or reconstructed the OEM routines.
The VA driver retains parts of their text editing, display and key logic.
The startup screen retains their credits. The [Microsoft MIT notice](LICENSE)
ships on both media as GWLIC.TXT.

The source filenames are uppercase for the DOS build. GWBASIC.LNK
retains the link order and omits OEMCBK, OEMCOM, OEMEV and OEMSND.
OEM.ASM supplies the VA routines and disabled device entry points.
No IBM ROM, reference executable or prebuilt interpreter is used.
The top-level `make` runs the bundled MASM 5.10 and LINK under emu2.
Use `make -j2 all check dev hdd` for both media and the tool disks.

With VAEG, VAEG_QA and VAEG_ROMS set, run the following in a checkout
with a built disk. Each test needs a fresh path outside the checkout.

```sh
python3 tests/pc88va/gwbasic-test.py va /tmp/gwbasic-va
python3 tests/pc88va/gwbasic-test.py va2 /tmp/gwbasic-va2
```
