# Workbench framing and native measurements

- Revision: `835cd30` plus working tree changes to adapter selection and recovery timing
- Status: Linux GCC 14.2 Release verified. Check the branch run for Windows benchmark_report and WARP. Hardware presentation, real device removal and UHD 620 timings unverified.
- Evidence: `src/npr/study.hpp` · Study::advance, `tools/bench_views.hpp` · views, `tests/baseline.cpp` · framing, schedule, intervals, recovery, `tests/npr_win.cpp` · verify, `src/windows.cpp` · App::run, `src/benchmark_win.hpp` · Benchmark::present

## Framing

The close-up can push the tail behind the far plane even if the projected silhouette fits. Check projected Z as well as X and Y. View::depth sets the reference depth and is embedded by Renderer::compile. Keep every cat vertex out of the 12-unit fade zone defined by edgeCoverage in coat.hlsl. Check the prop edges separately. The props can legitimately leave the window. The offline draw clips to the individual viewport when composing the three widths in one row.

Run `ctest --test-dir build -C Release -R "baseline|benchmark_report|npr|replay" --output-on-failure`. The first test checks 1,200 frames at five angles, including a smallest margin of 14.24 units on Linux. The Windows pixel check and `turntable --bench-scales` use the same seven samples taken after the specified number of ticks at 60 Hz. If cues change, recheck the visible regions and the source of amber pixels. Exclude the orange Esc key by height. At 140% the WARP pivot yielded two amber pixels in the empty half with 4× MSAA. Use a horizontal run of at least three pixels when checking for a visible iris on the occluded side.

## Native timing

Study is a continuous 20-second input cycle using Workbench. Keep it independent of the 25-second interrupted Performance reel. Benchmark::present takes wall-clock milliseconds after successful Present calls. Each new round excludes its own warm-up. Preserve Metrics::start at the first sample so sorting and output time do not contaminate the next round. The native host targets 60 Hz and stays below the 60,000-interval storage limit in a 600-second round.

Use the [Windows commands](../../NPR.md#baseline) for real hardware. Check the last status row before comparing results. Read initial_preference and the selected model before interpreting frame_timing. The latter tests all three rounds against unrounded timing thresholds only. A fallback to another GPU can still pass.

## Recovery

`src/adapters.hpp` · order, `tests/replay.cpp` · adapters, `src/graphics.hpp` · connect. Keep the full LUID across enumeration. Do not compare device vector positions across calls. Drop software devices and put the previous LUID last even in system order. A single adapter can legitimately appear twice. The adapter list records hardware candidates before ranking. A failed preference enumeration restarts from index zero in system order and clears partial results.

`src/baseline.hpp` · RecoveryProbe, `src/windows.cpp` · App::run. The probe reuses the current scene and waits for the first successful presentation on the replacement device before starting the second 20-second leg. Rebase the animation clock there to avoid advancing through the stall. The rebuild time includes device teardown, enumeration, setup and first presentation. Keep it out of the interval distributions. Only a real device loss exercises the driver's failure path. The benchmark_report test uses synthetic timestamps and checks the UTF-8 report, timing boundaries and exclusive file creation.
