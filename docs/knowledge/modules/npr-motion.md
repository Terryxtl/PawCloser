# 3D motion scheduling

- Status: verified on Linux (C++17, Release). Windows menu wiring inspected only.
- Last verified revision: 67bcba05bef378d158660b571d691415058d0838
- Evidence: `src/npr/motion.hpp` · Animator::dispatch, acknowledge, tick, advance, active
- Callers: `src/windows.cpp` · menu, run and `tools/turntable.cpp` · main

## Contract

The menu check mark follows `target()`. Only `dispatch()` changes `playing()`. The latest manual choice disables automatic cues. A demo restart requests Sit and starts its clock after the return to Hold. Breath, blink and tail accents retain their mode until the boundary.

Transition ends after the weight shift and destination contacts. Crawl entry is distinct from a stride. A running stride exits through Brake with all four paws supporting the body. Keep the final swing short enough to land before phase wrap. The host must continue ticking while a request is pending or a segment is still running.

`completed()` is a one-physics-tick flag. A render frame may span several ticks, so use a 240 Hz replay to inspect completion order. At exact tick boundaries the interpolated pose trails the physics state by one tick.

## Skinning and feedback

`src/npr/motion.hpp` · `select` and `cycle` can start a cue before dispatch. The independent springs affect only ear geometry and the eye material. Keep ticking until they settle even on a seated hold. Compare the body separately from these channels during an interruption.

`src/npr/skeleton.hpp` · `bones::weights` uses the same chains as `Skeleton::skin`, `Ears::point` (`src/npr/head_frame.hpp`) and `TailBend` (`src/npr/tail_bend.hpp`). The spine blends offsets from the folded neutral profile. A seated-only reference flattens the low waist and fails `posture` silhouette checks.

## Limb targets and skin

`src/npr/motion.hpp` · `Animator::articulate` samples swing and clearance after all four feet move. `advance` interpolates the channels at render time. To author a separate reach, edit the returned Posture before deformation. Feet 0–3 are fore left, fore right, hind left, hind right. The requested sole is 12 units below the forepaw target or 11 below the hind target. `PawControl` uses radians. Each paw has four toe channels in increasing local X order, including the right paw.

