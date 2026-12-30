# QuickC 2.0 on VA DOS

On a 640 KiB VA with the normal text mapping, run the following
from the directory containing QC.EXE. Configure LIB, INCLUDE and PATH
for your own installation first.

```dos
VA98 QC.EXE HELLO.C
```

VA98 passes the remaining command line to the application. Use the
actual executable name including the extension. The two default FCBs
are blank. [VA98 JXW.COM](N1-va98.md) uses the same launcher.
Remove the old `/QC` and `/MSC` options from batch files. VA98 installs
the same services for every filename. The child inherits a Ctrl-C
guard during a temporary launch. Use the program's own exit command.

For the bottom status line, hide the VA function key labels before
launch and restore them on return. In a DOS batch file use the
following lines, replacing each `<ESC>` with one literal byte 1Bh.
The quotes protect the greater-than sign from DOS redirection.
The final escape sequence clears the line containing the quotes.

```dos
ECHO "<ESC>[>1h"<ESC>[2K
VA98 QC.EXE HELLO.C
ECHO "<ESC>[>1l"<ESC>[2K
```

## Resident mode

For several QuickC sessions, install once at the DOS prompt and
start QuickC normally.

```dos
VA98 /R
VA98 /S
QC HELLO.C
```

After closing QuickC, run `VA98 /U` from the DOS prompt. The resident
part takes 1,008 bytes including the PSP. With its DOS allocation header,
the measured cost on both VA and VA2 is 1,024 bytes.
Before upgrading, unload the old copy with its matching VA98.COM or reboot.
It releases its environment and closes inherited handles before staying
resident. It leaves SW3 and the VA memory bank alone. Use a temporary
launch for programs that inspect SW3, including Ichitaro Ver. 3. It does not
install automatically at boot.

| Command | ERRORLEVEL 0 | ERRORLEVEL 1 |
| --- | --- | --- |
| `VA98 /R` | Installed silently | Already installed, conflict or insufficient memory |
| `VA98 /S` | Resident and all six vectors still owned | Absent, temporarily installed or inconsistent |
| `VA98 /U` | Hooks removed and memory released | Absent, ownership changed or DOS error |

Use either resident mode or a temporary launch for a given session. While resident,
the handlers apply to **all programs**. Remove VA98 before using
unrelated applications that need the affected ports or interrupts. Do
not stack another trap owner. If a later TSR hooks one of the vectors,
VA98 refuses removal. Unload the later TSR first, then retry. If another
program hides all six vectors, VA98 cannot detect its previous
installation. In that case reboot before reinstalling.

## Scope

