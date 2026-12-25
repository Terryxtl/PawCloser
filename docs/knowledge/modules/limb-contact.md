# Limb clearance, contact and soft tissue

- Status: verified on Windows x64 LLVM-MinGW Release, `0d3174a` plus uncommitted changes, 60/60 CTest and offline renders from four views. No GPU, power or art review.
- Evidence: `src/npr/separation.hpp` · Separation::resolve, `src/npr/proxy.hpp`, `src/npr/body_proxies.hpp` · Proxies, `src/npr/fillet.hpp` · Fillet, `src/npr/sweep.hpp` · Sweep, `src/npr/flesh.hpp` · Flesh, tissue, Flesh::Governor, `tests/{separation,flesh,clearance,gait,transitions}.cpp`
- User documentation with parameters, figures and open points: [ANIMATION.md](../../ANIMATION.md)

## Order of the stages

`Workbench` poses, then `Separation::resolve` edits the Posture, then `deform` skins it and joins the limb roots with `Fillet`, then `Stage::dress` runs `Flesh`. Only the last stage has a memory. Everything before it depends on the pose alone, so scrubbing and any frame rate give the same bones.

`Stage::dress` without a `Flesh*` uses the stateless contact pass (`Flesh::press`). The baseline tools and the plain turntable take that route. With one, `Scene::clock` must rise with the frames. The same clock twice is a no-op; a clock that runs back, a gap above 0.25 s or a leap resets the cage. A second cat needs its own Flesh, and `renderer.hpp` swaps the two when the guest takes the desk.

## Traps

- **Solve Separation once.** Resolving again from the new pose opens the contacts further, but crossing limbs then flip sides from one tick to the next.
- **Capsules are for the bones only.** They miss the drawn skin by up to 9 units behind the knee, so contacts built on them never close. `Sweep` works on the mesh sections.
- **Never push a fat part along the nearest normal of a thin one.** Inside a forearm that normal may point at the far side. The softer part dents along its own inward normal and the harder one backs out along the same line, sharing the thickness from `Near::leave`.
- **Leave the trunk out of the contacts.** Limbs grow out of it and the fillet joins them. Letting a foot dent it gives the rump corners.
- **Fade what is hidden.** `shown` (buried in the trunk) and `edge` (caps, cheeks) keep hidden rings from snapping about. Without them they jump 15–28 units per frame.
- **`Settle` moves the coat after skinning.** `deform` returns proxies that already lie on the floor through its last argument. Use those, not `Proxies::of`, for a curled or rolling cat.
- **Per-vertex trigonometry shows.** `Settle::station` folds the bend and the yaw into one sine and cosine. The curl went from 2.10 to 0.70 ms.

## Paw shape

Verified the same way, 60/60 CTest. Evidence: `src/npr/model.hpp` · pad, limbAngle, Limb::point, `src/npr/posed_limb.hpp` · PosedLimb, `src/npr/coat.hlsl` · coat, picture in `docs/art/paws.webp`.

- A paw wall that widens down to the ground, with painted toe lines and a thick ankle, reads as a hoof. The `pad` table is widest at height 9.8, rounds in below and leaves a slim wrist. `limbAngle` gives each toe three segments below ring 6, so the grooves in `Limb::point` have vertices of their own at no extra triangles.
- Keep the front of the pad within 19 units of its centre. At 20 the seated paw enters the near keys (`workbench`, `handoff_journeys`). The table therefore grows backwards: depth 20 with its centre at -1.
- Half width 20 is the limit set by the mouse. On the outermost key the pad reaches x=-87.4, and the route to the left passes at -117.7, so `Bench::mouseRest` must keep its 15-unit half width between them (-102.5). A wider pad needs another route first.
- Slimming the wrist or hind instep further exposes a joint (`ik`) or folds the instep in a crouch (`posture`). The blend from pad to ankle in `PosedLimb` starts at `wrist-2` for that reason.
- Toe lines must be judged at 400 px, the 100% desktop size. Lines that look right in a close-up vanish there. They fade out on the sole so that they do not cross the pads.

## Judging a change

`tools/clips.hpp` records every behaviour, gesture, trip and `chaos:<seed>` as scenes. `inspect clear` and `tests/clearance.cpp` share it with `tools/clearance.hpp`, so a clip that fails in the test can be drawn with `inspect sheet <clip> ... 1` at once. Set `PAW_RAW=1` to see the authored pose, or `PAW_FLESH=low` for contacts without springs.

The clearance limit is 13 units, half a forearm. Exceptions name a clip and a reason. Look at the frame from four sides before adding one. The deepest overlaps left are hidden: the elbow in the haunch of a loaf (14.5), the chin on hock and forelegs in a curl, the upper arm under the rim while climbing.

A jump exceeds any limit on joint speed. Skip `Workbench::aloft()` and `Scene::perched` in continuity checks; `tests/visit.cpp` covers them.

To compare with an older revision, build its `tools/inspect.cpp` next to the current one and stack two `inspect video` outputs. Compare cost on a quiet machine and in turns, as a parallel build doubles the figures. For a pure refactor, hash the output instead: `turntable` in every mode, `inspect trace` on every clip and `inspect clear` are bit-identical between runs of one toolchain. Only debug 1 is not, because it draws the CPU time.

## Tuning

- `tissue::armSoft`, `legSoft`, `cheek` set who gives way. `Flesh::follow` comes from `Scene::give`, which is `Cartoon::follow`.
- `Workbench::stylize(Cartoon)` scales exaggeration, squash, anticipation, follow and tempo separately. Contacts with keys and the floor ignore it.
- While sitting idle the breath moves the skin by more than the wake threshold (0.8 units), so the cage sleeps only 17% of the time. Raising the thresholds to 0.06 and 1.2 gave 31% and is not worth a visible step.
