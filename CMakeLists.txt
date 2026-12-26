cmake_minimum_required(VERSION 3.20)
project(PawCloser VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
  add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/utf-8;/W4;/permissive->")
else()
  add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wpedantic>")
endif()
enable_testing()
add_executable(adapters_test tests/adapters.cpp)
add_test(NAME adapters COMMAND adapters_test)
add_executable(vision_tracker_test tests/vision_tracker.cpp)
add_test(NAME vision_tracker COMMAND vision_tracker_test)
if(WIN32)
  enable_language(RC)
  add_executable(PawCloser WIN32 src/windows.cpp src/icons/icons.rc)
  target_include_directories(PawCloser PRIVATE src/icons)
  target_link_libraries(PawCloser PRIVATE shell32 wtsapi32 winmm comdlg32 uuid shcore)
  # Opt-in only. The native focus check needs its own foreground window.
  add_executable(desktop_probe tools/desktop_probe_win.cpp)
  target_link_libraries(desktop_probe PRIVATE wtsapi32)
  foreach(target PawCloser desktop_probe)
    target_link_libraries(${target} PRIVATE d3d12 dxgi dcomp d2d1 dwrite ole32 oleaut32)
  endforeach()
  if(MINGW)
    target_link_options(PawCloser PRIVATE -municode -static)
  endif()
  set_property(TARGET PawCloser PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  add_executable(benchmark_win_test tests/benchmark_win.cpp)
  add_test(NAME benchmark_report COMMAND benchmark_win_test)
  add_executable(camera_win_test tests/camera_win.cpp)
  add_test(NAME camera_win COMMAND camera_win_test)
  add_executable(vision_capture_win_test tests/vision_capture_win.cpp)
  set(vision_capture_libs mf mfplat mfreadwrite mfuuid ole32 uuid)
  target_link_libraries(vision_capture_win_test PRIVATE ${vision_capture_libs})
  add_test(NAME vision_capture_win COMMAND vision_capture_win_test)

  # Keep the desktop binary and the default build independent of ONNX Runtime.
  set(PAW_ORT_ROOT "" CACHE PATH "Optional ONNX Runtime 1.24.4 Windows x64 CPU SDK")
  if(PAW_ORT_ROOT)
    add_executable(vision_worker tools/vision_worker.cpp)
    target_include_directories(vision_worker SYSTEM PRIVATE "${PAW_ORT_ROOT}/include")
    target_link_libraries(vision_worker PRIVATE ${vision_capture_libs} bcrypt
                          "${PAW_ORT_ROOT}/lib/onnxruntime.lib")
    if(MINGW)
      target_link_options(vision_worker PRIVATE -static)
    endif()
    set_target_properties(vision_worker PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "$<TARGET_FILE_DIR:PawCloser>/vision")
    set(PAW_ORT_DLL "${PAW_ORT_ROOT}/lib/onnxruntime.dll" CACHE FILEPATH "ONNX Runtime 1.24.4 to run and ship, such as the reduced build")
    add_custom_command(TARGET vision_worker POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PAW_ORT_DLL}"
              "$<TARGET_FILE_DIR:vision_worker>/onnxruntime.dll" VERBATIM)

    # Everything the installer adds for gestures. PCs without the Visual C++
    # runtime need the copies here. The last step runs it on a blank image.
    set(PAW_VISION_MODELS "${PROJECT_BINARY_DIR}/vision" CACHE PATH "Folder with the two ONNX models")
    file(GLOB crt "$ENV{ProgramFiles\(x86\)}/Microsoft Visual Studio/2022/*/VC/Redist/MSVC/14.*/x64/Microsoft.VC143.CRT"
                  "$ENV{ProgramFiles}/Microsoft Visual Studio/2022/*/VC/Redist/MSVC/14.*/x64/Microsoft.VC143.CRT")
    find_path(PAW_CRT_DIR vcruntime140_1.dll PATHS ${crt} NO_DEFAULT_PATH DOC "Visual C++ x64 redistributable files")
    set(PAW_VISION_PACK "${PROJECT_BINARY_DIR}/vision-pack")
    add_custom_target(vision_pack
      COMMAND ${CMAKE_COMMAND} -E rm -rf "${PAW_VISION_PACK}"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${PAW_VISION_PACK}"
      COMMAND ${CMAKE_COMMAND} -E copy
              "$<TARGET_FILE:vision_worker>"
              "${PAW_VISION_MODELS}/palm_detection_mediapipe_2023feb.onnx"
              "${PAW_VISION_MODELS}/handpose_estimation_mediapipe_2023feb.onnx"
              "${PAW_CRT_DIR}/msvcp140.dll" "${PAW_CRT_DIR}/msvcp140_1.dll" "${PAW_CRT_DIR}/vcruntime140.dll" "${PAW_CRT_DIR}/vcruntime140_1.dll"
              "${PROJECT_SOURCE_DIR}/packaging/vision-models.txt" "${PAW_VISION_PACK}"
      COMMAND ${CMAKE_COMMAND} -E copy "${PAW_ORT_DLL}" "${PAW_VISION_PACK}/onnxruntime.dll"
      COMMAND ${CMAKE_COMMAND} -E copy "${PAW_ORT_ROOT}/LICENSE" "${PAW_VISION_PACK}/onnxruntime.txt"
      COMMAND ${CMAKE_COMMAND} -E copy "${PAW_ORT_ROOT}/ThirdPartyNotices.txt" "${PAW_VISION_PACK}/onnxruntime-notices.txt"
      COMMAND "${PAW_VISION_PACK}/vision_worker.exe" --check > "${PROJECT_BINARY_DIR}/vision-pack.bin"
      DEPENDS vision_worker VERBATIM)
  endif()
  find_program(PAW_CARGO cargo DOC "Rust toolchain for the settings window")
  # cmake --build <dir> --target installer
  find_program(MAKENSIS makensis PATHS "$ENV{ProgramFiles\(x86\)}/NSIS" DOC "NSIS 3 compiler")
  if(MAKENSIS)
    if(NOT PAW_CARGO)
      message(STATUS "No Rust: the installer takes a ready-made PawCloserPanel.exe from beside PawCloser.exe.")
    endif()
    if(TARGET vision_pack)
      set(vision "/DVISION=$<SHELL_PATH:${PAW_VISION_PACK}>")
    else()
      message(STATUS "The installer will not include hand gestures. Set PAW_ORT_ROOT to add them.")
    endif()
    add_custom_target(installer
      COMMAND "${MAKENSIS}" /V2 /WX /INPUTCHARSET UTF8 "/DVERSION=${PROJECT_VERSION}" "/DAPP=$<SHELL_PATH:$<TARGET_FILE:PawCloser>>"
              "/DOUT=$<SHELL_PATH:${PROJECT_BINARY_DIR}/PawCloser-Setup-${PROJECT_VERSION}.exe>" ${vision}
              "/DPANEL=$<SHELL_PATH:$<TARGET_FILE_DIR:PawCloser>/PawCloserPanel.exe>"
              "${PROJECT_SOURCE_DIR}/packaging/installer.nsi"
      DEPENDS PawCloser VERBATIM)
    if(TARGET vision_pack)
      add_dependencies(installer vision_pack)
    endif()
  endif()
  # The settings window. cmake --build <dir> --target panel
  # Not part of the default build: the first one compiles all of GPUI.
  set(PAW_PANEL "$<TARGET_FILE_DIR:PawCloser>/PawCloserPanel.exe")
  if(PAW_CARGO)
    # Cargo finds panel/.cargo/config.toml from the working directory.
    add_custom_target(panel
      COMMAND "${PAW_CARGO}" build --release --locked --target-dir "${PROJECT_BINARY_DIR}/panel"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PROJECT_BINARY_DIR}/panel/release/PawCloserPanel.exe" "${PAW_PANEL}"
      WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}/panel" USES_TERMINAL VERBATIM)
    if(TARGET installer)
      add_dependencies(installer panel)
    endif()
  endif()
  # Talks to the real panel too, without a window, once that has been built.
  add_executable(panel_win_test tests/panel_win.cpp)
  target_link_libraries(panel_win_test PRIVATE shell32 ole32 comdlg32 uuid winmm shcore)
  if(MINGW)
    target_link_options(panel_win_test PRIVATE -municode)
  endif()
  add_test(NAME panel_win COMMAND panel_win_test "${PAW_PANEL}")
  add_executable(desktop_win_test tests/desktop_win.cpp)
  target_link_libraries(desktop_win_test PRIVATE ole32 wtsapi32 winmm oleaut32)
  add_test(NAME desktop_win COMMAND desktop_win_test)
  add_executable(settings_win_test tests/settings_win.cpp)
  target_link_libraries(settings_win_test PRIVATE shell32 ole32 comdlg32 uuid winmm shcore)
  add_test(NAME settings_win COMMAND settings_win_test)
