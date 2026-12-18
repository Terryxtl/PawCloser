# 3D motion scheduling

- Status: verified on Linux (C++17, Release). Windows menu wiring inspected only.
- Last verified revision: 9c59f54dcdda412c9b62d8812f529ef1738986bd
- Evidence: `src/npr/motion.hpp` · Animator::dispatch, acknowledge, tick, advance, active
- Callers: `src/windows.cpp` · menu, run and `tools/turntable.cpp` · main

## Contract

The menu check mark follows `target()`. Only `dispatch()` changes `playing()`. The latest manual choice disables automatic cues. A demo restart requests Sit and starts its clock after the return to Hold. Breath, blink and tail accents retain their mode until the boundary.

Transition ends after the weight shift and destination contacts. Crawl entry is distinct from a stride. A running stride exits through Brake with all four paws supporting the body. Keep the final swing short enough to land before phase wrap. The host must continue ticking while a request is pending or a segment is still running.

`completed()` is a one-physics-tick flag. A render frame may span several ticks, so use a 240 Hz replay to inspect completion order. At exact tick boundaries the interpolated pose trails the physics state by one tick. The 2D workbench has a separate controller in `src/motion.hpp`.

## Skinning and feedback

`src/npr/motion.hpp` · `select` and `cycle` can start a cue before dispatch. The independent springs affect only ear geometry and the eye material. Keep ticking until they settle even on a seated hold. Compare the body separately from these channels during an interruption.

`src/npr/skeleton.hpp` · `bones::weights` uses the same chains as `Skeleton::skin`, `Ears::point` and `TailBend` in `src/npr/rig.hpp`. The spine blends offsets from the folded neutral profile. A seated-only reference flattens the low waist and fails `posture` silhouette checks. Each leg ends at the sole, 12 units below a front paw target or 11 below a rear target. Use `clearance` for compression and shadow falloff. Project the shadow from Y=0 in `src/npr/contact.hpp`, even during swing.

## Verification

Run `ctest --test-dir build -R "posture|skinning" --output-on-failure` after building. In `tests/posture.cpp`, scheduling and interrupt passed for all 12 directions, first and steady strides, braking, and multi-rate replay. In `tests/skinning.cpp`, binding, contacts and response passed, including a stationary wakeup and return to sleep. See [the interruption reel](../../NPR.md#interrupts) to reproduce the manual input trace.
