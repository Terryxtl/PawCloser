# Keyboards, languages, displays and streaming

- Status: verified on Windows x64 with LLVM-MinGW and MSVC, portable parts with GCC 15. One 100% display only. Mixed-DPI displays, hotplug, OBS itself, ISO/JIS hardware and a real sign-in are unverified.
- Last verified revision: `0d3174a` plus uncommitted P6 changes
- Evidence: `src/board.hpp` · Board::of, find, like, `src/text.hpp` · PAW_TEXT, tr, `src/screens.hpp` · Perch, regrip, `src/screens_win.hpp` · listScreens, `src/keymap_win.hpp` · usualStandard, keyNames, `src/integration_menu_win.hpp` · setCapturable, `src/startup_win.hpp` · Startup, `src/windows.cpp` · settle, keepSpot, drag, furnish, integrate, `tests/board.cpp`, `tests/text.cpp`, `tests/settings_win.cpp`, `tests/cats_win.cpp`

## Keyboards

Nine boards share one case, so routes, paws and camera never change. Only pitch and row depth do. A cap ID is an index into its own board: never carry one across `Workbench::setBoard`, and call `DeskInput::clear` first. Extended scan codes are `0x100 | scan`, Pause is `0x145`.

`Board::like` replaces a missing key with the nearest cap that is not closer to the centre line. Closer caps make the anonymous pads unreachable. After any size change run `board_test`, which strikes every cap on every board.

Windows reports the input language, not the shape of the keyboard. `usualStandard` is a guess and the menu must keep a manual choice. `keyNames` maps scan codes once per layout. Do not query names or key state per keystroke.

## Text

Every visible line goes through `tr(Text::id)`. The table fails to compile if a language is missing. Languages are saved as numbers, so append only. `text_test` checks placeholders, tray and balloon length limits, ampersands and leftover Han characters. In a menu, `&` is an accelerator.

## Displays

The process is Per-Monitor V2. `Perch` stores the right end of the desk (column 310) and the bottom of the window as a fraction of each display, keyed by the device interface path, because `\\.\DISPLAY1` names move when a cable does. An unplugged home is kept, not rewritten: only a drag, the display menu or the tray reset may change it. `settle` must be safe to repeat, since display, DPI and work area messages arrive in bursts. Skip it during a drag and during benchmarks, which keep raw pixels.

While dragging, the pointer picks the DPI. Using the window rectangle makes a growing window flip between two displays.

At 100% a unit of the 400 × 340 picture is .85 logical pixels (`Perch::width`). `placeDesktop` keeps 4 pixels per percent, for benchmarks only.

`src/screens.hpp` · CatScale lists the sizes, 40% to 200% in steps of 10. The settings file, the panel command and the menu use it, `panel/src/controls.rs` · scale repeats the numbers, and benchmarks still take only 40, 100 and 140. A new size goes through `Graphics::resize`, not `rebuild`: on the development laptop a resize with its frame took 6 to 8 ms, a new device about 800 ms. Every reference to a swap chain buffer has to go before `ResizeBuffers`, including the visit window's and the Direct2D target. Checked at `d10a73a` plus uncommitted changes with `npr` · resizing on WARP and a scratch program on the real adapter. Not yet watched in the running app.

The desk ends at column 307 and a seated cat stays left of 320, but a lying cat puts its head at 380 to 391. At the right edge `Lean` therefore slides the window in. `App::seat` is the resting place and the window rectangle may differ from it by `lean.pixels()`, so never save the rectangle without undoing that (`keepSpot`). `text_test` · "lying cat cut off".

## Window sides

- Evidence: `src/npr/stage.hpp` · Stage::extent, Footprint, `src/desktop_win.hpp` · keepColumns, `src/windows.cpp` · App::trimSides, `tests/baseline.cpp` · footprint, `tests/desktop_win.cpp`

The picture stays 400 × 340 logical pixels, because lying cats reach column 391 and a shift change uses all of it. A window region keeps only the columns in use: 60 to 320 for the default cat at the desk. It widens at once and narrows after 45 frames. Clicks beside it reach other windows without polling the pointer. The region also clips the DirectComposition picture, so anything new that is drawn on the desk must be counted in `Stage::extent` or `Graphics::extent`. Window coordinates and saved spots do not change. Streams and benchmarks keep the full window.

## Streaming

The window has WS_EX_NOREDIRECTIONBITMAP, so BitBlt capture is empty. Windows.Graphics.Capture returns real alpha. OBS also skips tool windows, hence `setCapturable`. WS_EX_NOACTIVATE is what keeps the cat off the taskbar then.