Both modes hook INT 18h, 7Ch and 7Dh for keyboard and display, plus
INT 1Ch, 0Ah and 2Fh for the [timer](N5-msc.md#timer-behavior).
A temporary launch keeps these hooks only during DOS EXEC and also
provides the [INT 6Fh subset](N1-va98.md#temporary-int-6fh-interface)
when that vector is unused. INT 18h
maps basic keyboard operations to VA INT 82h, reports Shift, and records AH=13h cursor positions. Cursor display and some key mappings remain incomplete.

## Direct text display

QuickC writes characters to A000:0000 and attributes to A000:2000.
The VA reads attributes at A000:8000. With stale VA attributes, whole
lines of source could appear black on black. In normal text bank 1,
VA98 checks the display bits of the first and last PC-98 attributes
on INT 18h keyboard calls. When both are set, it translates color and
reverse video for 80 × 25 cells. For matching adjacent JIS words,
it moves the right-half flag from bit 7 to bit 15 in text memory.
This affects applications that read the words back.

When both endpoint attributes return to zero after painting, the
vertical retrace handler resets the VA attributes to standard white
on black. QuickC does this screen switch before running the program
with F5. This heuristic assumes a full screen. Other attribute effects
and restoration of custom console colors are unsupported. Applications
that never poll the keyboard may leave the display out of date.

The native μPD9002 I/O traps deliver IN to INT 7Ch and OUT to INT 7Dh.
In text mode VA98 uses both ranges for ports 0060h and 0062h.
[Temporary editor graphics](N1-va98.md#character-generator) reassigns
both ranges until graphics stop. It handles the GDC
E0h cursor query with a five-byte response derived from the last BIOS
cursor position. From N5, each status read at port 0060h also toggles
bit 5. This lets programs such as Japanese MS-C 5.1A SETUP wait for
both vertical retrace edges. The transitions follow reads and have
no timing relationship to the VA display. Bit 0 still indicates
unread cursor data. This small subset does not emulate a complete GDC.
Without it, the VA2 test read FFFFh and QuickC's screen restoration
divided by 80 with an 8-bit quotient, causing overflow and R6003.

Use only with the I/O traps disabled and available exclusively to VA98.
The range and control registers are write-only. On removal or return
from EXEC, VA98 disables trapping and restores the saved vectors.
The temporary launcher also restores the text
mapping and SW3, including on load failure. VA98 cannot recover another
owner's range settings. Do not run TSR installers as children. A hung application or
a reset prevents cleanup.

The implementation is independent. It requires no MSE, 98IOE binaries
or changes to QuickC. The native trap interface is also illustrated by
CoBit's 1992 98IOE example.

## Test procedure

Run the synthetic tests in [N1](N1-va98.md#verification) with NASM and
vaeg. N2PROBE checks the argument tail, immediate and DX-based I/O,
cursor reply, a physical A key and child status. It checks repeated
JIS conversion, all 2,000 attributes, reverse video and the return to
standard colors on vertical retrace. It compares interrupt
vectors, port reads, bank and SW3 before launch and after a missing
executable, nested refusal and successful execution. The resident test
also checks the environment and handle table after redirected installation,
two install/remove cycles, available memory after removal and refusal to
unload beneath a later INT 18h handler. N6PROBE covers a later INT 1Ch
handler, verifies that both launch modes deliver a single delayed callback
and checks that a process can exit with an event pending. Its callback
target stays in the test TSR so the next process can detect late delivery
without executing code in freed memory.

For the separate local application test, use a disposable 40 MB SASI
disk on a VA2 with 640 KiB and zero 2TD drives. The disk was C: with
those settings. The Japanese QuickC 2.0 files were manually staged
from private media. For this test only, the tools, standard headers
and libraries were in the root. The following built the small-model
library and opened a source file containing a main function that calls
puts("VA-QC-OK") and returns zero.

```dos
PATH C:\
SET INCLUDE=C:\
SET LIB=C:\
COPY SLIBC.LIB SLIBCE.LIB
LIB SLIBCE.LIB +SLIBFP.LIB +EM.LIB;
VA98 QC.EXE HELLO.C
```

In vaeg the editor accepted A and Backspace, F5 built and ran HELLO.EXE,
the program printed VA-QC-OK and exited with status 0, and Return
brought back the editor. The same workflow worked with `VA98 /R`
followed by `QC HELLO.C`. The attempted F10, F, X sequence did not exit
the IDE. Source saving, debugging and physical hardware remain
unverified. No vendor files are included.

With N13, the VA2 SASI test also checked rendered screenshots from
the installed IDE. The Japanese menu, full HELLO.C listing, help for
`#include` via F1 and the status line were readable. F5 displayed
`VA-QCENV-OK` with exit code 0. Return restored the editor.

## Installing from floppy disks

N4 was tested with Japanese QuickC 2.0 on vaeg VA2, 640 KiB, zero
2TD drives and a bootable 40 MB SASI disk at C:. Use a writable
working copy of each floppy. SETUP writes SETUP.INI to the Setup
disk. The test began with VA DOS, VA98.COM and a small HELLO.C on
the hard disk, with no preinstalled QuickC files. MSE and patches
to the applications were unnecessary.

1. Boot the updated VA DOS from C:, run `VA98 /R`, insert the Setup
   disk in A:, switch to `A:` and run `SETUP`.
2. Choose menu 1, source A: and destination C:. Accept the default
   directories under `C:\QC` and `C:\TMP`. Supply Setup, Utility and
   Advisor in that order when prompted.
3. Choose menu 2 with the same drives. Select the small model and
   EM.LIB. Accept the defaults to include and merge Graphics, PGCHART
   and KKIF. Supply Advisor and Library. SETUP runs LIB.EXE and
   builds `C:\QC\LIB\SLIBCE.LIB` (379,749 bytes in this test).
4. Finish setup, reinserting Setup when prompted. After the README
   notice, press Return to get back to DOS. Review NEW-VARS.BAT and
   NEW-CONF.SYS under `C:\QC\BIN`. The test kept the existing VA boot
   configuration and skipped the MOUSE command in NEW-VARS.BAT.

The following commands set the paths for the current session and
exercise the command line and the IDE. HELLO.C uses stdio.h and prints VA-QC-OK.

```dos
C:
CD \
PATH C:\QC\BIN
SET LIB=C:\QC\LIB
SET INCLUDE=C:\QC\INCLUDE
SET TMP=C:\TMP
QCL HELLO.C
HELLO
COPY HELLO.C TEST.C
QC TEST.C
```

HELLO printed VA-QC-OK. In the IDE, F5 built a fresh TEST.EXE,
printed VA-QC-OK and returned status 0. Return restored the editor.
Other memory models, the mouse driver and graphics output are untested.

### Fixed disk regression test

DOS INT 21h AX=4408h uses the busy bit of block driver command 15
to identify fixed media. Previously C: returned AX=0 with carry clear
and SETUP asked for a user floppy in C:. The SASI driver now returns
status 0300h, so DOS returns AX=1 with carry clear. This change is in
IO.SYS. Updating VA98.COM alone leaves the old behavior in place.

With NASM and the [vaeg test environment](N1-va98.md#verification),
run this from the repository root. It uses a synthetic 40 MB image
on VA2 and VA and requires no application disks.

```sh
python3 -B tests/pc88va/sasi_fixed.py out/msdos4-pc88va-2hd.d88
```
