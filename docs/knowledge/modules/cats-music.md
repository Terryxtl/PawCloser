# Cats, shift changes and the music desk

- Status: verified on Windows x64 LLVM-MinGW Release with synthetic input and one real loopback check. Real songs, listening and UHD 620 unverified.
- Last verified revision: `0d3174a` plus uncommitted P5 changes
- Evidence: `src/npr/breeds.hpp` · breeds, `src/npr/handoff.hpp` · Handoff::sample, `src/npr/deck.hpp` · DeckPlayer, `src/beat.hpp` · BeatTracker, `src/music_win.hpp` · MusicCapture, `src/roster.hpp` · Roster, ShiftClock, `src/npr/workbench.hpp` · relieve, setMusic, hear, `tests/handoff.cpp`, `tests/deck.cpp`, `tests/beat.cpp`, `tests/cats_win.cpp`

## Cats

One mesh, one rig. A breed is shader parameters (`Fur`), a `Physique` applied while deforming, a personality and a few reactions. `Physique` must never move a joint, a sole or a paint coordinate: all contact tests rely on the shared gait. Breed numbers are saved, so append and never reorder.

`src/npr/fur.hlsl` is included by both C++ and HLSL. Keep every member group at 16 bytes. Its offset in the constant buffer follows `mouth` and is asserted in the renderer. `Greeting::seconds` is its own clock, used by `Workbench::greetLength`. It does not follow `Autonomy::duration`, and several greetings are shorter than the leaf they play.

## Shift change

`Handoff` is a pure function of a 240 Hz tick and starts from a seated desk. `Workbench::relieve` only records the request. The change begins once paws, sleep, route and record are done, and a newer request replaces one that has not started. `scene.guest` carries the second cat, whose vertex buffer exists only while it is on stage.

The stop positions are tuned to the silhouette. After changing head, neck or trunk proportions, run `handoff_test geometry 0 11`. It rejects any overlap of the two skins and a forehead gap above 10 units. Set `TUNE=1` to print the gap. Retune `meet` first. `Advance` waits for the resident's tail to clear, so any change to `Route::leave` also needs the geometry run. The resident's idle weight shift is faded out and passed to the newcomer, otherwise the hips jump at both ends.

## Music desk

Audio samples stay in the capture thread. Only `Music` (tempo, phase, levels) reaches the UI thread, already projected to the present by the newest sample time. `DeckPlayer` schedules a stroke `lead` seconds before the predicted beat, so new gestures must land at t=0 of their own clock. A held record turns by paw travel divided by radius. The test compares both every tick.

Automatic switching (uncommitted over `d10a73a`): `BeatTracker` ticks `DanceGate` at 100 Hz on the capture thread. `Music::dance` survives brief rests. `windows.cpp` separates saved permission (`settings.autoMusic`, panel `music`) from the console request (`workbench.musical()`, panel `dj`). Only `switchDeck` pauses and restores live input for a transition. Desk sounds are part of the mix while waiting. `pauseMusic` stops capture on lock, disconnect, suspend, preview and full-screen hiding without changing permission. `resumeMusic` checks visibility, session and desk state before restarting. Only `toggleMusic` changes and saves permission. See `tests/beat.cpp` and `tests/panel_win.cpp`.

Verified with synthetic beat, deck, panel, text and settings tests. Real playback transitions remain unverified.

In `src/music_win.hpp`, a loopback endpoint delivers no packets during silence, so the worker must feed silence itself or the tracker never stops.

`Autonomy::tick(...,keys=false)` bars leaves that need the keyboard or mouse. `Workbench::schedule` passes false whenever the console is on the desk, and also outside the typing demonstration.

`windows.h` defines `near` and `far`. Avoid both names in headers included by the desktop app.

## Verification

`ctest --test-dir build -j 10 -R "handoff|deck|beat|cats_win|settings_win|autonomy"`. Render a sheet with `turntable --cats 320`, or a clip with `--handoff` and `--music`. `PawCloser.exe --handoff|--music integrated 100 out.tsv` opens a real window for about 70 seconds. The music benchmark analyses a synthetic beat and never opens a device. Right-clicking the window or a display change cancels a benchmark with exit code 2.