Green screen output must be opaque everywhere, including antialiased edges. Pushing single pixels away from the key left green irises blotchy. `forGreenScreen` swaps the whole eye palette instead, and `awayFromGreen` only handles the rest.

## Startup and settings

The Run registry value is the only record. Task Manager disables an entry through StartupApproved, where an odd first byte means off. Tests pass their own registry root. Settings version 8 reads 1 to 8 and adds `auto_music` (uncommitted over `d10a73a`, `src/settings_win.hpp`, `tests/settings_win.cpp`).

## Installer

- Evidence: `packaging/installer.nsi` · quit, closeCopy, `tests/installer.ps1`, `CMakeLists.txt` · installer target

Installer branding (Windows 11, `d10a73a` plus uncommitted changes). `packaging/installer.nsi` · showAppIcon hides the MUI bitmap and centers the executable's icon resource 103 on white. MUI_ICON and MUI_UNICON both use app.ico. Verified the release welcome page after Back and the finish page in an isolated build. Extracted shell icons matched for setup, the isolated uninstaller and the app.

Interactive setup (verified on Windows 11, `d10a73a` plus uncommitted changes). Keep both MUI welcome and directory pages on upgrades. Skipping the directory page removed the last Install button and started writing immediately. `packaging/installer.nsi` · showDestination locks the previous location while keeping confirmation visible. Checked the Chinese welcome and Install buttons on the release package with an existing installation and on a test build with an unused uninstall key. Neither check proceeded to install. Explicit `/S` remains silent.

The app and `PawCloserPanel.exe` always ship together (owner, 2026-12-25). Packaging must not require Rust: without Cargo the target takes a ready-made panel from beside `PawCloser.exe`, and `installer.nsi` stops when there is none. Only gestures are optional. NSIS `File` needs backslash paths, so CMake passes SHELL_PATH. All copies share one window class: match the process image before posting WM_CLOSE. The uninstaller deletes by name and never recursively, because users may keep a Python vision pack in the same `vision` folder. Add each new gesture file to the install list, the delete list and the count in the test. An upgrade waits for vision_worker.exe as well as the program, since the job kills it asynchronously. The test uses the real Start menu and Run key, so keep it out of CTest and keep its refusal when PawCloser is installed. To test on such a machine, run copies of the script and test with the uninstall key, shortcut and Run value renamed. Clean systems and downgrades are unverified.

## Building with MSVC

MSVC rejects a string literal over 16 KB (C2026), while Clang and GCC accept it. `src/npr/shader.hpp.in` therefore uses one literal per HLSL file. Split a file before it passes 16,380 bytes, as was done with `hair.hlsl` and `markings.hlsl`. A new HLSL file also goes into `CMakeLists.txt`, `shader.hpp.in` and `tools/frame.hpp`. Build with Visual Studio before pushing, because Windows CI does.

`ctest --test-dir build -j 16 -R "board|text|settings_win|desktop_win|cats_win|desk_input"`. Sheet of all boards: `turntable --boards 100 35`, raw RGB at 1200 × 1020.

## Windows icons

Verified at `c411164` plus uncommitted icon changes with an MSVC x64 Release build. All 19 embedded images matched the rendered PNGs and loaded with `LoadImageW`.

CMake compiles `src/icons/icons.rc` into `PawCloser.exe`. Keep `IDI_PAW_APP` first for the shell and window class (`src/windows.cpp`). `TrayIcon` in `src/tray_win.hpp` uses `IDI_PAW_TRAY` at the system small icon size and switches to `IDI_WARNING` while the camera is active.

The build consumes the ICO files directly. After editing `src/icons/tray.svg`, refresh all sizes of `tray.ico` (16, 20, 24, 28, 32, 40, 48, 64) and the 16, 20 and 24 px entries of `app.ico`. Render the remaining `app.ico` entries (28, 32, 40, 48, 64, 96, 128, 256) from `src/icons/app.svg` to keep the small cat face legible.

Verified on Windows x64 at `d10a73a` plus uncommitted icon fixes. GPUI 0.3 loads group 1 from the settings executable. `panel/build.rs` compiles `panel/panel.rc` against the same `app.ico`. Rebuild the panel when the ICO changes, including when supplying a prebuilt panel. `tests/panel_win.cpp` checks that resource before the pipe test.

`packaging/installer.nsi` installs `app.ico` as `PawCloser.ico`, sets the Start shortcut to that file at index 0 and notifies the shell. An isolated shortcut upgrade verified the new target and icon location. `tests/installer.ps1` also checks icon installation and cleanup. The live Start menu cache was not tested.
