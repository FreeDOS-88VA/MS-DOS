# M21: VRAM.COM console benchmark

Gate: boot a fresh M20 test disk for each workload on both vaeg VA and VA2.
Require a successful DOS write, exact expected visible text, and intact GVRAM
canaries before accepting a bounded guest-clock trace and its event counts.

## Reproduce

Run from the DOS repository root with the normal DOS build prerequisites
(see `README.md`), plus NASM, CMake, Ninja and SDL2 development files. Set
`VAEG_REPO` to the absolute path to a vaeg Git checkout containing the revision
below, and `VAEG_ROMS` to the absolute path to your existing private vaeg ROM
set outside the repository. The ROMs are used in place. Build DOS at M20 in a
fresh external worktree; apply the benchmark patch only to the vaeg source.

```sh
export VAEG_REPO=/absolute/path/to/vaeg
export VAEG_ROMS=/absolute/path/to/vaeg-roms
work=$(mktemp -d /tmp/m21bench.XXXXXX)
git worktree add --detach "$work/dos-m20" 05b3abb
make -C "$work/dos-m20"
image="$work/dos-m20/out/msdos4-pc88va-2hd.d88"

mkdir -p "$work/vaeg-src"
git -C "$VAEG_REPO" archive 2b9f5427319e69d608f4859bf73d343d47e5f6c7 |
    tar -x -C "$work/vaeg-src"
patch -d "$work/vaeg-src" -p1 < tests/pc88va/vram-bench-vaeg.patch
cmake -S "$work/vaeg-src" -B "$work/build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DVAEG_ENABLE_TESTS=OFF \
    -DVAEG_ENABLE_LIBRASHADER=OFF -DVAEG_ENABLE_RECORDING=OFF
cmake --build "$work/build" --target vaeg -j6
export VAEG="$work/build/sdl2/vaeg"
export VAEG_QA="$work/vaeg-src/tools/qa"
for model in va va2; do
    python3 tests/pc88va/vram-bench.py "$image" "$work/gate-$model" "$model"
    python3 tests/pc88va/vram-bench.py "$image" "$work/repeat-$model" "$model"
done
```

After saving any logs you want to keep, remove the external worktree with
`git worktree remove --force "$work/dos-m20"`, then delete the scratch directory.

Each fresh disk activates `VRAM.COM` and does one cooked DOS handle write
(`INT 21h/AH=40h`, stdout to CON) from `D000:1000`. The 16 lines have identical
byte counts and display width in all cases: short ASCII rows from the top,
ASCII interleaved with Shift-JIS pairs from the top, or the same ASCII rows
starting at the bottom so that every measured LF scrolls. Screen setup,
canary initialization/verification, and the shell's completion output are
outside the measured window. The GVRAM test adapts `vram-guard.asm`: check
all four 64 KiB planes after output, including the unchanged payload in the
fourth plane. The batch prints `BENCH-OK PLANES-OK` only after a full DOS
write and a successful memory check.

The probe is **emulator-only**: it tags two otherwise unchanged 0153h writes
using bits ignored by this vaeg revision. The patch extends `--fdctrace`
with the device-access guest clock (`CPU_CLOCK + CPU_BASECLOCK - CPU_REMCLOCK`,
modulo 32 bits) and logs native `INT 83h` instructions by AH. The difference
between the marker timestamps includes small guest marker overhead and any
interrupt activity inside the window. These are *vaeg guest times*, not host
benchmarks or real hardware timing. Bank transitions count changes to the low
four-bit system-memory bank; redundant writes are reported separately by way
of the total write count. Neither count includes markers. INT 83h counts are
vector entries via the instruction, not internal ROM subroutine calls.

## M20 image results

The figures below come from a separately measured incremental M20 fixture,
`test.d88` (SHA-256
`5af6b11c195f8165593501d03dc5a9195f1878d62769078c11b416e5174a5c2f`).
The clean `make` image above need not match that fixture byte for byte.

