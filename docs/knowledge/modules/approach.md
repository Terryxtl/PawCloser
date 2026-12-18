# 2D approach

Verified locally on the working tree based on `4be2cd5` with the 2D approach changes (uncommitted at verification). GCC 14.2, C++17, Linux. Native Windows compositing requires separate verification.

- `src/motion.hpp` · `Motion::tick` uses travel progress for shoulder swing and staggers the two reaches. The landing targets follow `ledgeY` in `src/drawing.hpp`, shared with `src/desk.hpp` · `scene`. Keep them independent of the moving chest. `Pose::contact` is keyboard pressure. The separate palm load in `src/portrait.hpp` · `hands` controls toe spread and roll at the ledge.
- `Pose::near` moves the desk and ledge. `Pose::probe` drives the short sniff and subsequent vertical tracking while the palms stay planted. It is interpolated by `interpolate`. Use `headScale` for both the skull in `src/face.hpp` and the chin shadow in `src/portrait.hpp`.
- Run `g++ -std=c++17 -O3 -DNDEBUG tests/replay.cpp -o /tmp/paw-replay && /tmp/paw-replay`. `approachPosture` checks the rise, alternating reaches, first landing, head clearance, sniff and stationary palms. `interruptions` checks reversals and `replay` compares fixed-step samples across refresh rates. For visual review, `tools/review.cpp --motion` (compiled executable) emits NUL-separated SVGs using the same scene.
