# M23 gate: standalone native TVRAM/TSP

`v4.0/pc88va/VANTEXT.INC` provides near 8086 routines for native 80×25 setup,
row/column positioning, sprite cursor visibility, mode-1 attributes, ANK
cells, standard Shift-JIS pairs, erase/clear, and 1-row RSA scroll. At the end
of the 200-row backing store it copies the 24 retained rows (both planes) to
row zero before publishing the new RSA. The independent label row (address
with DH=FFh) has its own 160-byte range in each plane and never scrolls.
It is off-screen in 80×25. The include owns the screen/sprite tables and a
separate 32-byte cursor pattern; text writes stop below those allocations.
Graphics composition is disabled, but no GVRAM contents are changed.

Setup and the primitive calls do not invoke DOS or BIOS. Each bank-1 window
is limited to at most 32 words, with maskable interrupts disabled and no
stack or caller-buffer accesses. The window restores the original 0153h
value before restoring flags. See the include for the ownership and calling
contracts. The timing and register setup follow MINIX `tsp/direct.c` and the
BNN VA Technical Manual; the window discipline follows MINIX `m5/window.s`.

## Reproduce

Use the staged MASM 5.10/LINK tools and `build/emu2/emu2` as for the incremental
DOS build. Use the benchmark-patched vaeg from `vram-bench.md` and supply
`VAEG`, `VAEG_ROMS`, and `VAEG_QA` as described there. In the milestone
workspace:

```sh
source /tmp/va-qc/env
export VAEG=/tmp/m21bench/build/sdl2/vaeg
python3 tests/pc88va/vram-native-test.py /tmp/va22/test.d88 /tmp/m23-gate
```

Choose a new output directory outside the repo. Run Python with assertions
enabled (no `-O` or `PYTHONOPTIMIZE`). The runner builds the probe with
MASM/LINK and `mz_image` there and builds disposable disks from the fixture. It activates `VRAM.COM` **before** the probe (to make the graphics
planes available in DOS), then takes the display away from DOS entirely. The
probe requires a PSP allocation ending at E000h and bank 4 before writing its
canaries. It poisons INT 83h with a counter-only handler, proves the handler
with one call before the trace interval, and requires no entries during the
exercise. The emulator independently counts software INT 83h instructions
between the tags. The probe stops in place; vaeg captures and exits without
returning control to firmware or DOS.

## Result

Fixture: `/tmp/va22/test.d88`, SHA-256
`ace0c862477e6e39b07eb9e244469779c9f5824fa573e325e46f0c72b2fe3fa2`.
MASM 5.10 assembled and LINK linked the probe. The gate passed on both vaeg
models with the M21 trace patch:

| Model | Rows scrolled | Compactions | Final RSA | INT 83h | Full GVRAM canaries |
| --- | ---: | ---: | --- | ---: | --- |
| VA | 357 | 2 | 0320h | 0 | PASS |
| VA2 | 357 | 2 | 0320h | 0 | PASS |

The raw capture matched all 2,000 visible code and attribute words, plus
five scrolled-off compacted rows, the preserved label row and cursor tables.
The rendered captures matched across models and showed colored ASCII, `あ亜漾`,
a marker at the right edge and the cursor underline on the bottom blank row.
The probe checked invalid row/pair/erase bounds, tested both IF/DF states,
and checked bank restoration and all four 64-KiB canary planes. The host
capture, trace, screenshots, and build logs are in `/tmp/m23-gate`.

**Limits:** Emulator only; no physical-hardware or injected TSP-fault test.
The standalone probe does not demonstrate high-stack safety or capture an
intermediate frame with the cursor hidden.
No 80×20 mode, visible label split, CSI/FEP, or full CP932 extension support.
The INT 83h trace counts vector instructions, not arbitrary ROM execution;
unrelated firmware IRQ service can still run outside bank-1 windows.
Normal boot, IO.SYS, VRAM.COM and bundled display paths are unchanged.
Switching DOS/JFP and bundled callers to native display is M24 work; M23
**does not** remove DOS's INT 83h dependencies while VRAM.COM is active.
