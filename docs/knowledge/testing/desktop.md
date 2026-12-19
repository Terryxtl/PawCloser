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

## Opt-in desktop input

- Revision: `c6f981c`
- Status: Linux GCC 14.2 Release, synthetic input and desktop_session verified. [Windows and Ubuntu CI](https://github.com/Terryxtl/PawCloser/actions/runs/50551446200) passed at `c6f981c`. Real Windows registration, presentation, audio output and session transitions require [manual checks](../../NPR.md#desktop-input).
- Evidence: `src/desktop_win.hpp` · DesktopInput, fillsMonitor, `src/windows.cpp` · App::sync and visibility, `src/desk_input.hpp` · DeskInput, `src/npr/workbench.hpp` · Workbench::tick, `tests/desk_input.cpp`, `tests/desktop_win.cpp`

Keep the Windows registration in the interactive host. DesktopInput::enabled reports session consent even when full-screen hiding has removed both Raw Input registrations. Keep the WTS notification active during that pause so a lock still revokes consent. Do not restore consent after suspend or a session disconnect. The benchmark, turntable and 2D demo do not subscribe. Only a make event approved by TapGuard reaches Workbench::tap. Do not propagate key identity, device handles or text into the controller.

The 240 Hz workbench finishes active demonstration strokes before taking live input. A generic stroke lasts 64 ticks, with the other paw available after 32 ticks. Keep DeskInput::pads reachable in LegIK. An in-flight mouse reach must arrive before release, and a new strike waits for the full release. The mouse and paw share one world-space target. Clear pending input on interruption without discarding in-flight strokes. Consume audio once per presentation interval, outside the input callback.

`src/desktop_session.hpp` · DesktopSession and TapGuard, `src/privacy_win.hpp` · FocusProbe, `tests/desktop_session.cpp` · registration and privacy. Only one check is outstanding. Do not cache a negative IsPassword answer across make events. Distinct browser fields may share an HWND. Use GetCurrentPropertyValueEx with ignoreDefaultValue set to TRUE. Reject missing properties, non-boolean replies, focus changes and results aged 120 ms or more. Never request the control value. Each callback owns its job independently of App and the UI thread never joins a stalled provider. This bounds acceptance time, not the duration of a provider call.

Keep Workbench::clearIntent for privacy and device boundaries separate from DeskInput::cancel on a normal beckon. The former silences both in-flight taps while the latter preserves the active contact sound. A denied keyboard check must leave mouse feedback intact. Exercise a real browser separately because no synthetic packet checks the provider.

Run `ctest --test-dir build -C Release -R "desk_input|desktop_session|desktop_win|workbench|baseline" --output-on-failure`. The Windows packet test does not subscribe to user input. It checks coversMonitor with negative coordinates, a taskbar gap, a spanning window and a full-screen client on a different display. The hidden test window checks native edit controls, negative-coordinate resizing and WS_EX_TRANSPARENT toggling. These checks cannot verify actual routing to another process, real playback or event-to-photon timing.

## Desk audio

- Revision: `c6f981c` plus working tree audio changes
- Status: GCC 14.2 Release verified with synthetic cues. Speaker output and perceptual differences require manual checks.
- Evidence: `src/desk_audio.hpp` · DeskMix::clip, `src/audio_menu_win.hpp` · DeskAudio::select and menu, `src/windows.cpp` · App::menu and run, `tests/desk_audio.cpp`, `tests/desktop_win.cpp` · soundMenu

Keep the PCM bank immutable. PlaySoundA with SND_MEMORY and SND_ASYNC can keep using the previous buffer after the menu changes. Cache the four nonzero gains for each of five voices. Muting a channel skips playback entirely, so a muted cue cannot interrupt the other channel. The Windows backend still plays one clip at a time.

A preview can bypass the live sound switch without enabling Raw Input. Both paths must respect channel mute, suspend and full-screen hiding. Consume each Workbench cue even when playback is off. Run `ctest --test-dir build -C Release -R "desk_audio|desktop_win|desk_input" --output-on-failure`. Neither the menu test nor the PCM test invokes PlaySound.