Clock: 7,987,200 Hz. Each timed write returned all 1,040 bytes. Cold-boot
repeats on each model produced identical timing, counts and display answers.

| Model | Workload | Guest ticks | Guest ms | 0153h writes | Bank transitions |
| --- | --- | ---: | ---: | ---: | ---: |
| VA | ASCII | 6,526,665 | 817.141 | 2,410 | 2,294 |
| VA | Shift-JIS | 8,060,525 | 1009.180 | 3,164 | 3,022 |
| VA | Scroll | 9,415,920 | 1178.876 | 2,470 | 2,304 |
| VA2 | ASCII | 6,578,205 | 823.593 | 2,550 | 2,340 |
| VA2 | Shift-JIS | 7,803,272 | 976.972 | 3,379 | 3,116 |
| VA2 | Scroll | 9,380,225 | 1174.407 | 2,655 | 2,326 |

INT 83h counts were identical on both models:

| Workload | 00h Chuput | 08h Locate | 0Dh Index | 1Ah Getadr | 26h Askloc | 27h Askatr |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| ASCII | 0 | 31 | 16 | 30 | 31 | 31 |
| Shift-JIS | 192 | 122 | 16 | 121 | 314 | 122 |
| Scroll | 0 | 32 | 16 | 32 | 32 | 32 |

Both models displayed all 16 expected rows (`LINE 00` through `LINE 15`),
then `BENCH-OK PLANES-OK` and `A:\>`. For example, the mixed line 15 was
`LINE 15: abcあ亜-abcあ亜-abcあ亜-abcあ亜-abcあ亜-abcあ亜-xyz012`. Scroll displayed
six blank rows before line 00; the non-scrolling runs started at row 1.
The runner checks every workload row and retains the actual TVRAM capture,
decoded `screens.txt`, and raw `vaeg.log` in each scratch `run/` directory.

The separate `vram-guard-test.py` passed on VA2 with the benchmark build and
on VA with stock vaeg `68bb0fd3`. A full guard pass was not established on VA
with the benchmark build: the fixed first capture did not show `HIGH MEMORY OK`,
though the later `PLANES-OK` marker was present. The benchmark's own complete
canary and screen checks passed on both models.

## M22: 16-cell ASCII staging

The incremental M22 image assembled and booted on VA and VA2. Using the same
patched vaeg and the exact M20 fixture above, `vram-bench.py` measured:

| Model | Workload | Guest ticks | Guest ms | 0153h writes | Bank transitions (M20 → M22) |
| --- | --- | ---: | ---: | ---: | ---: |
| VA | ASCII | 6,069,603 | 759.916 | 542 | 2,294 → 434 |
| VA | Shift-JIS | 7,874,679 | 985.912 | 2,155 | 3,022 → 2,016 |
| VA | Scroll | 8,955,434 | 1121.223 | 603 | 2,304 → 444 |
| VA2 | ASCII | 6,112,221 | 765.252 | 671 | 2,340 → 478 |
| VA2 | Shift-JIS | 7,620,178 | 954.049 | 2,366 | 3,116 → 2,102 |
| VA2 | Scroll | 8,915,073 | 1116.170 | 778 | 2,326 → 460 |

ASCII bank transitions fell 81.1% (VA) and 79.6% (VA2), exceeding the 30%
gate. ASCII guest time fell 7.0% and 7.1%, respectively; mixed Shift-JIS and
scroll also took less guest time on both models. INT 83h counts were unchanged
from M20. All six writes returned 1,040 bytes, passed GVRAM canaries, and
produced byte-identical TVRAM captures and decoded screen text versus M20.

With stock vaeg, the cooked console comparison against `/tmp/va19/test.d88`
passed on both models (7,561 → 294 counted ROM calls), as did raw and string
on VA2. The stock GVRAM guard and `ng-test.py --vram` passed on both models.
