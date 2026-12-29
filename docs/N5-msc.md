# Japanese Microsoft C 5.1A on VA DOS

The local test uses vaeg VA2 with 640 KiB, no 2TD drives, and a
bootable 40 MB SASI disk as C:. Use the updated IO.SYS and VA98.COM.
Mount writable copies of the Setup, Library and Utility disks in A:
when requested. The original application binaries require no patches.
No application files or disk images are included.

## Large-model library with SETUP /L

Use the current version of VA98.COM and the Japanese MS-C 5.1A Setup and
Library disks. The example assumes LIB.EXE from the Utility disk is
already in C:\BINB. Start with an empty C:\LIB on a disposable disk or
back up an existing installation first. Put Setup in A:. The example
uses a temporary launch. If `VA98 /R` is already active, use `SETUP /L`
for the last line.

```dos
C:
CD \
PATH C:\BINB;C:\BINR;C:\
SET LIB=C:\LIB
A:
C:\VA98.COM SETUP.EXE /L
```

1. Enter `A:` for the source. Choose combined libraries, DOS real
   mode and Emulator. Leave OS/2 protected mode, 8087 and Altmath off.
2. Set Small, Medium and Compact to N and Large to Y. Choose DOS
   default names and keep the component libraries. Leave the FORTRAN
   and legacy SETARGV options off.
3. Answer N to the questions about changing settings. Confirm
   `C:\LIB` as the destination. Insert the Library disk when requested
   and press Return. Press Return again at the combination prompt.

SETUP launched Library Manager 3.11, combined LLIBCR.LIB, LIBH.LIB,
EM.LIB and LLIBFP.LIB, printed `Done!` and returned to DOS.
The resulting `C:\LIB\LLIBCE.LIB` was 224,005 bytes. This operation
did not need the Tools disk. Full installation is a separate test.

At N10 the VA2 test repeated this procedure on a fresh 40 MB SASI
disk with `VA98 /R` and plain `SETUP /L`. The resulting LLIBCE.LIB
was again 224,005 bytes. With VA98 still resident, `CL /AL HELLO.C`
and `HELLO` printed `data=4 code=4 fp=1.25` and `VA-LARGE-OK`.

For these tests the compiler, linker and headers were staged in C:\
and the librarian in C:\BINB. The library directory started empty.
With the paths set for your installation, run `CL /AL HELLO.C` and
then `HELLO`. The linker opened the new LLIBCE.LIB. A test with
`sizeof(char *)`, a function pointer and `printf` printed
`data=4 code=4 fp=1.25`. The compiler warned C4046 for `&main` in
the first test. This second test compiled without warnings with
`CL /AL SIZE.C` and printed `LARGE-OK`:

```c
int main(void) {
    int (*fn)(void) = main;
    if (sizeof(fn) == 4 && sizeof(char *) == 4) puts("LARGE-OK");
    return 0;
}
```

The launcher provides the keyboard, GDC and timer services together.
During a temporary launch SETUP inherits the Ctrl-C guard, so use its
own exit option to cancel.

### Timer behavior

VA98 handles PC-98 INT 1Ch AH=02h as a single delayed event. ES:BX
points to an IRET routine. CX counts 10 ms units, with zero meaning
65,536 units. A new request replaces the pending event. Other functions
chain to the previous handler. A temporary launch restores the
original vectors on return from EXEC, including a failed launch.
Resident VA98 keeps the hooks until `VA98 /U` and discards any
outstanding event before unhooking.

The VA vertical retrace interrupt (INT 0Ah) provides the clock. In the
standard 400-line mode, one tick is about 18 ms. VA98 waits
`ceil(units * 141 / 250) + 1` interrupts to allow for a partial first
frame. Different refresh rates change the delay. A masked interrupt
stops the countdown. Delivery waits while DOS is busy. The callback
runs on the interrupted stack with interrupts disabled, before the
original handler acknowledges IRQ2. Keep it short and avoid DOS calls.

VA DOS signals process exit via INT 2Fh AX=1122h before freeing the
process arena and AX=111Dh during final cleanup. Either notification
cancels the event, including when a nested child exits.

## Earlier full SETUP test with VA98 /R

This earlier test pre-created the following directories. The installer
uses the PC-98 timer BIOS when it asks to create a missing destination.
The resident version tested at N5 lacked timer support. SETUP creates
its own subdirectories.

```dos
C:
CD \
MD BINB
MD BINR
MD LIB
MD INCLUDE
MD SOURCE
MD TMP
VA98 /R
A:
SETUP
```

Choose C to continue and enter A: as the source drive. Select
combined libraries, DOS real mode, emulator math, the small memory
model and DOS default library names. Choose N at each prompt asking
whether to change the settings. For the first destination, enter
`C:\BINB` explicitly. Check the remaining defaults point to
`C:\BINR`, `C:\LIB`, `C:\INCLUDE` and `C:\SOURCE`.

The first screen polls bit 5 of port 0060h for both retrace edges.
Earlier versions returned a constant value for that bit, leaving
SETUP stuck before the first question. [VA98](N2-quickc.md#scope)
now alternates the bit on each status read. This supports polling
without emulating video timing.

## Three-disk test

The Setup, Library and Utility disks supplied the compiler, headers,
component libraries, linker and librarian. SETUP then requested
`A:\CVH.EXE`. PACKING.LST lists this high-resolution CodeView
executable on disk 6 (Tools). The regular CV.EXE and CV.HLP were
already in BINR, with CVPACK.EXE in BINB, all from the Setup disk.
CodeView itself was not tested. The package lists disks 4 and 5 for
OS/2. The DOS test stopped at the Tools prompt, so final configuration
and normal completion of the full installer remain unverified.

For the following tests, the emulator was stopped at the Tools
prompt and a copy of the resulting disk booted with VA98 resident.
No vendor files were manually staged. Set the paths for this session:

```dos
C:
CD \
PATH C:\BINR;C:\BINB
SET LIB=C:\LIB
SET INCLUDE=C:\INCLUDE
SET TMP=C:\TMP
```

With the original components in C:\LIB and no existing SLIBCE.LIB,
this sequence builds a small-model library and runs a test:

```dos
CD LIB
COPY SLIBCR.LIB SLIBCE.LIB
LIB SLIBCE.LIB +LIBH.LIB +EM.LIB +SLIBFP.LIB;
CD \
CL HELLO.C
HELLO
```

The test source in C:\HELLO.C was:

```c
#include <stdio.h>
int main(void) { puts("VA-MSC-OK"); return 0; }
```

Library Manager 3.11 produced a 209,613-byte SLIBCE.LIB. C Optimizing
Compiler 5.10 and Overlay Linker 3.65 produced HELLO.EXE. The program
printed VA-MSC-OK and returned to DOS. This test exercises stdio only.

## Library-only SETUP before N6

A separate boot of the three-disk installation used PATH with BINR
and BINB, LIB set to C:\LIB, and `A:\SETUP /L` from the Setup disk.
SETUP looked for the distribution directory tree under the source
path. When prompted for the missing component, the test used A:
with the Library disk. The installer copied the small-model components
to C:\LIB. It then displayed the prompt to start combining libraries
and waited for the PC-98 INT 1Ch timer callback, even after Return.
No LIB.EXE launch was observed on that path. The manual commands
above were tested on a separate copy of the installation.
