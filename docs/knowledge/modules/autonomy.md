# Autonomous behavior and standby pacing

- Status: verified on Windows x64 LLVM-MinGW Release with synthetic input, 41/41 CTest. Human gestures and UHD 620 unverified.
- Last verified revision: `0d3174a` plus uncommitted P4 changes
- Evidence: `src/autonomy.hpp` · Autonomy::tick, choose, withdraw, `src/npr/behavior_pose.hpp` · behaviorPose, `src/npr/workbench.hpp` · schedule, gesture, activity, calm, `src/frame_wait_win.hpp` · FramePace, `tests/autonomy.cpp`, `tests/behavior_pose.cpp`, `tests/interaction.cpp`, `tests/desktop_win.cpp` · pacing

## Ownership

Autonomy only names a leaf and its phase. `Workbench` owns the paws, mouse, keys and route. Approach and Return are requests with a watchdog; the route controller decides when a stride may end. `duration` is in nominal milliseconds and is converted at 240 Hz.

`interrupt` never shortens a leaf. It cancels the remaining sequence. A prone leaf must still exit through Wake, and a close-up leaf through Return unless the interrupt delegated travel to the user's request. `withdraw` is the one exception: it drops a leaf that was chosen but has not advanced a tick, because the desk is still finishing a stroke. History and cooldown are recorded on the first advanced tick, not on selection.

Every leaf starts and ends on one of three shared poses: seated, prone or rim. `tests/behavior_pose.cpp` checks both endpoints for the plain performance and both extremes of `Style`, so any permitted successor is continuous without a pairwise blend. Add a leaf by giving it an enum entry, a duration, a pose and a place in `trees`; the tests iterate the enum and fail if a leaf is unreachable.

TrackMouse needs `activity(true)`, which only live Raw Input supplies. Disabling sync calls `forgetPointer`. A key that lands during sleep becomes an anonymous tap: never keep a named landing across a wake sequence.

## Quiet by default

The user asked for a cat that mostly idles and never works the desk on its own. Three rules keep it so, and `tests/interaction.cpp` · unattended checks them for 30 minutes per setting:

- `Workbench::show(Demo)` selects Rest, Keys or Mouse for a desk without live input. The app only uses Rest and Keys. A bare `Workbench` starts in Keys, and `setTyping(false)` means Mouse, because the scripted reels and many tests rely on both. New hosts must call `show(Demo::Rest)`.
- Type, KeyPlay and MousePlay need `keys=true`, which `schedule` grants only during the Keys demonstration. Do not make one of them a breed's habit.
- `Autonomy::rest` sets the gap between sequences. `interrupt` takes the larger of the remaining rest and `pause`. Assigning a short wait there made every keystroke schedule an action two seconds later.

Curl and SideRest hold at phase .5, where both poses are flat, for `nap` ticks. `napping()` ends at once on cancel or a lost `ready`, so the wake latency is still bounded by the leaf length. Naps count as calm. `rehearse` shortens them to two seconds for `turntable --play`.

## Variation

`Autonomy::start` draws a `Style` (pace, vigor, sway, mirror) from the scheduler's seeded generator, so a replay repeats it. `behaviorPose` applies it around `perform`:

- `exact` lists leaves that meet a paw, prop or the pointer. They keep full reach, so vigor never scales a contact.
- `symmetric` lists leaves that may be mirrored. Leaves that depend on the tail side, the keys or the mouse are excluded.
- The ears and tail trail the skull by differencing the pose at `t` and `t-.035`. This keeps no state, so every refresh rate matches. Fade it out before t=1 or the endpoint check fails.
- Lagged channels such as `glance(t-.06)` must finish early enough to reach zero at t=1.

Durations are budgets as well as taste: `tests/interaction.cpp` · sleeping bounds Curl plus Wake before a queued strike, and `tests/autonomy.cpp` bounds one leaf at 3,000 ticks.

`Idle` in `src/npr/idle.hpp` owns everything between leaves. It ticks at 240 Hz inside `Workbench::attend` and has its own seed. Its half-closed lids look cross if held, so sustained lids stay below .55 or close fully.

## Standby pacing

`Workbench::calm` is a statement about the pose, `FramePace` about the clock. The controller still ticks at 240 Hz. The typing demonstration is never calm. A resting desk is, with or without live sync. The idle gaze and weight shift stay calm while the look and rock springs are slow. `tests/interaction.cpp` · standby bounds the head at .03 rad per 33 ms and the paws at .01 unit.

`FocusWindow::target` assumes the frame after a key is one `desktopFrame` away. Call `FramePace::wake` **before** passing `pace.next` to `DesktopInput::receive`, and keep the full rate until the check has expired. Halving the rate without this would push the password recheck and its 40 ms approval limit out of step. An open camera also disables standby because samples are polled per frame.

`Metrics` must be paused after a calm frame, or the 33 ms standby interval counts as a missed frame.

## Verification

Run `ctest --test-dir build -j 8 -R "autonomy|behavior_pose|idle|interaction|gestures|desktop_win|benchmark_report" --output-on-failure`. `turntable --autonomy 60 0 0 <from> <to>` renders a slice of the fixed 30-minute session and logs `frame,leaf` to stderr. Slices share one deterministic run, so render them in parallel and concatenate. The scheduler-only replay in `tests/autonomy.cpp` includes simulated pointer activity and music, so its counts differ from the workbench trace.

`PawCloser.exe --idle|--autonomy integrated 100 out.tsv` opens a real window for about 70 seconds. Judge standby cost against a build with pacing disabled, not against `--baseline`, which runs the scripted walk.
