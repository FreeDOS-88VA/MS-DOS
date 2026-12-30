# Ng for PC-88VA MS-DOS

This is the DOS subset of Ng 1.5 beta 1 (Nihongo Micro GNU Emacs).
The upstream source is [Debian's original archive](https://deb.debian.org/debian/pool/main/n/ng/ng_1.5~beta1.orig.tar.gz),
SHA-256 `990b2ed34f2943da71af6771c0ac9a62c36857d6e6e6ad6e7dc8782860388d3c`.
See [LICENSE](LICENSE) for the redistribution notice. The disk carries
the same text in NGLIC.TXT.

Upstream docs/README.Ng section 4 distinguishes the BSD-style sources
from the GPL regular expression code and parts of the Win32 port.
This tree omits those components, the compiler-error jump command
that depends on regex, SKG, autosave and external FEP control.
No regex or Win32 object is linked. The project build tools and other
programs on the disk retain their own licenses.

## Building

Run `make` at the top of the MS-DOS tree. The build uses Microsoft C
5.10 in 8086 large model, MASM for RAWGETC.ASM, LINK and LLIBCE.LIB
from the MS-DOS tool set. NG.COM is a DOS MZ executable, loaded by its
header. The program exceeds the size of a flat COM image.

Names are uppercased for DOS, paragraph.c becomes PARAG.C, and line
endings and leading whitespace are normalized. The system sources are
from sys/msdos except for CHRDEF.H, TTYDEF.H, TTYKBD.C, TERMCAP.C and
CINFO.C from sys/default. The VA configuration uses DOS console I/O,
a built-in 80-column, 24-row terminal description and Shift-JIS for
keyboard, display, file input and output. SYSDEF.H supplies the memory
function declarations and bzero mapping for the bundled compiler.

## Using the editor

Use the standard 24 text rows with the function-key row visible.
Run `JFP FEP` before `NG NOTE.TXT` for Japanese input. Press ZENKAKU,
type `nihongo`, use Space to convert and Return to confirm. Toggle
ZENKAKU again for ordinary input. Press Ctrl-X then Ctrl-S to save,
and Ctrl-X then Ctrl-C to exit. Use Shift-JIS files with DOS line endings.
