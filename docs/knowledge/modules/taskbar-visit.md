# Visit to the taskbar

- Status: verified on Windows x64 LLVM-MinGW Release: CTest including WARP, offline renders, and one recorded round trip on a single 1080p display at 100%. Several displays, mixed DPI, an automatic hide and a desk high on the screen are covered by tests only.
- Last verified revision: `0d3174a` plus uncommitted changes
- Evidence: `src/npr/visit.hpp` · Visit::leap, climb, drop, bound, unseen, `src/npr/route.hpp` · Bench::rim, Route::marks, pace, trackWidth, `src/npr/workbench.hpp` · Workbench::taskbar, `src/npr/trip.hpp` · Trip::travel, away, aloft, outward, `src/npr/stage.hpp` · Stage::Shot, beyond, compose, `src/npr/sill.hpp` · Sill, `src/visit_win.hpp` · Taskbar, VisitWindow, `src/graphics.hpp` · presentOuting, `src/windows.cpp` · survey, paintVisit, `tests/visit.cpp`, `tests/npr_win.cpp` · layers, `tests/desktop_win.cpp` · visit

## Moves

Beckon runs Rise, two strides Out, Leap, Climb and Rim. Retreat runs Drop, Bound, two strides Home, the turn at the desk and Sit. `scene.perched` marks the poses behind the bar. `close` is one only while both paws hold the edge, and gestures, autonomy and the timeout depend on that. The drop between desk and bar comes from the real distance, so jump lengths vary: ask `Visit::leapTicks(drop)` and `boundTicks(drop)`, never a constant.

The cat may only change between the desk room and the bar while `Visit::unseen` holds. `hidden`, `gone` and `settle` leave at least 40 such ticks for the pictures to swap.

The owner's rule (2026-12-25): the cat stays while someone plays and leaves five seconds after they stop. `Workbench::company` holds the five seconds. They start at the end of Climb and again after every gesture, hand movement or `play()`, and do not run down during a response or a leaf. The 8 seconds plus `wait` in `beckon` only cover the way there. The host calls `play()` when the pointer moves inside `Sill::beside`; a resting pointer or one on the taskbar does not count.

A visit the cat starts itself runs through its leaves. The first interaction at the rim hands it over through `adopt`, and the same rule applies. Mouse input does not end such a visit, because nobody could reach the cat otherwise. A key does. A click on the cat still sends it home. Evidence: `tests/interaction.cpp` · company, `tests/visit.cpp` · geometry; uncommitted.

Both paws must pass over the edge, not through it. The body rises to its first stop before the first paw, with the neck tucked. If the body stays lower, LegIK runs out of reach and drags the paws through the bar.

Paws keep their authored target in the air: `Separation::resolve` gets them as working while `aloft()`. Otherwise the gaze moves the head, the head pushes a paw, and a change of mind alters a jump that should be atomic (`redirects` · "interrupted paw").

Before a paw hooks over the edge it is below `articulation.support`. Code that keeps paws on their support must not lift such a paw, or the leg is pulled to the edge while the body is still far below it (`workbench` · "reel hit an IK limit", `handoff_journeys` · "IK limit").

The wrist of a hooked paw folds within one mesh ring. `deform` lights that ring by its own surface while `hang` is set, because averaged normals ink the whole fold (`visit` · "dark fold on a hooked wrist"). It shows best on the white cat.

## Pictures

- `Shot::Desk` and `Shot::Cat` are the two layers on the desktop. The desk window never moves. The cat window draws the cat, with the props as a hold-out in the depth buffer, and lets clicks through except on the peeking head.
- `Shot::Whole` is one picture for the benchmark and offline exports only. `Stage::peeks` switches its camera from the desk to the bar while the cat is out of sight. The bar is never painted: `Stage::bar` writes depth only and hides the body below the edge.
- The owner rejected any platform in front of the cat (2026-12-25), so do not draw a stand-in for the taskbar in the product. Streaming uses the same two layers as normal use. An OBS window capture therefore shows only the desk during a visit, which the owner accepted.
- A green screen fills the desk window only. `Renderer::backdrop` leaves the visit picture transparent, or it would cover the desktop with green (`npr` · "green screen over the desktop").
- `Sill::room` keeps the cat inside a 400 × 340 picture by sliding the picture around it. After any change to the route, the gait or the tail, measure the free play on both sides for trips to the left and the right. The seated tail always lies on the left, so the two directions need different numbers. `visit` fails with "cropped by its picture".
- The left route passes the mouse, and a mirrored trip to the right reuses it. Check paw prints against the mouse and its mirror image.

`src/npr/flesh.hpp` uses `near` and `far` as names, which `windows.h` defines as macros. Include the 3D headers first, as `src/visit_win.hpp` and `tests/desktop_win.cpp` do.

The offset of the moving picture travels with `IDXGISwapChain2::SetMatrixTransform`, which takes effect with the next Present. Setting it on the DirectComposition visual needs a separate Commit, which can land one frame away from the picture and made the walking cat step back by two pixels. The clip at the bar stays on the parent visual, because a clip on the picture would move along.

## Retuning the walk

`Route::count` is 2: long strides of about one leg length. Stances are indexed by landing and the desk columns (first outbound, last homeward) are shared with `Handoff`. Pivots at every node reuse `pivotFoot`. A random search over prints, knots and `pace` against the limits of `tests/workbench.cpp` · path finds a clean set within a minute, but sample at least every two ticks: four ticks of overreach hid between coarser samples.

## Checks

`ctest --test-dir build -j 12 -R "visit|workbench|npr|desktop_win|baseline"`. Look at a trip with `turntable --desktop 100 560 210` (1000 × 640, both layers over a mock desktop) or `--bench 100 0 0` (one picture). To judge the live windows, record the screen at 60 fps and search for single frames that step backwards. Repeated frames also come from sampling a 165 Hz display at 60 fps.
