# Japanese Microsoft C 6.0 on VA DOS

The vendor README specifies a PC-9800 with an 80286 or 80386 for
development. This is a compatibility test on vaeg VA2 with 640 KiB,
zero 2TD drives and a bootable 40 MB SASI disk at C:. No vendor files
are distributed. Use writable working copies of the original disks.

## DOS installation

With Setup in A: and the current VA98.COM in the root of C:, use
the temporary launcher below. If `VA98 /R` is active, use `SETUP`
for the last line. The original N7 installation test used the old
one-shot launcher.

```dos
A:
C:\VA98.COM SETUP.EXE
```

Choose A: as source, DOS as both host and target, combined libraries
and Emulator math. Choose Y for Small, Medium, Compact and Large.
Use DOS default names and keep the component libraries. Include BIOS,
leave GRAPHICS and PGCHART separate, and skip PWB and the mouse.
Set the first destination to `C:\C6\BINB` and check the other paths
are on C: before confirming directory creation. The temporary directory
was `C:\C6` in this run.

The disk sequence was Setup, Compiler for DOS Systems, Utilities,
Libraries for DOS Systems, CodeView and Programmer's WorkBench.
Even with PWB disabled, SETUP requested its disk for shared tools.
The OS/2 disks were unnecessary for this selection.

Press Return at the library prompt. Library Manager 3.17 combined
the four DOS libraries. SETUP wrote NEW-VARS.BAT and NEW-CONF.SYS in
`C:\C6\BINR`, displayed its completion message and returned to DOS.
The input disks were unmodified. No separate library commands or
application patches were used.

| Library | Bytes | Models |
| --- | ---: | --- |
| SLIBCE.LIB | 283,051 | Tiny, Small |
| MLIBCE.LIB | 286,121 | Medium |
| CLIBCE.LIB | 291,277 | Compact |
| LLIBCE.LIB | 294,861 | Large, Huge |

## Checking each model

Reboot with the VA DOS configuration. The test used FILES=20,
BUFFERS=6 and LASTDRIVE=H, with no VA98 resident. Put
[MSC6CHK.C](../tests/pc88va/MSC6CHK.C) in an empty working directory
and run the commands there. Use a separate name for each build so
a previous executable cannot mask a failed link.

```dos
PATH C:\C6\BINR;C:\C6\BINB
SET LIB=C:\C6\LIB
SET INCLUDE=C:\C6\INCLUDE
SET TMP=C:\C6

COPY MSC6CHK.C MODT.C
CL /AT /DTEST_T MODT.C
MODT
COPY MSC6CHK.C MODS.C
CL /AS /DTEST_S MODS.C
MODS
COPY MSC6CHK.C MODM.C
CL /AM /DTEST_M MODM.C
MODM
COPY MSC6CHK.C MODC.C
CL /AC /DTEST_C MODC.C
MODC
COPY MSC6CHK.C MODL.C
CL /AL /DTEST_L MODL.C
MODL
COPY MSC6CHK.C MODH.C
CL /AH /DTEST_H MODH.C
MODH
```

The `/A` switch selects the model. The `/D` switch supplies the
expected result to the test. The program checks data and function
pointer sizes and a double-precision calculation. A passing run
prints `x=1.25` on the first line and `MSC60-OK` on the second.

### Results on VA2

The compiler identified itself as Microsoft C Optimizing Compiler
6.00A and the linker as Segmented-Executable Linker 5.10. Each
invocation generated a new object file and executable. The linker
opened the corresponding combined library from `C:\C6\LIB` for
each model. Tiny also used CRTCOM.LIB. All six executables printed
`MSC60-OK` and the expected floating-point value.

| Model | Switch | File | Bytes | Data pointer | Function pointer |
| --- | --- | --- | ---: | ---: | ---: |
| Tiny | /AT | MODT.COM | 23,800 | 2 | 2 |
| Small | /AS | MODS.EXE | 24,318 | 2 | 2 |
| Medium | /AM | MODM.EXE | 24,460 | 2 | 4 |
| Compact | /AC | MODC.EXE | 25,850 | 4 | 2 |
| Large | /AL | MODL.EXE | 26,008 | 4 | 4 |
| Huge | /AH | MODH.EXE | 26,008 | 4 | 4 |

The file sizes are observations for this build. The probe covers
compiler and linker operation, stdio, pointers and emulator math.
PWB, CodeView debugging, graphics, mouse support, 8087 math and
physical hardware were outside this test.

### Huge pointer boundary

Large and Huge report the same pointer widths. As a separate test,
compile [MSC6HUGE.C](../tests/pc88va/MSC6HUGE.C) with
`CL /AH MSC6HUGE.C` and run `MSC6HUGE`. This test uses an explicit
`_huge` pointer to a 70,000-byte allocation. It stores four different
values at offsets 0, 65,535, 65,536 and 69,999 and reads them back
before freeing the buffer. The VA2 run printed `HUGE-OK`.
