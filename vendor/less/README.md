# less for PC-88VA MS-DOS

This port uses the Shift-JIS support from the Japanese version of less
packaged by [NetBSD pkgsrc](https://github.com/NetBSD/pkgsrc/tree/trunk/misc/ja-less).
The base is [less 382](https://ftp.gnu.org/gnu/less/less-382.tar.gz)
by Mark Nudelman. Apply Kazushi Marukawa's patches in this order with
`patch -p1` from the extracted source directory.

- less-382-iso258.patch.gz
- less-382-iso258-259.patch.gz
- less-382-iso259-260.patch.gz
- less-382-iso260-261.patch.gz
- less-382-iso261-262.patch.gz

The patches are in the [NetBSD distfiles archive](https://cdn.netbsd.org/pub/pkgsrc/distfiles/).
Digests match [pkgsrc distinfo revision 1.10](https://github.com/NetBSD/pkgsrc/blob/trunk/misc/ja-less/distinfo).
We stop at 382+iso262 and omit the UTF-8 extension. Both the base and
the Japanese code are distributed under the [Less License](LICENSE),
included as LESSLIC.TXT on the disk.

The tree contains the DOS build subset, with uppercase filenames,
normalized whitespace and DEFINES.H based on defines.ds. The top-level
build uses the bundled Microsoft C 5.10 in large model. SCREEN.C uses
the VA 80x24 DOS console. TTYIN.C reads DOS keyboard bytes and OS.C
leaves keyboard input to the command loop. OUTPUT.C uses DOS writes.
The VA port selects Shift-JIS for text and keyboard input and replaces
the cross-encoding tables in UNIFY.C with literal matching. HELP.C lists
the basic commands. Compression, external commands, wildcard expansion,
regular expressions, tags and lesskey files are disabled.

Run `LESS NOTE.TXT`. Space and b page forward and back, j and k move
one line, g and G jump to the start and end, / and ? search, n repeats,
h shows help and q exits. For Japanese searches run `JFP FEP` before
less. After /, toggle ZENKAKU, convert and confirm the phrase, switch
back to alphanumeric mode and press Return to search.
