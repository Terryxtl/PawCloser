# 3D motion scheduling

- Status: verified on Linux (C++17, Release). Windows menu wiring inspected only.
- Last verified revision: 427a4be190ec08304a01a017688fd1d1fdd67fd8
- Evidence: `src/npr/motion.hpp` · Animator::dispatch, acknowledge, tick, advance, active
- Callers: `src/windows.cpp` · menu, run and `tools/turntable.cpp` · main

## Contract

The menu check mark follows `target()`. Only `dispatch()` changes `playing()`. The latest manual choice disables automatic cues. A demo restart requests Sit and starts its clock after the return to Hold. Breath, blink and tail accents retain their mode until the boundary.

Transition ends after the weight shift and destination contacts. Crawl entry is distinct from a stride. A running stride exits through Brake with all four paws supporting the body. Keep the final swing short enough to land before phase wrap. The host must continue ticking while a request is pending or a segment is still running.

`completed()` is a one-physics-tick flag. A render frame may span several ticks, so use a 240 Hz replay to inspect completion order. At exact tick boundaries the interpolated pose trails the physics state by one tick. The 2D workbench has a separate controller in `src/motion.hpp`.

## Skinning and feedback

`src/npr/motion.hpp` · `select` and `cycle` can start a cue before dispatch. The independent springs affect only ear geometry and the eye material. Keep ticking until they settle even on a seated hold. Compare the body separately from these channels during an interruption.

`src/npr/skeleton.hpp` · `bones::weights` uses the same chains as `Skeleton::skin`, `Ears::point` and `TailBend` in `src/npr/rig.hpp`. The spine blends offsets from the folded neutral profile. A seated-only reference flattens the low waist and fails `posture` silhouette checks.

## Limb targets and skin

`src/npr/motion.hpp` · `Animator::articulate` samples swing and clearance after all four feet move. `advance` interpolates the channels at render time. To author a separate reach, edit the returned Posture before deformation. Feet 0–3 are fore left, fore right, hind left, hind right. The requested sole is 12 units below the forepaw target or 11 below the hind target. `PawControl` uses radians. Each paw has four toe channels in increasing local X order, including the right paw.

`src/npr/ik.hpp` · `LegIK` solves in model space. The hind chain combines the femur and metatarsus into a virtual link at a controlled angle, solves the triangle against the tibia and separates the two vectors again. The hock bias is bounded to keep the hock behind the target axis even at full extension. `limited` reports a positional correction. Use the resolved `sole` for compression and shadow falloff. `src/npr/contact.hpp` projects it onto Y=0 even during swing.

`src/npr/rig.hpp` · `PosedLimb` records anatomical joints, then blends their transverse displacements into the muscle profile. The row centers can differ from the joint positions. In `src/npr/skeleton.hpp`, `leg(i)+6` is the sole and `toe(i,j)` branches from the pad at `leg(i)+5`. Toe weights depend on ring and angular position. Keep the bottom four rings independent of shoulder reach or the planted tips slide as the torso passes them.

## Verification

Run `ctest --test-dir build -R "posture|skinning|ik" --output-on-failure` after building. In `tests/posture.cpp`, scheduling and interrupt passed for all 12 directions, first and steady strides, braking, and multi-rate replay. In `tests/skinning.cpp`, binding, contacts and response passed, including a stationary wakeup and return to sleep. In `tests/ik.cpp`, fixed lengths and bend directions passed at 240 Hz, along with 320 limit cases and isolated mesh responses for all 16 toes. See [the interruption reel](../../NPR.md#interrupts) to reproduce the manual input trace.
