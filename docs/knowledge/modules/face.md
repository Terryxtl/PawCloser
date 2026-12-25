# Face shape and pupils

- Status: verified on Windows x64 LLVM-MinGW Release, `0d3174a` plus uncommitted changes, 61/61 CTest. Art review pending.
- Evidence: `src/npr/model.hpp` · SkullSection, relief, face, `src/npr/pupil.hpp` · Pupil, `src/npr/workbench.hpp` · pupilGoal, `src/npr/coat.hlsl` · Eye, `tests/pupil.cpp`, `tests/model.cpp` · checkFace

## Shape

The skull is widest below the eyes. Eyes sit at y=190, under the middle of the head (201), and stay clear of the muzzle. Their centre appears twice: in `face()` and as the sockets in `relief()`. Markings around them in `coat.hlsl` (`browMarks`, the Points mask) and the ear height of 89 follow by hand.

Do not enlarge the head through `HeadFrame`. Scaling it from .93 to .97 with fuller cheeks broke 13 tests: paws in the head, overlapping cats at the forehead touch, chin through the keyboard case. The cheek term of 6 is close to the limit; 8 already puts the forearm in the face while grooming and the hock in the chin while curled. Widening the `Skull` or `Muzzle` proxy instead makes `separation` fail with "the solver jumped". `Groom` and `Curl` raise the neck slightly for the rounder jaw.

## Pupils

`Posture::pupil` is the only size the shader reads: 0 slit, .70 rest, 1 wide. `Pupil::aim` gives the goal of each behaviour and must start and end at rest. `Workbench::pupilGoal` adds calls, gestures, typing and the taskbar. `Pupil::tick` runs at 240 Hz and closes faster than it opens. Eyes shut for long adapt to the dark, blinks do not. `Handoff` passes the size to the newcomer. The archived turntable derives it from `attention`.

The uniform is `mouth.z`, in former padding. Review with `turntable --pupils <width> <cat>` and `turntable --play 100 0 0 <behavior>`.
