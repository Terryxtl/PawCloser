# Face shape and pupils

- Status: verified on Windows x64 LLVM-MinGW Release, `0d3174a` plus uncommitted changes, 61/61 CTest. Art review pending.
- Evidence: `src/npr/model.hpp` · SkullSection, relief, face, `src/npr/pupil.hpp` · Pupil, `src/npr/workbench.hpp` · pupilGoal, `src/npr/coat.hlsl` · Eye, `tests/pupil.cpp`, `tests/model.cpp` · checkFace

## Shape

The skull is widest below the eyes. Eyes sit at y=190, under the middle of the head (201), and stay clear of the muzzle. Their centre appears twice: in `face()` and as the sockets in `relief()`. Markings around them in `coat.hlsl` (`browMarks`, the Points mask) and the ear height of 89 follow by hand.

Do not enlarge the head through `HeadFrame`. Scaling it from .93 to .97 with fuller cheeks broke 13 tests: paws in the head, overlapping cats at the forehead touch, chin through the keyboard case. The cheek term of 6 is close to the limit; 8 already puts the forearm in the face while grooming and the hock in the chin while curled. Widening the `Skull` or `Muzzle` proxy instead makes `separation` fail with "the solver jumped". `Groom` and `Curl` raise the neck slightly for the rounder jaw.

## Expressions

Verified on Windows x64 LLVM-MinGW Release, `b5dc347` plus uncommitted changes, 59/59 CTest including WARP. Evidence: `src/npr/eyes.hpp` · express, `src/npr/motion.hpp` · EyeShape, `src/npr/idle.hpp` · feel, `src/npr/workbench.hpp` · expression, `src/npr/gesture_reply.hpp` · Reply::pose, `tests/behavior_pose.cpp` · expressions, `tests/idle.cpp` · still.

`Posture::blink` only closes both eyes. `Posture::eyes` shapes them: `wide`, `smile`, `wink`, `cross`, `spark`. `express` sets them per behaviour, `Reply::pose` per gesture, `Idle::feel` between actions. They must be flat where a leaf dwells, like every other envelope.

- A half `blink` cuts the eye flat and reads as a glare, above all with the head down. For a soft mood use `smile` with little `blink`, and add `wide` when the head nods. Keep the flat lid (`wide` below -0.3) for annoyed, tired or hunting cats.
- Shut eyes arch down (asleep) at `smile` 0 and up (joy) at 1. In between the line is straight.
- In the mesh, `u` runs outward in both eyes, so `wink` needs the sign of `p.x` and `cross` does not.
- The lids travel in `lids` and `mouth.w` of the constant buffer. Update `Uniforms`, its size assertion, `turntable.hlsl` and `tools/frame.hpp` together. Review with `turntable --eyes <width> <cat>`.

## Pupils

`Posture::pupil` is the only size the shader reads: 0 slit, .70 rest, 1 wide. `Pupil::aim` gives the goal of each behaviour and must start and end at rest. `Workbench::pupilGoal` adds calls, gestures, typing and the taskbar. `Pupil::tick` runs at 240 Hz and closes faster than it opens. Eyes shut for long adapt to the dark, blinks do not. `Handoff` passes the size to the newcomer. The archived turntable derives it from `attention`.

The uniform is `mouth.z`, in former padding. Review with `turntable --pupils <width> <cat>` and `turntable --play 100 0 0 <behavior>`.
