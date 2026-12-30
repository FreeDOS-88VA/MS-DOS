# JSTEVIE 1.3 for PC-88VA

The DOS subset of STEVIE 3.69/J1.3 comes from Junn Ohta's
[Vector source distribution](https://www.vector.co.jp/soft/dl/dos/writing/se001469.html)
of 1990-06-18. The SHA-256 digest of jst13src.lzh is
`3528d3e2428b7ca54828ea7bcac218f1df1245525d9583834a7c729efc459e3b`.
The import normalizes line endings, NUL padding, trailing spaces and DOS EOF.
See [LICENSE](LICENSE) and the notices in REGEXP.C and REGSUB.C.
The disk includes the same notice in VILIC.TXT.

The top-level build follows DOS_MSC.MK with Microsoft C 5.10, large model,
8086 code, DOS and SJIS defined. ENV.H selects the built-in 80x24 DOS
console sequences. The port omits termcap, external FEP control and
PC-98-specific display code. CMDLINE.C retains % and # filename substitution
with bounded expansion and omits wildcard expansion. The restricted
GLOB.C and SETARGV.C are excluded.

Run `JFP FEP` before `VI NOTE.TXT` for Japanese input. Press i to insert,
toggle ZENKAKU, type nihongo, press Space and Return, then toggle ZENKAKU
back to alphanumeric input. Press Esc and type ZZ to save and exit.
Use Shift-JIS with DOS line endings. Files must fit in conventional memory.
Keep CRLF lines to 510 bytes of text or less. The port checks FAT free space before overwriting a file, checks for a failed
close after writing and sets readonly on truncated initial reads. It also
accounts for double-byte characters in command entry and backspace.
