@echo off
cd /d "%~dp0.."
if not exist build\vision\Scripts\python.exe (
  echo Install the local vision package first. See docs\VISION.md
  pause
  exit /b 1
)
cmake --build build --target gesture_probe --config Release || (pause & exit /b 1)
build\vision\Scripts\python.exe -B tools\vision_debug.py %*
if errorlevel 1 pause
