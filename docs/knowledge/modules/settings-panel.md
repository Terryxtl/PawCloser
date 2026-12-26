# Settings panel

- Status: verified on Windows 11 x64, one 100% display, with LLVM-MinGW for the host and MSVC Rust 1.100 for the panel. MSVC syntax check of the host passed. IME composition, other scaling, screen readers and the installed copy are unverified.
- Last verified revision: `04b4fe1` plus uncommitted changes
- Evidence: `src/panel_win.hpp` · PanelView, PanelRequest, panelCommand, PanelProcess, `src/child_win.hpp` · launchChild, `src/command_win.hpp`, `src/windows.cpp` · menu, openPanel, brokenPanel, readPanel, obey, choose, `panel/src/`, `tests/panel_win.cpp`

## Ownership

The host owns every setting. `PawCloserPanel.exe` shows the last state it was sent and never updates itself ahead of an answer, so a refused request needs no error path. Menu and panel both end in `App::choose(cmd)`. Add a setting there first, then to `PanelView::state`, `panelCommand` and `panel/src/host.rs` · State. A field missing on either side fails `panel_win`.

Requests carry the wanted value, never "toggle". `panelCommand` returns 0 when the value is already set or the menu would not offer the item now. List items go by path or display number, not index, because lists move between two states.

Consent stays in the host: `camera 1` and `keys 1` only reach the same dialogs as the menu. While a dialog, the menu or a drag is active every request is dropped except `camera 0`.

## Tray clicks

Verified at `d10a73a` plus uncommitted changes with `panel_win` (synthetic click sequences and panel protocol). In `src/tray_win.hpp` · TrayClicks and `src/windows.cpp` · onTray/onTimer, the first release stops active capture immediately or schedules the position reset after the system double-click interval. A double-click cancels the reset, consumes the final release and opens or raises the panel. If the panel executable is missing, the full menu opens. Physical tray input remains unverified.

## Short menu

`App::menu` is brief while `PawCloserPanel.exe` exists and has not failed in this run: daily actions, consent-sensitive off switches and Quit. Everything else is panel only. A new setting needs a panel control, and an entry in the full menu, which is the fallback when the file is missing or the panel ends before it sends `ready` (after its window opens). The theme is the exception: it only changes the panel, so no menu has it. The next successful open makes the menu short again.

Frame statistics are on the General page. `measured` follows what `report()` can show, so gesture counts stay reachable without a frame measurement. The spin and view-angle items exist only in the full menu.

## Pipes

Same private job as the camera worker, via `launchChild`. Only the child holds the other ends, so no other program can send requests. Window messages would not give that. Reading and writing run on two threads, because a stuck panel must not block the cat. The state goes out on a 250 ms timer and after each request, only when it differs. Displays and the startup entry are re-read every eighth tick.

A panel must call `AllowSetForegroundWindow` for the host before a request, or the question opens behind it.

## Text and colours

The host sends the whole `PAW_TEXT` table by name and the breed colours, so `panel/` holds no translation and no palette of cats. `pages.rs` · words collects the names it uses from its own source. `cargo test` checks them against `src/text.hpp`, and `--check` against the live host.

The theme (0 follows Windows, 1 light, 2 dark) is a host setting like the rest. `Theme::of` picks the colours, `Theme::frame` gives the native title bar the sidebar colour through DWM. Windows 10 refuses the colours and only takes the dark flag.

## Look

- Orange marks what is on, plus one strong button per page. Everything else stays neutral. Colours live in `theme.rs`, shadows in `Theme::lift`.
- `Panel::pick` shows options side by side when they are few and short, and as a list otherwise. The width is estimated from the label, so a long translation turns into a list by itself. Do not choose the form by hand.
- Text follows the Windows 11 ramp through `theme.rs` · Ramp: 12/16, 14/20 and 20/28. Do not set a size without its line height, or GPUI uses 1.618.
- Microsoft YaHei UI and JhengHei UI have no semibold, so 600 comes out as bold. Mark a chosen item with colour, not weight.
- Latin languages use the Segoe UI Variable Text and Display cuts when both are installed, and Segoe UI otherwise. The fallback on Windows 10 is untested.
- `cat.rs` copies the front view of the 3D cats in `docs/art/cats.webp`: huge low eyes, small ears, tiny muzzle. Compare with that picture after a change to the model.
- `Panel::slider` serves the volumes and the cat size. It uses `on_drag_move`, so a drag goes on outside the rail. GPUI stops the move that starts a drag, so the `on_drag` callback has to ask for that position itself.
- Knobs glide with `with_spring`, which keeps its position by element ID. A state from the host retargets it.
- Icons are inline SVG in `icons.rs`. `svg().data` needs no asset source.

## Pitfalls

- An open list needs the occluding layer in `render` below it. With `on_mouse_down_out` instead, a press on its own button would close and reopen it.

- `gestures.hpp` and `settings_win.hpp` must come before `windows.h`, which defines `near`.
- Cargo reads `panel/.cargo/config.toml` from the working directory. Build inside `panel/`, or the static C runtime is lost.
- Darken cream by RGB channel. Lowering HSL lightness turns it orange.
- Group opacity in GPUI applies to each path. Overlapping shapes show through.
- After its appearance callback GPUI sets the dark title bar flag from Windows again (`gpui_platform_windows` · handle_system_theme_changed). Call `Theme::frame` from a spawned task, or a fixed theme loses its title bar.
- `PrintWindow` captures the title bar but not the GPUI content. For the content use `Window::render_to_image` in a scratch copy with the `test-support` feature. Both work on a locked session. A window opened with `show: false` renders a 1 by 1 image; one placed off screen gets a default size, so call `Window::resize` after opening. `Window::dispatch_event` and `dispatch_keystroke` drive the controls there, and the requests appear on standard output.

## Checks

`ctest --test-dir build -R "panel_win|camera_win|text|settings_win"` and `cargo test` in `panel/`. `panel_win` skips the conversation with the real panel until `--target panel` has been built. For an end-to-end run, compile a copy of `src/` whose `SettingsFile::localDirectory` points elsewhere: the known folder cannot be redirected by an environment variable.
