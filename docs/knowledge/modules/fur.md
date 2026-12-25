# Fur and soft light

- Status: verified on Windows x64 LLVM-MinGW Release, `0d3174a` plus uncommitted changes, 61/61 CTest, `npr` and `cats_win` also with MSVC, offline renders and one offscreen frame on Iris Xe. Desktop review pending.
- Evidence: `src/npr/hair.hlsl` · locks, hair, `src/npr/coat.hlsl` · coat, `src/npr/model.hpp` · tailRadius, seatedControls, `src/npr/posed_limb.hpp` · shapeHind, `src/npr/tail_bend.hpp` · TailBend

## Hair

`hair` returns -1 to 1 from rest coordinates, so locks never slide on the skin. The one value shades the coat, breaks up the light and shifts the edges of the markings. Around a limb the lattice must have a whole number of cells, or a seam shows at the back.

- Wide cells (44 around the trunk) look like dirt on pale cats. Narrow, long ones (76) read as hair. Judge on the white and Siamese cats.
- The locks converge at the nose. Without the fade near it the chin looks pleated. Behind the ears the origin moves down, or the nape shows a starburst.
- Shifting stripes by more than about 2 units makes them look stepped.
- The hash keeps to small whole numbers. A `sin` hash would differ between the GPU and the offline renderer.

Pale coats end in a darker tone of their own colour, not in ink. Only parts without fur keep the ink edge.

## Inside the ears

`coat.hlsl` · Ear. Keep the run from a deep root to a light tip: a flat bright pink for every cat was rejected by the owner on 2026-12-25 as wrong for the breeds. The skin mixes with the coat at that ear, more so under a dark nose, so a new breed needs no parameter. A root as dark as (.62,.29,.26) looks brick red on pale cats. The settings panel still draws one fixed pink in `panel/src/cat.rs` · head.

## Haunches and tail

- Keep the seated widths in `seatedControls`. Two or three units more at the flank fail `posture` with "trunk volume changes with the pose". `shapeHind` at 1.30/1.16 fails `posture` (hip width over 89), `flesh` and `clearance`. Keep the radii in `Proxies` equal to it.
- `tailRadius` peaks at 16. At 16.6 tight curls fold the skin (`posture`). `TailBend` rests a thick or bristling tail on its own radius; a fixed height of 16 puts it through the floor during `Puff`.
- A shorter tip cap than 12% of the length looks cut off.

## Cost

Offscreen, 560 x 476, 4x MSAA, one seated cat, GPU timestamps: Iris Xe 1.60 to 2.01 ms, RTX 3060 Laptop 0.055 to 0.071 ms.
