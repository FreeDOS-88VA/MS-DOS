# VZ Editor 1.60 for PC-88VA MS-DOS 4.00

Run `VZ NOTE.TXT` on the system floppy or in `C:\WORK` on the SASI
disk. F1 opens the file menu. Press Esc S and Return to save, then Esc Q
and Y to exit. Esc E runs commands through COMMAND.COM.

Use the default 80×25 display and `JFP FEP`. Press ZENKAKU, type
`nihon`, then press HENKAN and KETTEI for 日本. Press ZENKAKU again
for ASCII. F7 and arrow keys have VZ bindings, so use HENKAN and
KETTEI for conversion. Resident mode, EMS, XMS and console capture
are disabled. See VZVA4.DOC on the disk for Japanese instructions.

## Sources

This is the VA4 target of [nakatamaho/VZEditor](https://github.com/nakatamaho/VZEditor)
based on 62f26885e58f68e64b4dc6e72f1c6c6258f4b5ea, with the local
MS-DOS port through 516c3020f19f88b2bc97ef86e78b2b41a51e69ee.
The BSD 3-Clause [license](LICENSE) ships as VZLIC.TXT.
The definitions in def/ come from VZ-PC98. VZVA4.DOC is adapted
from PC88VA4.md. Only the source modules used by VA4 are included.

The DOS build uses the bundled MASM and LINK under emu2, in VZ.LNK
order. KEY98.ASM uses long conditional jumps for three distant targets.
SCRN98.ASM specifies SS for the forward reference to va_dosrows.
Unused external declarations for features omitted from this target
were removed from CORE, DOS, MACRO, MAIN, SCRN and TEXT. No stub
symbols or prebuilt VZ program are needed.