`src/npr/ik.hpp` · `LegIK` solves in model space. The hind chain combines the femur and metatarsus into a virtual link at a controlled angle, solves the triangle against the tibia and separates the two vectors again. Both hip sockets share the correction from `pelvisCap`. `hockAngle` combines the authored bias with reach-dependent folding. The length ratios 65/70 and 61/65 are checked against the [segment measurements](https://pmc.ncbi.nlm.nih.gov/articles/PMC4137248/) documented in NPR.md. `limited` reports a positional correction. Use the resolved `sole` for compression and shadow falloff. `src/npr/contact.hpp` projects it onto Y=0 even during swing.

`src/npr/posed_limb.hpp` · `PosedLimb` records anatomical joints, then `shapeLeg` places the rings in all three coordinates with spacing for deep folds. Keep the rotational blend below legRows[3] so the rotating paw cannot pull the surface off the hock or forearm. In `src/npr/skeleton.hpp`, `leg(i)+6` is the sole and `toe(i,j)` branches from the pad at `leg(i)+5`. Toe weights depend on ring and angular position. Keep the bottom four rings independent of shoulder reach or the planted tips slide as the torso passes them.

**High five** (Windows x64 Release, `0d3174a` plus uncommitted high-five changes). The floor limb in `src/npr/posed_limb.hpp` · PosedLimb::shapeLeg orders its rows by height. A wrist above the elbow violates that constraint. For a presented paw, LegIK changes the elbow pole and accounts for the seated socket, then PosedLimb::raisedArm orients the sections along the solved arm. Blend before the wrist passes shoulder height. `tests/ik.cpp` · highFive checks fixed lengths at 240 Hz and joint containment at 60 Hz for both sides, two targets and both locations.

## Soft trunk and resting poses

- Status: verified on Windows x64 LLVM-MinGW Release, `0d3174a` plus uncommitted posture changes, 29/29 CTest and offline renders. Art review pending.
- Evidence: `src/npr/spine.hpp` · Spine, `src/npr/rig.hpp` · deform, settleOnFloor, `src/npr/settle.hpp` · Settle, `src/npr/tail_bend.hpp` · TailBend, `src/npr/leaf.hpp` · Den, `src/npr/behavior_pose.hpp` · behaviorPose, `src/npr/route.hpp` · Route::carryWeight, `tests/behavior_pose.cpp`, `tests/idle.cpp`

`Spine` maps a point by its station (0 pelvis, 20 neck). Ribs, shoulder blades, hips and neck share the map, so twist, bend, squash and slouch reach the joints while planted paws stay fixed. `squash` lowers the shoulders and leaves little room for a paw lift. Check `LegIK::limited` when combining them.

**Seated height is settled.** A seated trunk and forelegs shortened by 15% (two heads tall) were built, passed 61/61 and were withdrawn on 2026-12-25: the owner disliked the look. Do not shorten the body again to make the cat cuter. If proportions are ever revisited, `squash` alone fails, because full-length forelegs then fold into the chest and face. The bones, the seated thresholds in LegIK, grooming, crouches and the high five all have to change with the trunk.

`Settle` handles `coil` and `bodyRoll` after the limbs are solved. It carries the paws with the trunk, so the planted-contact test does not apply. `tests/behavior_pose.cpp` checks the lowest mesh point against the floor instead. The floor offset comes from the torso only. The tail is built after grounding because its links lie on the floor.

`Den` turns the lying cat aside so its body is visible from the front. Each paw takes two steps with at least two paws down. `Stage::compose` recentres on the settled body, so check all five camera angles after changing its origin.

`Route::carryWeight` is a set of cosines over the stride phase, so it does not vanish at whole strides. Forcing it to zero there stops the body once per stride and reads as mechanical. Pass a strength that is continuous across the join: `Route::gait` fades it at a stop, and `Route::pivot` blends from the walking value to its own. A step in the strength fails `workbench` with "head lead jump".

`coat.hlsl` compiles as HLSL and as C++. Avoid `saturate` and scalar `lerp`. A new uniform needs `Uniforms`, its size assertion, `turntable.hlsl` and the `tools/turntable.cpp` call.

## Rising and sitting

Verified on Windows x64 LLVM-MinGW Release, `b5dc347` plus uncommitted changes, 59/59 CTest. In `src/npr/route.hpp` · Route::sample the hips lead the shoulders both when the cat rises and when it sits (`sitting`). Moving both together looks like a lift.

## Dynamics layer

- Status: verified on Windows x64 LLVM-MinGW Release, `c411164` plus uncommitted changes, 66/66 CTest. MSVC 19.44 `/W4` compiled `dynamics.cpp`, `motion_metrics.cpp`, `gait.cpp` and `inspect.cpp` without warnings from these headers; not linked.
- Evidence: `src/npr/dynamics.hpp` · Dynamics, `src/npr/reach_guard.hpp` · ReachGuard, `src/npr/workbench.hpp` · tick, authored, advance, `tests/dynamics.cpp`, `tests/motion_metrics.cpp`. Modules and parameters are listed in [ANIMATION.md](../../ANIMATION.md#动力学层).

**Contract.** `authored` has no memory. `Dynamics` ticks at 240 Hz and `apply` must not change state, so all frame rates agree. It moves trunk and neck channels only, never paws, root or contacts. The floor limit on `hip` and `shoulder` offsets in `Inertialization::apply` is weighted by `ease(chest)`: a seated crouch is negative, and a hard limit stopped the trunk within a tick as the cat got up. During a shift change the state is held and faded out in 120 ticks, and `seat` clears it. `GaitAdaptation` at speed 1 is the drawn walk.

**The drawn forelegs are nearly at their reach limit.** A forepaw lifted 14% higher, or a trunk offset under one unit, puts a paw out of reach (`LegIK::limited`). The rise of the shoulders, the lean and the twist in `Route::carryWeight` serve that reach: do not scale them with speed or variation. `LegIK` reads nod (seated) but not the neck, yaw, tilt or ears.

**Guard corrections must be continuous.** A per-frame bisection of one strength over all offsets flipped between 1 and 0.81 on single ticks and threw the head at 140000 units/s². A limit can close in by 0.64 units in one tick, so even a minimal per-frame correction kinks. `ReachGuard` therefore looks `lead` ticks ahead (a walked copy of `Trip`, which crosses move boundaries where `Trip::later` clamps), averages a sliding maximum, and blends all sufficient channels by inverse movement: picking the cheapest flickered between two near-equal channels at the desk. Predicting with offsets 34 ticks old missed limits. Watch `dynamics_workbench` · "jolted on the walk" (limit 6000 units/s² above the drawn motion within ±0.1 s) and do not raise it to pass.

**Springs must come to rest.** A decaying spring reaches subnormal numbers and doubled the desk tick after one walk. Use `quiet` (`src/npr/quiet.hpp`) on any new one.

**Known in the drawn motion, unchanged by the layer.** `Den` starts each swing 0.105 after the last while a swing takes 0.205, so two paws are often in the air. The rise from the seat (clip `call`, frames 13–17 at 60 Hz) has all four paws 2–16 units up. `MotionMetrics` reports these as unsupported in `lie`, `wake`, `stretch`, `crawl`, `call` and `visit`, and `inspect metrics all` exits 1.

**Tests.** `ctest --test-dir build -R "dynamics|motion_metrics|handoff" --output-on-failure`; `inspect metrics <clip,...|all>` for faults and smoothness.

## Tail life

- Status: verified on Windows x64 LLVM-MinGW Release, `b5dc347` plus uncommitted changes, 58/58 CTest and offline renders. Art review pending.
- Evidence: `src/npr/tail.hpp` · TailLife, `src/npr/idle.hpp` · swing, flick, `src/npr/leaf.hpp` · tail, `tests/idle.cpp` · tail, carriages

The seated tail stands on its end, so `TailJoint::sweep` (a turn about the vertical) is mostly depth and barely shows from the front. Swing it with `curl` when seated and with `sweep` when unfolded. `TailLife::joint` blends the two by `unfold`.

`Idle` keeps the clocks of the swish and the twitch. Removing their draws shifts its random stream and with it the weight and gaze. That alone pushed `chaos:3` over a limit in `clearance` (hind leg in head while curled, 10.1 deep before the tail work, limit 10 over a second). `TailLife` has its own `Chance` for the moods.

**Carriages.** `TailJoint::down`, `up` and `wrap` blend link directions in `TailBend` (`laid`, `raised`, `around`, and `hung` for a standing cat). A tail on the floor swings by `sweep`, and `curl` only lifts its tip. Leaves that move the tail themselves were authored for the loose one, so `Workbench::keepsTail` lists the leaves that may keep a carriage. Leaving `wrap` goes through `down` first: straight up, the tip flips around the haunch (24 units in one frame). A standing cat lowers the tail by 65% only. More leaves the picture in the turn home (`visit`, `baseline`) and pushes the ragdoll's thick tail through the floor (`handoff` journeys).

`inspect sheet tail:<0-3> 8 0,45,top 200` shows one carriage. `inspect video idle 0 400` renders 40 seconds of an undisturbed seat.

## Verification

Run `ctest --test-dir build -R "posture|skinning|ik" --output-on-failure` after building. In `tests/posture.cpp`, scheduling and interrupt passed for all 12 directions, first and steady strides, braking, and multi-rate replay. In `tests/skinning.cpp`, binding, contacts and response passed, including a stationary wakeup and return to sleep. In `tests/ik.cpp`, fixed lengths and bend directions passed at 240 Hz, along with 320 limit cases and isolated mesh responses for all 16 toes. `LimbVolumes::verify` also checks 16 internal points in 3,200 deformed samples (demo, transitions at 60 Hz and extreme poses). Ray-cast against each leg separately. A whole-body test misses joints hidden in the torso, and fixed lengths alone do not constrain the skin. See [the interruption reel](../../NPR.md#interrupts) to reproduce the manual input trace.

## Limb clearance and grooming

- Status: verified on Windows x64 LLVM-MinGW Release, `0d3174a` plus uncommitted motion changes, 39/39 CTest and offline renders. Art review pending.
- Evidence: `src/npr/ik.hpp` · PawFrame, LegIK, `src/npr/head_frame.hpp` · HeadFrame, `src/npr/posed_limb.hpp` · PosedLimb::raisedArm, `src/npr/rig.hpp` · deform, `src/npr/model.hpp` · TongueShape, `src/npr/leaf.hpp` · lick, carry, `src/npr/gesture_reply.hpp` · Reply::raisePaw, `tests/behavior_pose.cpp` · grooming, `tests/workbench.cpp` · follow

**Foreleg frame.** With `tuck`, LegIK solves the foreleg in the yaw of the chest. Solving it in the hip frame makes the inside leg cross the midline as soon as the chest leads a turn. Measure fore widths in that frame too, or correct poses fail as crossed paws.

**Passing legs.** Thighs and elbows clear each other through the pole opening in LegIK and the outward swing in `Route::place`. Slimming the thigh skin helps less. Its envelope can only move about 20 units before `ik` reports a joint outside its limb.

**Raised paws.** The path matters more than the target. A paw lifted at full speed from the seated rest drags the forearm through the folded thigh. `Reply::raisePaw` starts and ends the lift slowly, which also keeps `gestures` · "reach before bracing" satisfied. An extra forward offset failed that check. The pad may only turn over once the wrist clears the belly.

**Grooming.** `carry` holds the paw in head space through `HeadFrame`, so it follows the nod of each lick. `HeadFrame` is shared with `deform`; do not repeat the head transform. `PawControl::groom` lowers the elbow pole and limits the wrist fold. The tongue rests inside the skull and is driven by `Posture::tongue` and `lick`. It needs an open `jaw`. A new `lick` curve must be periodic, or the head jumps between laps.

**Paws off the floor.** Even when the trunk is rolled, a paw target below 12 (fore) or 11 (hind) counts as `limited`, because LegIK clamps the sole to the floor before `Settle` carries it.

**Turns.** `Route::turned` eases the hips while the chest and head sample it ahead of time. Right turns wait longer because the inside forepaw lifts last. After changing `pivotTicks` or `turnSteps`, resample the named frames in `tools/bench_views.hpp`; the `npr` pixel checks assume a specific pose there. `Handoff::quarter` must equal `turnSteps(0)`.

To look for clipping, use `inspect clear` and the clearance test described in [limb contact](limb-contact.md#judging-a-change). They judge the drawn skin, after the solver and the soft tissue.

## Mouse

- Status: verified on Windows x64 LLVM-MinGW Release, `b5dc347` plus uncommitted changes, 58/58 CTest and offline renders. Art review pending.
- Evidence: `src/npr/mouse.hpp` · MouseShape, `src/npr/stage.hpp` · Stage::pointer, `src/npr/route.hpp` · Bench::mouseRest, mouseHand, `src/board.hpp` · Board::centerX, `src/npr/visit.hpp` · slant, `tests/workbench.cpp` · replay

The mouse is on the right of the cat, which is the left of the picture (negative X). Paw 0 is therefore the cat's right forepaw and holds it. The keyboard sits 5 units the other way: moving the mouse to the other side means mirroring `Board::centerX` as well, or the mouse ends up between the outer key and the walk. Anonymous strikes (`Phrase::keys`, `DeskInput::pads`, KeyPlay) name keys by column, so a shift of the keyboard by one pitch needs their columns shifted too, or paws hit an IK limit.

The paw meets the shell at `MouseShape::contact`, 5 units ahead of the crown, pitched down over the buttons by `MouseShape::hold`. The sole anchor is therefore not `Bench::mouse`. Judge penetration with `MouseShape::over`, which follows the curved shell and `Bench::mouseYaw`; a flat box at height 19 rejects the lowered toes. Seams and the wheel slot are strips laid over `MouseShape::on`.

While held, the mouse slides 9 units away from the keyboard but only 5 towards it (`DeskInput::slideOut`, `slideIn`), since the case starts 82 units from `Board::centerX`. `MouseShape::swing` turns it about the wrist to make sideways motion readable.

**Reaching** (verified on Windows x64 LLVM-MinGW Release, `c411164` plus uncommitted changes, 75/75 CTest). Past its length `LegIK::fore` drags the socket after the paw without bound (`LegIK::slid` records how far), which reads as a stretched arm: up to 17 units for far keys. The body now takes the reach: `DeskPaws::shortfall` measures shoulder to wrist from the seat, `trail` follows it with a spring and `carry` lowers `shoulder`, leans and shifts. The mouse arm lowers the chest the same way. Keep these when changing it:

- `keyboardLift` turns round in the gaps between keys and `mousePhase` when the mouse is dropped or taken up. They may drive the paws, never the body directly: at three keys a second a trunk scaled by the lift threw the chest at 125000 units/s².
- `carry` runs after every other action, whether or not `work` runs, and fades with `depart`, `chest` and the shift change. A gate on it drops the pose in one tick.
- The head goes forward with the chest (`lower` counters only its travel up and aside). Countering it in depth too left the lowered shoulders in front of the eyes: 4% of the eyes hidden on average against 1% before. `inspect clear` does not see this, because it is a matter of view and the shoulder rows of an arm do not count against the head. `tests/workbench.cpp` · face measures it (CTest `reach_face_*`); look at pictures at 520 px or more per cat.
- `Handoff::sample` carries `shoulder` with the other sways. Without it the working shoulders (`busy`) dropped on the first tick of a shift change.
- One spring for both paws' forward need. A maximum of two springs jumped the chest where one overtook the other, and a fast sideways spring swung the weight between the paws.
- Do not use `slouch` for reach: it draws the hips back and put the tail into the hind leg (`inspect clear livekeys`, 30 to 106 frames).
- A free paw in the air must drop with the shoulder, or `LegIK` reports it limited.
- Paw anchors and timing do not depend on the reach.
- `props()` in `tests/workbench.cpp` finds the pressed cap on the compact board only. On a full board it reports false key penetration.

`tests/workbench.cpp` · armLength, rhythm, exits, face and drags cover it (CTest `reach_arms`, `reach_typing`, `reach_exits`, `reach_face_0`–`5`); `inspect sheet livekeys|livemouse` shows it. Test more rhythms than the fastest: the jolt showed between 2.4 and 3.1 keys a second and not at 8. Behaviour leaves that play with the keys (`KeyPlay`, `MousePlay`) pose the paws themselves and were not measured.

`PawControl::tucked` points the elbow of the mouse arm back, and of the key arm while both work. The seated pole points it sideways, which bows a wide reach like a hoop; the owner rejected that look. `armLength` limits the bow seen from the front. `PawControl::slack` still lowers that shoulder by 17: without it the shoulder covers an eye from the side (`reach_face_*`). The keys and the console (.35) and the arcade sticks (.5) use only part of it: their arms are folded, and at 1 the elbows sink 30–37 units into the trunk (`inspect clear livepad,livemusic`). `tests/deck.cpp` and `tests/gamepad.cpp` limit the bow. A large `balance` pushes the hips the other way and takes the far hind leg to its limit, so `hipShift` compensates.

The default jump back up lands on the side of the mouse. `Visit::slant` brings the cat in from further out, or its head rises through the mouse (`workbench` · "mouse penetration"). Below 0.3 it touches.

### Both hands

- Status: verified on Windows x64 LLVM-MinGW Release, uncommitted changes over `f81085b`, 74/75 CTest. `cats_win` · "lit cap" also fails on plain `f81085b`: caps no longer light up, but the test still expects it.
- Evidence: `src/desk_input.hpp` · DeskInput::tick, recalled, crossing, `src/npr/workbench.hpp` · operate, `src/npr/desk_paws.hpp` · trail, carry, `tests/desk_input.cpp` · together, `tests/workbench.cpp` · armLength, exits; `inspect sheet liveboth`

While the mouse is in use, paw 0 keeps it and paw 1 strikes anonymous taps and every named key with x > `crossing` (the user's left half, WASD and Space). A named key on the other half recalls paw 0: it finishes its clicks, lets go, strikes, and returns if a button is held or the mouse moves again. Paw 1 cannot cross there, because `LegIK::fore` stops it near the midline.

- Input of one device never clears the other. While typing, small movement counts only past `deliberate`, so a shaken desk does not call the paw. A click still cancels an unfinished password check, since it may move the focus. The wheel does not.
- With both paws apart, `both` takes half of the mouse lean and its sway back, `outward` widens the forelegs, and `trail` adds reach for the lean. The attack of `over` must slow down from 60 to 35 with the mouse, or the chest jolts at 13000–15000 units/s².
- Every paw in the air drops with the chest, paw 0 on its way to the mouse too, or `LegIK` limits it.

## Workbench contacts

- Status: outbound and return strides, turns and silhouette verified locally on Linux GCC 14.2, working tree based on `3bde3d5` (uncommitted at verification). Windows WARP and desktop presentation need separate checks.
- Earlier Windows verification: [9f4f11f15808aa5eedde330272ed89c8b1bb62e8](https://github.com/Terryxtl/PawCloser/actions/runs/50234371852)
- Evidence: `src/npr/route.hpp` · Bench, Route::sample, Route::pivot, `src/npr/trip.hpp` · Trip::travel, `src/npr/stage.hpp` · Stage::compose, `tests/workbench.cpp` · path, cadence, finishStride, redirects, replay, interrupts

**Seated arm clearance** (Windows x64 Release, `0d3174a` plus uncommitted P2 and IK changes, CTest 17/17). `src/npr/ik.hpp` · LegIK raises and advances the seated shoulder socket after resolving the sole and before solving the two links. Fade with chest extension so the quadruped gait is unchanged. `tests/workbench.cpp` · armClearance checks the front arc of both arms from wrist through socket against the maximum Z of the torso and folded thighs during seated replay. The original hovering pose had a −11.00 unit gap before the shoulder correction. This is a front-surface visibility check, not a requirement for the shoulder and torso volumes to be disjoint. Joint containment alone missed the occlusion.

**Idle support** (Windows x64 Release, `0d3174a` plus uncommitted P2 and floor-rest changes). In `src/npr/route.hpp`, Route::sample shares the seated anchors (±26, 12, 56) with the start of a rise. Forepaw targets sit 12 units above the sole; keep the full toe envelope behind the near case edge at Z=77. DeskPaws::liftKeyboard and work lift before reaching, bridge short gaps, and finish withdrawal during a beckon without delaying the route. Keep the mouse clear of the wide pad on the outer keys. `tests/workbench.cpp` · restingPaws checks the deformed mesh, floor anchors, key and mouse transitions; `tests/desk_input.cpp` · typing checks both soles after bursts at six rates.

The desktop workbench has its own 240 Hz controller. The turntable's Animator still owns the four posture modes. The workbench takes head and eye cues and the time of a call from `src/motion.hpp` · Attention, starts strikes from Phrase and finishes active keys before leaving. Walk requests change direction at full-stride boundaries. Sample the exact boundary when testing completion, as a screen frame can span it.

On approach, Route::track interpolates the knots of `marks` or `home`, and `Route::pace` names the knot below the hips after each stride. Two strides lead to the side of the desk and two lead back. The jumps and the peek over the taskbar are in [the visit entry](taskbar-visit.md). Route::strideTicks uses the departure node, increasing from 0 outbound and decreasing from Route::count on return. The totals are 448 and 364 ticks. Route::trackWidth and trackDepth index landings, not path knots. Recheck both when changing a bend. For interior landings, sample the track at the midpoint of the upcoming stance. Convert the shared `src/motion.hpp` half-cycle intervals to full strides before computing both the swing and the anchor. The forepaw lifts before the same-side hind paw lands. All four paws settle before each half-cycle ends. Check IK limits through the whole turn, as a valid landing alone does not guarantee a reachable stance. Workbench uses its own heading, gaze spring and tail delay. Its eight-second call includes outbound travel. Workbench::beckon adds the remaining step and necessary turn time for calls made on the way back.

**Gait verification** (Windows x64 Release, `0d3174a` plus uncommitted motion changes, 19/19 CTest). `Route::place` applies `pawLift` to height only. `Route::carryWeight` needs all four clearances and runs only on floor strides and pivots. Apply `Posture::hipShift` to the trunk, hind sockets and tail base together. `tests/workbench.cpp` checks the early apex, every landing, all pivot joins and redirects during turns, jumps and strides. The WARP test checks that one iris remains visible at the pivot sample.

Trip::travel stores node as the number of completed outbound strides. On the home track the matching index is count minus node. The last tick still samples the old move. Advance node only when dispatching its successor. A turn is atomic even when it spans multiple small steps. At the desk, unwrap both the heading and pad angles by the same revolution to avoid spinning a paw. After the last home stride `Move::Settle` turns and sits in one move. `TurnOut` at node 0 only serves a call, and `Sit` only follows an interrupted departure.

Route::footprint and Step::support set the world position and yaw of each landing. Route::pivot uses the exact prints from both tracks at its endpoints. Preserve the depth stagger during the pivot so the inside pad clears its partner. Variable return strides and the `Route::pivotTicks` turn cycle share the outbound four-beat fractions. Check both directions at every node with path, then exercise actual requests with redirects. Use `turntable --return 140 0 90` for the complete return. The shared 25-second replay changes its mind mid-return.

`PawControl::tuck` blends each limb into its narrow stance during the first swing. A shared body clock would resize one pad while it still bears weight. `tests/workbench.cpp` · path checks all 16 toe anchors, left/right clearance, mean track width and elbow/stifle spread. Width is measured across a paw pair in the current body frame throughout travel. Every landing has its own width and depth.

`src/npr/trunk.hpp` · Trunk takes the mean of the four tuck weights for the workbench and the drive weight for crawling. That weight only damps the ribs' breathing. The trunk no longer narrows in a gait: next to the seated pear a slimmer walk read as a smaller cat (55% of the seated trunk volume, then 79%, which the owner still found thin on 2026-12-25, now about the same as seated). `extendedControls` in `src/npr/model.hpp` sets the width of every four-legged and prone pose, and Trunk widens the middle sections by up to 13% and deepens them by 32% with the lift of the hips and shoulders. Contacts (`sparse`) use the firm trunk with 15% depth only: with the full belly `Separation` lifted passing paws late (`workbench` · "paw should fold before mid-swing"). The extra depth hangs below, because the head hides the body from the front and long bare legs make it look thin. `PosedLimb` narrows only the paws in a tuck, by 10%, and leaves the legs at full width. Foot targets stay independent. `tests/posture.cpp` · bulk compares the trunk volumes; keep the waist below 90% of the chest when widening. `tests/workbench.cpp` · replay measures the lateral span of the deformed chest in body space before camera rotation. `tests/posture.cpp` · silhouette checks the crawl separately from prone and standing poses.

**Turning into the seat** (Windows x64, `0d3174a` plus uncommitted changes, `workbench` · seating, `separation`, `transitions`, `clearance`, `handoff`). `Route::settle` moves the rump along the floor and turns the body over it. The forepaws land first, the hind paws step straight to the seated anchors, and the rump sinks while the hips still turn. Public dog motion capture (AI4Animation) shows 7 to 25 degrees left when the rump is halfway down. No measurement of cats was found. The prints, hop times and `Seating` windows depend on one another, so retune them together with a random search against the IK limits. Include the idle weight shifts, which grow with `1 - depart`, and the movement after `Separation::resolve`. Without the first a breed with another pace hit an IK limit, without the second a stifle jumped 7 units in one tick. `Handoff` shares the move.

The last stride home does not come to rest. `Route::carry` is the speed at the join in units per tick, shared by the end of `track`, the start of `settling`, `Handoff::along` and the glide of a called-off turn at node 0. `Route::lead` turns the head and chest during that stride, at a negative time. Changing `carry` or the last knots of `home` moves the body relative to its prints, so recheck the stride, the track width (41) and the turn at node 0 as well as the seat. The body swings up to 20 units past the seat, and `Sill::room` makes way for it.

**Leaving the seat at a shift change** (Windows x64, `0d3174a` plus uncommitted changes, `handoff` · leaving, geometry). `Route::leave` turns the resident while it rises and hands over to `Handoff::walk` half a stride in, at the constant speed `marchStride / marchTicks`. The second prints are the ones `march` gives for that stride, so `leaving.away`, `marchStride` and the prints must change together. The exit has enough strides (`exitSteps`) to last until the change is over. At x 520 a cat that stops is still at the edge of the picture from an oblique view. Tune against `Handoff::sample`, not `leave` alone, because the greeting and the idle weight shifts are still fading out as the first paw lifts. Only the resident uses it: an ordinary departure still stands up with `Route::sample` and starts its walk from rest.

The turntable crawl uses Animator::landing and drive instead. Keep the low pelvis clear of the lifted hock with the shared lift in LegIK::pelvisCap. Run posture for the lateral swing envelope, skinning for toe slip and ik for folded joint containment, including extreme inputs.

Bench uses world coordinates. For stepping, interpolate the old and new **world** anchors before Placement::local, and compensate for root yaw with PawControl::anchorYaw. Keep support height separate from ground clearance. The pad compresses against the raised contact and its rim clears the surrounding keys. Stage::compose applies camera framing only after deform. Use stage.cat for skinning and stage.batch for drawing the assembled scene. The extra vertices are rigid props without bone weights.

Run the workbench test and export `turntable --bench 140 0 90` as described in [NPR.md](../../NPR.md#workbench). The Linux test verifies all eight contacts, mouse and edge anchors, stride drift and six replay rates. `cadence` measures lift and landing independently at 240 Hz and compares successive world prints of the same paw. See [walk timing](../../NPR.md#走近时的四拍慢步). The input is `tools/reel.hpp` · Performance.
