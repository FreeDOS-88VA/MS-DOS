# Japanese Microsoft C 5.1A on VA DOS

The local test uses vaeg VA2 with 640 KiB, no 2TD drives, and a
bootable 40 MB SASI disk as C:. Use the updated IO.SYS and VA98.COM.
Mount writable copies of the Setup, Library and Utility disks in A:
when requested. The original application binaries require no patches.
No application files or disk images are included.

## Before SETUP

Start with the following empty directories. The installer uses the
PC-98 timer BIOS when it asks to create a missing destination. VA98
does not implement that timer service. A warning can stall for the
same reason. SETUP creates its own subdirectories.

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

## Library-only SETUP

A separate boot of the three-disk installation used PATH with BINR
and BINB, LIB set to C:\LIB, and `A:\SETUP /L` from the Setup disk.
SETUP looked for the distribution directory tree under the source
path. When prompted for the missing component, the test used A:
with the Library disk. The installer copied the small-model components
to C:\LIB. It then displayed the prompt to start combining libraries
and waited for the PC-98 INT 1Ch timer callback, even after Return.
No LIB.EXE launch was observed on that path. The manual commands
above were tested on a separate copy of the installation.