endif()

add_executable(turntable tools/turntable.cpp)
add_executable(model_test tests/model.cpp)
add_test(NAME model COMMAND model_test)
add_executable(pupil_test tests/pupil.cpp)
add_test(NAME pupil COMMAND pupil_test)
add_executable(posture_test tests/posture.cpp)
add_test(NAME posture COMMAND posture_test)
add_executable(skinning_test tests/skinning.cpp)
add_test(NAME skinning COMMAND skinning_test)
add_executable(ik_test tests/ik.cpp)
add_test(NAME ik COMMAND ik_test)
add_executable(gesture_probe tools/gesture_probe.cpp)
add_executable(gestures_test tests/gestures.cpp)
add_test(NAME gestures COMMAND gestures_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/hands.txt")
foreach(test autonomy behavior_pose idle interaction)
  add_executable(${test}_test tests/${test}.cpp)
  target_include_directories(${test}_test PRIVATE src)
  if(NOT test MATCHES "behavior_pose|interaction")
    add_test(NAME ${test} COMMAND ${test}_test)
  endif()
endforeach()
# The plain performance and both extremes of its variation.
foreach(style 0 1 2)
  add_test(NAME behavior_pose_${style} COMMAND behavior_pose_test ${style})
endforeach()
foreach(part 0 1 2 3 4)
  add_test(NAME interaction_${part} COMMAND interaction_test ${part})
endforeach()
# Four-beat walk, and limbs that meet: steering clear, soft contact and what is
# left on the skin.
foreach(test separation flesh gait clearance transitions)
  add_executable(${test}_test tests/${test}.cpp)
  if(NOT test MATCHES "clearance|transitions")
    add_test(NAME ${test} COMMAND ${test}_test)
  endif()
endforeach()
foreach(part 0 1 2 3)
  add_test(NAME clearance_${part} COMMAND clearance_test ${part} 4)
  add_test(NAME transitions_${part} COMMAND transitions_test ${part} 4)
endforeach()
# Synthetic packets exercise the probe without a camera, model files or Python packages.
find_package(Python3 3.8 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME vision_gestures COMMAND "${Python3_EXECUTABLE}" -B
           "${CMAKE_CURRENT_SOURCE_DIR}/tests/vision_gestures.py" "$<TARGET_FILE:gesture_probe>")
  find_program(PAW_NODE node)
  if(PAW_NODE)
    add_test(NAME vision_trials COMMAND "${Python3_EXECUTABLE}" -B
             "${CMAKE_CURRENT_SOURCE_DIR}/tests/vision_trials.py" "${PAW_NODE}")
  endif()
endif()
add_executable(handoff_test tests/handoff.cpp)
target_include_directories(handoff_test PRIVATE src)
add_test(NAME handoff COMMAND handoff_test schedule)
add_test(NAME handoff_journeys COMMAND handoff_test journeys)
add_test(NAME handoff_a COMMAND handoff_test geometry 0 4)
add_test(NAME handoff_b COMMAND handoff_test geometry 4 8)
add_test(NAME handoff_c COMMAND handoff_test geometry 8 11)
add_executable(visit_test tests/visit.cpp)
target_include_directories(visit_test PRIVATE src)
foreach(part 0 1 2 3)
  add_test(NAME visit_${part} COMMAND visit_test ${part})
endforeach()
add_executable(deck_test tests/deck.cpp)
target_include_directories(deck_test PRIVATE src)
add_test(NAME deck_modes COMMAND deck_test modes)
add_test(NAME deck_a COMMAND deck_test contacts 0 6)
add_test(NAME deck_b COMMAND deck_test contacts 6 11)
find_package(Threads REQUIRED)
add_executable(inspect tools/inspect.cpp)
target_link_libraries(inspect PRIVATE Threads::Threads)
add_executable(beat_test tests/beat.cpp)
target_include_directories(beat_test PRIVATE src)
target_link_libraries(beat_test PRIVATE Threads::Threads)
add_test(NAME beat COMMAND beat_test)
add_executable(workbench_test tests/workbench.cpp)
add_test(NAME workbench COMMAND workbench_test)
add_executable(desk_input_test tests/desk_input.cpp)
add_test(NAME desk_input COMMAND desk_input_test)
add_executable(text_test tests/text.cpp)
add_test(NAME text COMMAND text_test)
add_executable(board_test tests/board.cpp)
add_test(NAME board COMMAND board_test)
add_executable(desk_audio_test tests/desk_audio.cpp)
add_test(NAME desk_audio COMMAND desk_audio_test)
add_executable(desktop_session_test tests/desktop_session.cpp)
add_test(NAME desktop_session COMMAND desktop_session_test)
add_executable(baseline_test tests/baseline.cpp)
add_test(NAME baseline COMMAND baseline_test)

if(WIN32)
  # Embed the exact shader sources. No artwork or loose HLSL files to deploy.
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
               src/npr/fur.hlsl src/npr/hair.hlsl src/npr/markings.hlsl src/npr/coat.hlsl
               src/npr/turntable.hlsl)
  file(READ src/npr/fur.hlsl FUR)
  file(READ src/npr/hair.hlsl HAIR)
  file(READ src/npr/markings.hlsl MARKINGS)
  file(READ src/npr/coat.hlsl COAT)
  file(READ src/npr/turntable.hlsl TURNTABLE)
  configure_file(src/npr/shader.hpp.in npr_shader.hpp @ONLY)
  add_executable(npr_test tests/npr_win.cpp)
  add_executable(cats_win_test tests/cats_win.cpp)
  foreach(target PawCloser npr_test cats_win_test desktop_probe)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(${target} PRIVATE d3d11 d3dcompiler)
  endforeach()
  add_test(NAME npr COMMAND npr_test)
  add_test(NAME cats_win COMMAND cats_win_test)
endif()
