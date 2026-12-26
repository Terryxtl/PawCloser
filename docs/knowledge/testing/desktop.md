# Workbench framing and native measurements

- Revision: `0d3174a` plus uncommitted Windows frame timing and desktop changes
- Status: Windows x64 LLVM-MinGW Clang 23.1.4 Release, 17/17 CTest passed including WARP and benchmark_report. [Hybrid hardware probes](../../NPR.md#hybrid-check) completed. Real device removal and UHD 620 timings unverified.
- Evidence: `src/npr/study.hpp` · Study::advance, `tools/bench_views.hpp` · views, `tests/baseline.cpp` · framing, schedule, intervals, recovery, `tests/npr_win.cpp` · verify, `src/windows.cpp` · App::run, `src/benchmark_win.hpp` · Benchmark::present, `src/frame_wait_win.hpp` · FrameWait::until, `tests/desktop_win.cpp` · frameWait

## Framing

The close-up can push the tail behind the far plane even if the projected silhouette fits. Check projected Z as well as X and Y. View::depth sets the reference depth and is embedded by Renderer::compile. Keep every cat vertex out of the 12-unit fade zone defined by edgeCoverage in coat.hlsl. Check the prop edges separately. The props can legitimately leave the window. The offline draw clips to the individual viewport when composing the three widths in one row.

Run `ctest --test-dir build -C Release -R "baseline|benchmark_report|npr|adapters" --output-on-failure`. The first test checks 1,200 frames at five angles, with a smallest margin of 13.35 units on Windows. Jumps and the peek are checked from the front only, down to the invisible bar. The Windows pixel check and `turntable --bench-scales` use the same seven samples taken after the specified number of ticks at 60 Hz. If cues change, recheck the visible regions and the source of amber pixels. Exclude the orange Esc key by height. The ledge sample looks for both paws over the edge, the eyes above it and nothing further down. `layers` compares the desk and cat pictures with the single one. At 140% the WARP pivot yielded two amber pixels in the empty half with 4× MSAA. Use a horizontal run of at least three pixels when checking for a visible iris on the occluded side.

## Native timing

Study is a continuous 20-second input cycle using Workbench. Keep it independent of the 25-second interrupted Performance reel. Benchmark::present takes wall-clock milliseconds after successful Present calls. Each new round excludes its own warm-up. Preserve Metrics::start at the first sample so sorting and output time do not contaminate the next round. The native host targets 60 Hz and stays below the 60,000-interval storage limit in a 600-second round.

Use the [Windows commands](../../NPR.md#baseline) for real hardware. Check the last status row before comparing results. Read initial_preference and the selected model before interpreting frame_timing. The latter tests all three rounds against unrounded timing thresholds only. A fallback to another GPU can still pass.

FrameWait uses a relative one-shot timer for the next active frame. Keep its deadline across message wakes and check the clock again after draining messages. Idle and hidden windows still wait indefinitely for messages. Creation or arming failure falls back to the millisecond timeout. The same 100% auto and integrated probes measured P95 of 24.202–26.873 ms with the timeout and 17.229–17.691 ms with the timer across four 20-second legs per version. These are short host-side samples.

## Recovery

`src/adapters.hpp` · order, `tests/adapters.cpp` · adapters, `src/graphics.hpp` · connect. Keep the full LUID across enumeration. Do not compare device vector positions across calls. Drop software devices and put the previous LUID last even in system order. A single adapter can legitimately appear twice. The adapter list records hardware candidates before ranking. A failed preference enumeration restarts from index zero in system order and clears partial results.

`src/baseline.hpp` · RecoveryProbe, `src/windows.cpp` · App::draw, benchmarkStep. The probe reuses the current scene and waits for the first successful presentation on the replacement device before starting the second 20-second leg. Rebase the animation clock there to avoid advancing through the stall. The rebuild time includes device teardown, enumeration, setup and first presentation. Keep it out of the interval distributions. Only a real device loss exercises the driver's failure path. The benchmark_report test uses synthetic timestamps and checks the UTF-8 report, timing boundaries and exclusive file creation.

Two UMA adapters can have identical Iris Xe names and distinct LUIDs. In that case `recovery switched` establishes only that the LUID changed. Check both selected model names and architecture tags before reporting a discrete-to-integrated transition.

## Desktop input

- Revision: `0d3174a` plus uncommitted Windows input and focus changes
- Status: Linux GCC 14.2 Release, synthetic input and desktop_session verified. [Windows and Ubuntu CI](https://github.com/Terryxtl/PawCloser/actions/runs/50551446200) passed at `c6f981c`. Windows x64 LLVM-MinGW Release passed [registration and desktop checks](../../NPR.md#p2-check); speaker output, physical input latency and session transitions remain unverified.
- Evidence: `src/desktop_win.hpp` · DesktopInput, fillsMonitor, `src/windows.cpp` · App::sync and visibility, `src/desk_input.hpp` · DeskInput, `src/npr/workbench.hpp` · Workbench::tick, `tests/desk_input.cpp`, `tests/desktop_win.cpp`

Keep Raw Input in the interactive host outside the explicit `desktop_probe --registration` smoke test. DesktopInput::enabled reports session consent even when full-screen hiding has removed both Raw Input registrations. Keep the WTS notification active during that pause so a lock still stops input. The owner chose following as the default, so `DesktopSettings::follow` starts true and remembers a stop from the menu. An unreadable settings file clears it for that run, since the file may hold a stop. `App::resumeSync` reads it on launch, on entering the desk, on wake and on WTS_SESSION_UNLOCK, but never on a bare reconnect, which may still show the lock screen. Only the anonymous taps come back. Mapped strikes and the camera stay per session. Every other `sync(false)` leaves `follow` alone; only the menu item clears it. The benchmark, turntable and 2D demo do not subscribe. Only a make event approved by TapGuard reaches Workbench::tap. The default request is anonymous. Never forward raw packets, device handles or typed text.

`src/board.hpp` · Board::find, `tests/desktop_win.cpp` · keyPrivacy, `tests/desk_input.cpp` · namedKeys. Following key positions needs separate per-session consent. TapGuard retains only the first pending KeyCue and discards it on cancellation or denial. Never substitute a later key while a check is running. The legend is the cap's letter in the active input layout, never the typed character. Pause clears the position permission even when sync consent survives.

`src/npr/desk_paws.hpp` · DeskPaws::work, `src/npr/route.hpp` · Bench::key, `src/npr/renderer.hpp` · Renderer::draw, `tests/npr_win.cpp` · verify. The side of the cap from Bench::key(k, board) selects the paw. Allow inward reach only on a named stroke; delay overlapping central targets and lean for the far row. Verified in uncommitted changes over `d10a73a`. Mapped contacts use the same key travel and color as anonymous ones. Graphics::present draws no key labels. Only music pads populate litPads.

`tools/desktop_probe_win.cpp` · registration. Use a dedicated process without a message pump. On this Windows host GetRegisteredRawInputDevices returned 0x100 for both devices despite requesting DEVNOTIFY as well. Check usage page, both usages, target and sink, rejecting extra flags except DEVNOTIFY. This tests registration, not delivery or hotplug.

The 240 Hz workbench finishes active demonstration strokes before taking live input. A generic stroke lasts 64 ticks, with the other paw available after 32 ticks. Keep DeskInput::pads reachable in LegIK. An in-flight mouse reach must arrive before release, and a new strike waits for the full release. The mouse and paw share one world-space target. Clear pending input on interruption without discarding in-flight strokes. Consume audio once per presentation interval, outside the input callback.

`src/desktop_session.hpp` · DesktopSession and TapGuard, `src/privacy_win.hpp` · FocusProbe, `tests/desktop_session.cpp` · registration and privacy. Only one check is outstanding. Do not cache a negative IsPassword answer across make events. Distinct browser fields may share an HWND. Use GetCurrentPropertyValueEx with ignoreDefaultValue set to TRUE. Reject missing properties, non-boolean replies and focus changes. Never request the control value. The 40 ms approval limit includes the wait for the main thread. `FocusWindow::verdict` also bounds first lookup completion to <16 ms and age from the start of the final query to <8 ms. The separate 120 ms timeout cancels pending checks. Each callback owns its job independently of App and the UI thread never joins a stalled provider.

Keep Workbench::clearIntent for privacy and device boundaries separate from DeskInput::cancel on a normal beckon. The former removes named strokes immediately and silences anonymous ones. Workbench::cancelPending on a drag preserves active contacts. A denied keyboard check must leave mouse feedback intact. Use the [browser field probe](#browser-field-probe) to exercise a real provider separately from CTest.

Run `ctest --test-dir build -C Release -R "desk_input|desktop_session|desktop_win|workbench|baseline" --output-on-failure`. The Windows packet test does not subscribe to user input. It checks coversMonitor with negative coordinates, a taskbar gap, a spanning window and a full-screen client on a different display. The hidden test window checks native edit controls, negative-coordinate resizing and layered transparency toggling. These checks cannot verify actual routing to another process, real playback or event-to-photon timing.

## Native field probe

- Revision: `0d3174a` plus uncommitted desktop probe and timer changes
- Status: Windows x64 LLVM-MinGW Clang 23.1.4 Release, 15/15 [foreground checks](../../NPR.md#desktop-probe) passed at 100%, 40% and 140% with scheduled rechecks, then 15/15 with the synthetic A landing and label. First Present: 9.403–18.439 ms on the latter run.
- Evidence: `tools/desktop_probe_win.cpp` · Fields::pumpUntil, runTrial, `tools/desktop_trial.hpp` · DesktopTrial, `tests/desktop_win.cpp` · trialChecks, `src/privacy_win.hpp` · FocusProbe

Keep `desktop_probe --run` separate from CTest. It needs its own foreground window and two empty read-only native edits. The GUI thread must service messages while waiting for the worker's UI Automation check. Focus loss aborts the run. Only synthetic packets enter DesktopInput::apply. The click while the password field is focused must still reach the mouse. Silence passes a keyboard rejection only with an explicit block decision.

Compare the ear control with an idle copy of the same workbench at identical time steps to exclude breathing. Measure the first successful Present return carrying that change separately from the main thread's verdict. A behavior pass has no timing threshold. This check excludes Raw Input delivery, external providers and display scanout. The automated desktop_win test uses a fake probe at six frame rates without touching foreground focus.

## Browser field probe

- Revision: `0d3174a` plus uncommitted desktop probe and frame-scheduled focus rechecks
- Status: Windows x64 LLVM-MinGW Release, CTest 17/17. [Brave 159.1.101.67](../../NPR.md#browser-probe) passed 25/25 with `--editable --foreground` and scheduled rechecks in both anonymous and synthetic A runs. An earlier plain request 9 ms after a DOM switch still received an explicit password result. Do not retry or override that denial.
- Evidence: `tools/browser_probe.py` · main, `tools/fields.html` · run, hold, `tools/desktop_probe_win.cpp` · browser, stage, `tools/desktop_trial.hpp` · RapidSwitch, DelayedTiming, DesktopTrial::browserPassed, `src/privacy_win.hpp` · FieldProbe, FocusWatch, FocusWindow, `src/frame_wait_win.hpp` · FrameWait::workerUntil,  `src/desktop_session.hpp` · TapGuard::poll, `tests/desktop_win.cpp` · browserTiming, trialChecks, focusChanges

Launch the local page in its own profile so the launcher PID owns the test window. Check that PID before reading the stage marker. The page supplies the expected field independently of UI Automation. Both fields shared one focus HWND in Brave. Recheck the password property on every new request. Only a valid explicit true passes the password trial. An unavailable or stale result also suppresses typing but fails this check. Keep the native EDIT style check separate.

Brave can delay title updates by about 200 ms, even when read every millisecond. Waiting for a title change alone missed 120 ms stages. For a rapid burst, announce a negative target timestamp in advance and publish a positive actual timestamp after the final focus. Validate the packet against that second stamp, accepting 1–14 ms of lag for `rapid` and 15–25 ms for `later`. Never count a late sample in the early group. For pending decisions send before the switch and require the actual change to fall inside the measured interval with a 2 ms margin at each end. Only the test delays the worker or skips three polls.

Keep FocusWatch on the message-loop thread from before keyboard worker submission through consumption or cancellation. Scope EVENT_OBJECT_FOCUS to the focus HWND's process. Never pass a zero PID. A delivered notification vetoes a stale Allow even when the HWND never changes. For `next_frame` keep normal polling and require the switch within 10 ms of the decision. Brave can announce the initial focus with no DOM field change. Exit 3 distinguishes that lone cold miss from a clean run. Do not ignore the first notification or replay that packet. A real switch out of a password field before GetFocusedElement can also return Allow.

After an explicit non-password reply the worker targets 4 ms before the next 60 Hz poll (the following frame if <3 ms remain). Pass the actual deadline from App::run through DesktopInput::receive. The worker, never the UI thread, waits for the timer. Recheck the HWNDs, compare elements and require another explicit non-password reply. Measure age from before the second GetFocusedElement, not worker completion. The `stale` trial keeps a plain field focused and skips three polls. Require worker completion before 40 ms, an `expired` denial and silence. This covers a slow consumer without a WinEvent.

For `early_exit`, `next_frame` and `late_frame`, require the decision before `approvalLimit` (40 ms). `RapidSwitch::protectedSwitch` checks actual and `without_notice` verdicts: `element / element` for `during` and `next_frame`, `changed / expired` for the others. The last two frame trials bracket the scheduled comparison. Keep the C++ trial list in sync with fields.html: omitting `late_frame` can leave an apparently successful 24-step run. Yield near short deadlines to avoid clamped nested page timers. Reject missed timing windows even if the tap was silent. Never disable the hook or send the diagnostic result to TapGuard. The old `changed / allow` results are regressions, not passes. A switch inside either remaining blind interval can still be missed.

Compare `tools/browser_probe.py` with `--editable`, `--editable --foreground` and `--editable --after-click` in separate profiles. The first is an unprepared control. The last sends a left click to the same guard 250 ms before the first synthetic key, with separate desks to isolate feedback. In `src/desktop_win.hpp` · DesktopInput::poll, ForegroundPreparation samples at most every 100 ms during active sync at the desk. Two consecutive samples of the same external foreground HWND permit one attempt. A busy worker does not trigger repeated attempts. The foreground HWND must still match when resolving the focus snapshot.

DesktopInput::apply also attempts preparation on left release. Both paths share FieldProbe::prepare. It only resolves the focused element. The remembered control HWND limits redundant work and never authorizes a key. Reset on pause, stop and interruption. A key cancels preparation and needs a fresh watched check. If the single worker slot remains occupied, suppress the key. See `tests/desktop_session.cpp` · preparation and `tests/desktop_win.cpp` · foregroundPreparation, privacyAndWindow and expect.

Use wall time only to align the local page and probe. Worker stage times use the same steady clock as the main thread and are cumulative from the synthetic event. Read them only after the terminal atomic result. Production FocusProbe uses NoFocusTrace. The browser probe polls at 60 Hz without graphics. Compare ready_ms and decision_ms before attributing a delay to the provider. Use the native probe for Present timing and measure real input and scanout separately.

## Desk audio

- Revision: `0d3174a`
- Status: GCC 14.2 Release verified with synthetic cues. Speaker output and perceptual differences require manual checks.
- Evidence: `src/desk_audio.hpp` · DeskMix::clip, `src/audio_menu_win.hpp` · DeskAudio::select and menu, `src/windows.cpp` · App::menu and run, `tests/desk_audio.cpp`, `tests/desktop_win.cpp` · soundMenu

Keep the PCM bank immutable. PlaySoundA with SND_MEMORY and SND_ASYNC can keep using the previous buffer after the menu changes. Cache the four nonzero gains for each of five voices. Muting a channel skips playback entirely, so a muted cue cannot interrupt the other channel. The Windows backend still plays one clip at a time.

A preview can bypass the live sound switch without enabling Raw Input. Both paths must respect channel mute, suspend and full-screen hiding. Consume each Workbench cue even when playback is off. Run `ctest --test-dir build -C Release -R "desk_audio|desktop_win|desk_input" --output-on-failure`. Neither the menu test nor the PCM test invokes PlaySound.

## Full-screen rules and settings

- Revision: `0d3174a` plus uncommitted desktop settings and full-screen changes
- Status: Windows x64 LLVM-MinGW Clang 23.1.4 Release, 17/17 CTest passed. [Isolated host checks](../../NPR.md#p2-check) verified cross-process hit testing, full-screen matching, recovery and restart. Interactive picker and lock still need manual checks.
- Evidence: `src/windows.cpp` · App::run, menu, visibility, `src/desktop_win.hpp` · fillsMonitor, `src/fullscreen_win.hpp` · FullscreenRules, windowImage, `src/settings_win.hpp` · DesktopSettings, SettingsFile, `tests/settings_win.cpp`

In `src/desktop_win.hpp` · setTransparent, HTTRANSPARENT plus WS_EX_TRANSPARENT alone still returned the overlay from another process's WindowFromPoint. Toggle WS_EX_LAYERED too and set constant alpha 255. Check the underlying window from its own process, not the overlay thread. Also verify a clear corner and visible center to catch composition regressions.

Capture the foreground HWND once per check. Test the client rectangle against the host monitor before querying that same window's process. Only selected-app mode opens a process. A failed image query cannot match. Compare full paths with ordinal case folding. Never add observed paths to the saved list. Keep inMenu set through the file picker so its modal loop cannot feed the workbench.

Only interactive launches load settings, before positioning and showing the window. Keep key-position and camera consent and click-through outside DesktopSettings. The first change creates the file. Version 8 (uncommitted over `d10a73a`) persists `auto_music` after `follow_input`. Versions 1 through 7 load with audio analysis off. `tests/settings_win.cpp` covers migration, saving both states and failed replacement. Versions below 5 always load with `simulate_typing` off, because they saved the old default of true with any other change. Changing a default needs the same treatment. `follow_input` is the deliberate exception: its default became true within version 6, and a stored false still counts as a stop because it guards privacy. Fields keep the fixed order emitted by encode, with numbered paths and forward slashes. A load failure disables writes for that run. Save through a sibling temporary file so a replacement failure leaves the old file intact.

Run `ctest --test-dir build -C Release -R "settings_win|desktop_win|desktop_session" --output-on-failure`. The settings test uses its own hidden HWND and a process-specific directory under the test working directory. It checks path identity, the rule menu, malformed and future settings, UTF-8 round trips and replacement while another reader denies deletion. Keep tests away from the user's actual settings and foreground window.
