# 3D motion scheduling

- Status: verified on Linux (C++17, Release). Windows menu wiring inspected only.
- Last verified revision: ea72f09bd9f81951f8988ce49f83bc9e215f5196
- Evidence: `src/npr/motion.hpp` · Animator::dispatch, tick, advance, active
- Callers: `src/windows.cpp` · menu, run and `tools/turntable.cpp` · main

## Contract

The menu check mark follows `target()`. Only `dispatch()` changes `playing()`. The latest manual choice disables automatic cues. A demo restart requests Sit and starts its clock after the return to Hold. Breath, blink and tail accents retain their mode until the boundary.

Transition ends after the weight shift and destination contacts. Crawl entry is distinct from a stride. A running stride exits through Brake with all four paws supporting the body. Keep the final swing short enough to land before phase wrap. The host must continue ticking while a request is pending or a segment is still running.

`completed()` is a one-physics-tick flag. A render frame may span several ticks, so use a 240 Hz replay to inspect completion order. At exact tick boundaries the interpolated pose trails the physics state by one tick. The 2D workbench has a separate controller in `src/motion.hpp`.

## Verification

Run `ctest --test-dir build -R posture --output-on-failure` after building. In `tests/posture.cpp`, scheduling and interrupt passed for all 12 directions, first and steady strides, braking, and multi-rate replay. See [the interruption reel](../../NPR.md#interrupts) to reproduce the manual input trace.
