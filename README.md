<img width="150" height="150" align="left" style="float: left; margin: 0 10px 0 0;" alt="MS-DOS logo" src="https://github.com/Microsoft/MS-DOS/blob/main/.readmes/msdos-logo.png">   

# MS-DOS v1.25, v2.0, v4.0 Source Code

This repo contains the original source-code and compiled binaries for MS-DOS v1.25 and MS-DOS v2.0, plus the source-code for MS-DOS v4.00 jointly developed by IBM and
Microsoft.

The MS-DOS v1.25 and v2.0 files [were originally shared at the Computer History Museum on March 25th, 2014]( http://www.computerhistory.org/atchm/microsoft-ms-dos-early-source-code/) and are being (re)published in this repo to make them easier to find, reference-to in external writing and works, and to allow exploration and experimentation for those interested in early PC Operating Systems.  

## NEC PC-88VA port

The default branch [main](https://github.com/FreeDOS-88VA/MS-DOS/tree/main)
contains the PC-88VA port. The original Microsoft tree is preserved on
[upstream/microsoft](https://github.com/FreeDOS-88VA/MS-DOS/tree/upstream/microsoft).
For an older checkout, see [Updating an existing clone](docs/R3-release.md#updating-an-existing-clone).

```sh
git clone https://github.com/FreeDOS-88VA/MS-DOS.git
cd MS-DOS
make
make check
```

This produces the Japanese 2HD disk `out/msdos4-pc88va-2hd.d88`,
its `.xz` copy and `SHA256SUMS`.
You need a C compiler, GNU make, Python 3.8+, and xz. A Git checkout also
needs Git to fetch the locked emu2 source on the first build; the source
tarball bundles it and builds offline. See [BUILD.txt](BUILD.txt) for
`make check`, `make dist`, and `make clean`. Pull requests run a clean
build and checksum check. [Dated release tags](docs/R3-release.md)
prepare a draft for manual publication.

Run `make -j2 all check dev hdd` to also build the separate MSC/MASM
floppy set and a 40 MB SASI HDD with DOS and the development tools.
See [BUILD.txt](BUILD.txt) for boot and sample program instructions.

The VA port includes [selected fixes and MORE](docs/B2-dos40-bugs.md),
[DELTREE](docs/X3/deltree.md), [MOVE](docs/X3/move.md),
[MEM /C](docs/X3/mem.md), [KEDIT](docs/X5/edit.md) and fixes to [LABEL](docs/X3/label.md)
and [ASSIGN](docs/X3/assign.md)
from [tsupplis/msdos40-kernel](https://github.com/tsupplis/msdos40-kernel),
which builds on [Howard M. Harte’s MS-DOS 4.01 reconstruction](https://github.com/lotharsm/MS-DOS/tree/dos-4.01-reconstructed).
See the [upstream inventory](docs/X0-upstream.md) for the revisions and VA compatibility checks.

The 2HD disk includes [VZ Editor](vendor/vz/README.md), [Ng](vendor/ng/README.md), [JSTEVIE](vendor/jstevie/README.md), [less](vendor/less/README.md) and VA98.COM.
Use `NG NOTE.TXT` to edit a Shift-JIS file. AUTOEXEC.BAT starts `JFP FEP` at boot. Save with Ctrl-X Ctrl-S and quit with Ctrl-X Ctrl-C.
For vi, run `VI NOTE.TXT`, press i to insert, then Esc and ZZ to save and quit.
View a Shift-JIS file with `LESS NOTE.TXT`. Space pages forward, b pages
back, / searches for text and q exits.

Run [`EDIT NOTE.TXT`](docs/M11-edit.md) for the PC-Engine ROM editor.
F10 saves and returns to DOS. The previous EDIT is now
[`KEDIT NOTE.TXT`](docs/X5/edit.md), with Ctrl-S to save and Ctrl-Q to quit.

Run [`GWBASIC`](vendor/gwbasic/README.md) for the PC-88VA text build of
Microsoft GW-BASIC, or `GWBASIC DEMO.BAS` to run a program. F2 runs
the current program and `SYSTEM` exits. Graphics and sound are unsupported.

Run `BASIC` for the machine's N88 Japanese BASIC V3, or `BASIC /87`
on a VA2 with an 8087. Keep the default `BIOSAREA=1340`. After `SYSTEM`
returns to DOS, `CLS 3` clears both text and graphics. Plain `CLS` clears
only text. See [ROM BASIC and CLS](docs/M10-basic.md) for limitations.

For [Ichitaro Ver. 3](docs/N1-va98.md#japanese-input), use 640 KiB
and unload resident VA98. Run `VA98 JXW.COM`.
Press ZENKAKU, type `nihongo`, press Space and confirm with Return
to insert 日本語. The project front end uses the VA dictionary.

For Japanese QuickC 2.0, [VA98](docs/N2-quickc.md) provides basic
keyboard, cursor and direct text display support. Boot media run
`VA98 /R` from `AUTOEXEC.BAT`, so use `QC HELLO.C` directly.
`VA98 /S` checks residency and `VA98 /U` removes the resident
handlers before a single launch with `VA98 QC.EXE HELLO.C`. Both modes need exclusive
use of the VA I/O traps.

For [Japanese MS-C 5.1A](docs/N5-msc.md#large-model-library-with-setup-l),
use `VA98 SETUP.EXE /L` from the Setup disk to build the
large-model library. The timer runs on the VA vertical retrace interrupt.
With VA98 resident, run `SETUP /L` directly.

For [Japanese MS-C 6.0](docs/N7-msc60.md), run
`VA98 SETUP.EXE` from the Setup disk, or just `SETUP` with VA98 resident.
The DOS installation guide includes a test for all six memory models.

At an empty COMMAND prompt, press **Up** to [recall the previous
nonblank command](docs/X4/history.md). On a nonempty line, **Ctrl+B**
moves back one character and **Ctrl+A** moves to the beginning.
[Edit the line](docs/X4/cursor.md) and press Return to run it.

For the SASI boot menu, PC-Engine capture procedure, and current test limits,
see [D5 — SASI dual boot](docs/D5-dual-boot.md).

### Experimental 896 KiB text mode

With 640 KiB of main RAM, remove `REM` from the `INSTALL` line in
`CONFIG.SYS` and reboot. It points to `VRAM.COM` on the floppy and
`C:\DOS\VRAM.COM` on the SASI disk. The default leaves graphics
memory available and loads `VA98 /R` from `AUTOEXEC.BAT`. To use the
project Japanese input in this mode, run `JFP FEP` **before** `VRAM`.
For automatic startup, put `INSTALL=JFP.COM FEP` (or
`INSTALL=C:\DOS\JFP.COM FEP`) before the VRAM line in `CONFIG.SYS`.
From the command line, unload VA98 with `VA98 /U` before running `VRAM`.
Use a disposable disk in vaeg for testing. Physical machines have not
been verified.

The memory test erases all graphics planes. DOS then owns A0000h
through DFFFFh as an additional 256 KiB of conventional memory.
The resident code and stack consume a small part of main RAM.
In this mode DOS uses a native text console for Shift-JIS, attributes,
scrolling, cursor movement, and the key/composition row. It does not call
the ROM text BIOS (INT 83h). The ROM JFP front end is unavailable; an
already initialized project FEP can still use the ROM dictionary. Run
`VRAM` again to report the active mode. Reboot without the VRAM `INSTALL`
line to restore graphics.

Both `CLS 3` and `CLS.COM 3` clear text only in this mode. ROM BASIC
(including `/87`) and VZ refuse to start. Bundled GW-BASIC supports native
text mode in 80×25 and 80×20 with DOS key labels enabled. It borrows the
key row while running and returns it to DOS for `SHELL` and `SYSTEM`.
Redirected sessions do not take over the console. Other software that
changes the memory map or writes video RAM directly can corrupt DOS memory. Do not use graphics utilities or install this extension
while a graphics or direct video TSR is resident.

### BIOS work area

`CONFIG.SYS` can set `BIOSAREA=` to a hexadecimal segment from `1000` to
`1340`. The default (`1340`, `DEFAULT`, or `NEC`) preserves the ROM's
whole work area. Lower values let DOS use the RAM from that segment up
to `1340:0`, exclusive. SYSINIT allocates disk buffers from the bottom
of that area, then the SFT, FCBS and CDS as space permits. ROM services
that write there can overwrite cached sectors or file tables and damage
files: editor init (`INT 94h`) writes at `10408h`, VA2 printer expansion
(`INT 98h`) uses `112B4h–113E1h`, and extended graphics (`INT 87h`)
uses `11400h` to about `130ABh`.

`1120` preserves the ROM hook and default tables (`10400h–111E3h`), but
not the VA2 printer-expansion state. `1140` preserves both and gives the
graphics work area to DOS. Leave the default if you need all the ROM
services. See [C2 — BIOS work area](docs/C2-biosseg.md).

At boot, before measuring conventional memory, IO.SYS writes zero to
the PC-88VA RAM bank control port `1D0h` and to `0ECh`, which selects
bank 0 on PC-9801-style bank memory boards configured for that port.
DOS then counts only main RAM in the `80000h–9FFFFh` window, not
expansion RAM left mapped there.

# License

The MS-DOS sources and PC-88VA port code are [MIT-licensed](LICENSE).
The [DOS 4.0 license](v4.0/LICENSE) credits IBM and Microsoft. Both
notices are on the boot disk as `LICENSE.TXT` and `DOS4LIC.TXT`.
[KEDIT](v4.0/src/CMD/EDIT/EDITLIC.TXT) derives from Salvatore Sanfilippo’s
Kilo and tsupplis’s DOS port. Its BSD-2-Clause notice is on the disk as
`EDITLIC.TXT`.
[GW-BASIC](vendor/gwbasic/LICENSE) ships with its MIT notice as `GWLIC.TXT`.
[VZ Editor](vendor/vz/LICENSE) ships with its BSD-3-Clause notice as `VZLIC.TXT`.
[Ng](vendor/ng/LICENSE) has a separate BSD-style license. The disk
includes its notice as `NGLIC.TXT`. See [JSTEVIE notices](vendor/jstevie/LICENSE)
and `VILIC.TXT` for the vi editor and its regular expression library.
The [Less License](vendor/less/LICENSE) covers less and its Japanese extensions.
The disk includes it as LESSLIC.TXT.
The builder in `pc88va/build/` and the top-level `Makefile` are GPL-2.0-or-later;
see [`pc88va/build/COPYING`](pc88va/build/COPYING).
Emu2 in the source tarball retains its own licence (`vendor/emu2/LICENSE`).

# For historical reference

The source files in this repo are for historical reference and will be kept static, so please **don’t send** Pull Requests suggesting any modifications to the source files, but feel free to fork this repo and experiment 😊.  

This project has adopted the [Microsoft Open Source Code of Conduct](https://opensource.microsoft.com/codeofconduct/).  For more information see the [Code of Conduct FAQ](https://opensource.microsoft.com/codeofconduct/faq/) or contact [opencode@microsoft.com](mailto:opencode@microsoft.com) with any additional questions or comments.

# Trademarks

This project may contain trademarks or logos for projects, products, or services. Authorized use of Microsoft
trademarks or logos is subject to and must follow
[Microsoft's Trademark & Brand Guidelines](https://www.microsoft.com/legal/intellectualproperty/trademarks/usage/general).
Use of Microsoft trademarks or logos in modified versions of this project must not cause confusion or imply Microsoft sponsorship.
Any use of third-party trademarks or logos are subject to those third-party's policies.
