# 3D motion scheduling

- Status: verified on Linux (C++17, Release). Windows menu wiring inspected only.
- Last verified revision: 67bcba05bef378d158660b571d691415058d0838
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

`src/npr/ik.hpp` · `LegIK` solves in model space. The hind chain combines the femur and metatarsus into a virtual link at a controlled angle, solves the triangle against the tibia and separates the two vectors again. Both hip sockets share the correction from `pelvisCap`. `hockAngle` combines the authored bias with reach-dependent folding. The length ratios 65/70 and 61/65 are checked against the [segment measurements](https://pmc.ncbi.nlm.nih.gov/articles/PMC4137248/) documented in NPR.md. `limited` reports a positional correction. Use the resolved `sole` for compression and shadow falloff. `src/npr/contact.hpp` projects it onto Y=0 even during swing.

`src/npr/rig.hpp` · `PosedLimb` records anatomical joints, then `shapeLeg` places the rings in all three coordinates with spacing for deep folds. Keep the rotational blend below legRows[3] so the rotating paw cannot pull the surface off the hock or forearm. In `src/npr/skeleton.hpp`, `leg(i)+6` is the sole and `toe(i,j)` branches from the pad at `leg(i)+5`. Toe weights depend on ring and angular position. Keep the bottom four rings independent of shoulder reach or the planted tips slide as the torso passes them.

## Verification

Run `ctest --test-dir build -R "posture|skinning|ik" --output-on-failure` after building. In `tests/posture.cpp`, scheduling and interrupt passed for all 12 directions, first and steady strides, braking, and multi-rate replay. In `tests/skinning.cpp`, binding, contacts and response passed, including a stationary wakeup and return to sleep. In `tests/ik.cpp`, fixed lengths and bend directions passed at 240 Hz, along with 320 limit cases and isolated mesh responses for all 16 toes. `LimbVolumes::verify` also checks 16 internal points in 3,200 deformed samples (demo, transitions at 60 Hz and extreme poses). Ray-cast against each leg separately. A whole-body test misses joints hidden in the torso, and fixed lengths alone do not constrain the skin. See [the interruption reel](../../NPR.md#interrupts) to reproduce the manual input trace.

## Workbench contacts

- Status: outbound and return strides, turns and silhouette verified locally on Linux GCC 14.2, working tree based on `3bde3d5` (uncommitted at verification). Windows WARP and desktop presentation need separate checks.
- Earlier Windows verification: [9f4f11f15808aa5eedde330272ed89c8b1bb62e8](https://github.com/Terryxtl/PawCloser/actions/runs/50234371852)
- Evidence: `src/npr/workbench.hpp` · Bench, Route::sample, Route::pivot, Workbench::travel, `src/npr/stage.hpp` · Stage::compose, `tests/workbench.cpp` · path, cadence, finishStride, redirects, replay, interrupts

The desktop workbench has its own 240 Hz controller. The turntable's Animator still owns the four posture modes. The workbench takes head and eye cues from Motion, starts strikes from Phrase and finishes active keys before leaving. Walk requests change direction at full-stride boundaries. Sample the exact boundary when testing completion, as a screen frame can span it.

On approach, Route::track interpolates 15 path segments across seven 160-tick strides. The fourth and seventh strides take up extra path length in slow sections. Keep the first three aligned to the keyboard bends. Route::stance widths index landings, not path knots. Recheck both when changing a bend. For interior landings, sample the track at the midpoint of the upcoming stance. Convert the shared `src/motion.hpp` half-cycle intervals to full strides before computing both the swing and the anchor. The forepaw lifts before the same-side hind paw lands. All four paws settle before each half-cycle ends. Check IK limits through the whole turn, as a valid landing alone does not guarantee a reachable stance. Workbench uses its own heading, gaze spring and tail delay because the portrait pivots on a different clock. Its eight-second call includes outbound travel. Workbench::beckon adds the remaining step and necessary turn time for calls made on the way back.

Workbench::travel stores node as the number of completed outbound strides. On the home track the matching index is count minus node. The last tick still samples the old move. Advance node only when dispatching its successor. A turn is atomic even when it spans multiple small steps. At the desk, unwrap both the heading and pad angles by the same revolution to avoid spinning a paw. The desk turn is also required after the last home stride before sitting.

Route::footprint and Step::support set the world position and yaw of each landing. Route::pivot uses the exact prints from both tracks at its endpoints. Preserve the depth stagger during the pivot so the inside pad clears its partner. The 116-tick return stride and 72-tick turn cycle share the outbound four-beat fractions. Check both directions at every node with path, then exercise actual requests with redirects. Use `turntable --return 140 0 90` for the complete nine-second profile study. The shared 25-second replay changes its mind mid-return.

`PawControl::tuck` blends each limb into its narrow stance during the first swing. A shared body clock would resize one pad while it still bears weight. `tests/workbench.cpp` · path checks all 16 toe anchors, left/right clearance, mean track width and elbow/stifle spread. Width is measured across a paw pair in the current body frame throughout travel. The first three landings have separate depth offsets for the turns near the keyboard.

`src/npr/rig.hpp` · Trunk takes the mean of the four tuck weights for the workbench and the drive weight for crawling. It narrows the X radius of each section from 10% at the pelvis to 14% at the shoulders at full weight. The spine centers, vertical radii and foot targets stay independent. `tests/workbench.cpp` · replay measures the lateral span of the deformed chest in body space before camera rotation. `tests/posture.cpp` · silhouette checks the crawl separately from prone and standing poses.

The turntable crawl uses Animator::landing and drive instead. Keep the low pelvis clear of the lifted hock with the shared lift in LegIK::pelvisCap. Run posture for the lateral swing envelope, skinning for toe slip and ik for folded joint containment, including extreme inputs.

Bench uses world coordinates. For stepping, interpolate the old and new **world** anchors before Placement::local, and compensate for root yaw with PawControl::anchorYaw. Keep support height separate from ground clearance. The pad compresses against the raised contact and its rim clears the surrounding keys. Stage::compose applies camera framing only after deform. Use stage.cat for skinning and stage.batch for drawing the assembled scene. The extra vertices are rigid props without bone weights.

Run the workbench test and export `turntable --bench 140 0 90` as described in [NPR.md](../../NPR.md#workbench). The Linux test verifies all eight contacts, mouse and edge anchors, stride drift and six replay rates. `cadence` measures lift and landing independently at 240 Hz and compares successive world prints of the same paw. See [walk timing](../../NPR.md#走近时的四拍慢步). Both controllers consume tools/reel.hpp · Performance. The same input timestamps do not imply simultaneous arrival.
