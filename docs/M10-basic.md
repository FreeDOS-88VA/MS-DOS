# ROM BASIC and CLS on MS-DOS 4.00 for PC-88VA

The standard 2HD disk and the SASI build include BASIC.COM and CLS.COM.
BASIC uses the machine's V3 interpreter. No NEC disk or ROM file is
required to build the commands. The interpreter runs on the VA itself
or in an emulator configured with the corresponding firmware.

Use the default BIOSAREA setting (1340). DOS may use part of the ROM
workspace for disk buffers when this value is reduced. BASIC.COM checks
the limit reported by the matching IO.SYS and refuses to start on an
older build or with a reduced workspace.

On VA2 with an 8087 enabled, try the following commands. For the original
VA or a machine without the coprocessor, omit /87.

    BASIC /87
    10 PRINT SQR(2#)
    RUN
    SYSTEM
    CLS 3

To run a program on disk, enter e.g. `LOAD "MANDEL.BAS"` and `RUN`
in BASIC. Supply the program separately. For the tested ASCII file omit
the comma and A suffix. A full 640 by 400 Mandelbrot render is slow.

## Current scope

* BASIC.COM launches itself as a DOS child so the interpreter gets its
  own PSP, command tail and memory block. The child installs temporary
  handlers in the parent only after loading succeeds. The parent restores
  the vectors when the child exits. Keep the executable accessible
  through startup.
* The PC-Engine drive query uses a single list entry with the DOS drive
  limit. It does not enumerate individual devices. Test with copies of
  files. File writing and extensions for PC-Engine drivers are unverified.
* Graphics support is limited to plotting individual pixels in the
  640 by 400, 16-colour planar mode. Other advanced graphics requests
  are ignored. Changing palettes and display modes can affect the DOS
  screen after SYSTEM. The /87 arithmetic option is independent of the
  graphics interface.
* In DOS, use `CLS 3` to erase text and all four graphics planes, including
  off-screen data. The external equivalent is `CLS.COM 3`. With no argument
  only the text screen is cleared. Neither command restores a saved palette
  or resets the whole display controller.

## Regression checks

Set VAEG, VAEG_ROMS and VAEG_QA as for the other PC-88VA tests. VAEG_QA
points to vaeg's tools/qa directory. After building, run the following
with a new scratch directory for each case.

    for m in va va2 low; do
      python3 tests/pc88va/basic-test.py out/msdos4-pc88va-2hd.d88 "$(mktemp -d)/test" "$m"
    done

The VA case runs a numbered program. VA2 loads an ASCII program twice
under /87 and checks a horizontal line before and after each form of CLS.
The low-memory case checks refusal with BIOSAREA=1000.
