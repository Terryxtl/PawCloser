; Built by the "installer" target, which passes VERSION, APP, PANEL, OUT and, with
; hand gestures, VISION.
; Per user: no administrator rights, nothing outside the user's own profile.
!ifndef PANEL
  !error "PANEL is missing. The app and its settings window ship together."
!endif
!if ! /FileExists "${PANEL}"
  !error "Put a ready-made PawCloserPanel.exe beside PawCloser.exe, or install Rust to build it."
!endif
Unicode true
SetCompressor /SOLID lzma
ManifestDPIAware true
RequestExecutionLevel user
Name "PawCloser"
BrandingText "PawCloser ${VERSION}"
OutFile "${OUT}"
InstallDir "$LOCALAPPDATA\Programs\PawCloser"
!define ENTRY "Software\Microsoft\Windows\CurrentVersion\Uninstall\PawCloser"
!define WINDOWS "Software\Microsoft\Windows\CurrentVersion"
InstallDirRegKey HKCU "${ENTRY}" "InstallLocation"
VIProductVersion "${VERSION}.0"
VIAddVersionKey /LANG=0 "ProductName" "PawCloser"
VIAddVersionKey /LANG=0 "FileDescription" "PawCloser Setup"
VIAddVersionKey /LANG=0 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=0 "ProductVersion" "${VERSION}"
VIAddVersionKey /LANG=0 "LegalCopyright" ""

!include MUI2.nsh
!include LogicLib.nsh
!include WinVer.nsh
!include x64.nsh
!include WinMessages.nsh

!define MUI_ABORTWARNING
!define MUI_WELCOMEFINISHPAGE_BITMAP "${__FILEDIR__}\side.bmp"
!define MUI_PAGE_CUSTOMFUNCTION_PRE firstTimeOnly
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\PawCloser.exe"
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

; The nine languages of the app. The first is the fallback.
!macro Speak language running stuck system settings
  !insertmacro MUI_LANGUAGE "${language}"
  LangString Running 0 "${running}"
  LangString Stuck 0 "${stuck}"
  LangString System 0 "${system}"
  LangString Settings 0 "${settings}"
!macroend
!insertmacro Speak "English" "PawCloser is running and will be closed." "PawCloser could not be closed. Quit it from the tray icon, then retry." "PawCloser needs 64-bit Windows 10 or later." "Delete your PawCloser settings too?"
!insertmacro Speak "SimpChinese" "PawCloser 正在运行，继续将关闭它。" "无法关闭 PawCloser。请从托盘图标退出后重试。" "PawCloser 需要 64 位 Windows 10 或更高版本。" "是否同时删除 PawCloser 的设置？"
!insertmacro Speak "TradChinese" "PawCloser 正在執行，繼續將關閉它。" "無法關閉 PawCloser。請從系統匣圖示結束後重試。" "PawCloser 需要 64 位元 Windows 10 或更新版本。" "是否同時刪除 PawCloser 的設定？"
!insertmacro Speak "Japanese" "PawCloser は実行中です。続行すると終了します。" "PawCloser を終了できません。トレイアイコンから終了して再試行してください。" "PawCloser には 64 ビット版 Windows 10 以降が必要です。" "PawCloser の設定も削除しますか？"
!insertmacro Speak "Korean" "PawCloser가 실행 중입니다. 계속하면 종료됩니다." "PawCloser를 종료할 수 없습니다. 트레이 아이콘에서 종료한 뒤 다시 시도하세요." "PawCloser에는 64비트 Windows 10 이상이 필요합니다." "PawCloser 설정도 삭제할까요?"
!insertmacro Speak "French" "PawCloser est en cours d’exécution et va être fermé." "Impossible de fermer PawCloser. Quittez-le depuis la zone de notification, puis réessayez." "PawCloser nécessite Windows 10 64 bits ou version ultérieure." "Supprimer aussi vos réglages PawCloser ?"
!insertmacro Speak "German" "PawCloser läuft und wird geschlossen." "PawCloser ließ sich nicht schließen. Beenden Sie es über das Symbol im Infobereich und versuchen Sie es erneut." "PawCloser benötigt Windows 10 (64 Bit) oder neuer." "Auch Ihre PawCloser-Einstellungen löschen?"
!insertmacro Speak "SpanishInternational" "PawCloser está abierto y se cerrará." "No se pudo cerrar PawCloser. Ciérrelo desde el icono de la bandeja y vuelva a intentarlo." "PawCloser necesita Windows 10 de 64 bits o posterior." "¿Eliminar también los ajustes de PawCloser?"
!insertmacro Speak "PortugueseBR" "O PawCloser está aberto e será fechado." "Não foi possível fechar o PawCloser. Saia pelo ícone da bandeja e tente novamente." "O PawCloser requer Windows 10 de 64 bits ou posterior." "Excluir também as configurações do PawCloser?"

; NSIS picks bitmap fonts for these.
SetFont /LANG=${LANG_SIMPCHINESE} "Microsoft YaHei UI" 9
SetFont /LANG=${LANG_TRADCHINESE} "Microsoft JhengHei UI" 9
SetFont /LANG=${LANG_JAPANESE} "Yu Gothic UI" 9
SetFont /LANG=${LANG_KOREAN} "Malgun Gothic" 9

; A running program cannot be opened for writing.
!macro CheckFree file
  ${If} ${FileExists} "$INSTDIR\${file}"
    ClearErrors
    FileOpen $0 "$INSTDIR\${file}" a
    ${If} ${Errors}
      StrCpy $6 1
    ${Else}
      FileClose $0
    ${EndIf}
  ${EndIf}
!macroend

; Close the installed copy only. Other copies share its window class.
!macro Quit un
Function ${un}closeCopy
  StrCpy $1 0
  ${Do}
    FindWindow $1 "PawCloser" "" 0 $1
    ${If} $1 == 0
      ${Break}
    ${EndIf}
    System::Call 'user32::GetWindowThreadProcessId(p r1, *i .r2)'
    System::Call 'kernel32::OpenProcess(i 0x1000, i 0, i r2) p .r3'
    ${If} $3 <> 0
      StrCpy $4 ""
      System::Call 'kernel32::QueryFullProcessImageNameW(p r3, i 0, w .r4, *i ${NSIS_MAX_STRLEN})'
      System::Call 'kernel32::CloseHandle(p r3)'
      ${If} $4 == "$INSTDIR\PawCloser.exe"
        System::Call 'user32::PostMessageW(p r1, i ${WM_CLOSE}, p 0, p 0)'
      ${EndIf}
    ${EndIf}
  ${Loop}
FunctionEnd
Function ${un}quit
  StrCpy $5 0 ; attempts
  ${Do}
    StrCpy $6 0 ; in use
    !insertmacro CheckFree "PawCloser.exe"
    !insertmacro CheckFree "PawCloserPanel.exe"
    !insertmacro CheckFree "vision\vision_worker.exe"
    ${If} $6 = 0
      Return
    ${EndIf}
    ${If} $5 = 0
      MessageBox MB_OKCANCEL|MB_ICONINFORMATION "$(Running)" /SD IDOK IDOK +2
      Quit
    ${ElseIf} $5 = 20
      MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "$(Stuck)" /SD IDCANCEL IDRETRY +3
      SetErrorLevel 2
      Quit
      StrCpy $5 0
    ${EndIf}
    Call ${un}closeCopy
    IntOp $5 $5 + 1
    Sleep 250
  ${Loop}
FunctionEnd
!macroend
!insertmacro Quit ""
!insertmacro Quit "un."

Function .onInit
  ${IfNot} ${RunningX64}
  ${OrIfNot} ${AtLeastWin10}
    MessageBox MB_OK|MB_ICONSTOP "$(System)" /SD IDOK
    SetErrorLevel 2
    Quit
  ${EndIf}
FunctionEnd
; An upgrade stays where it is.
Function firstTimeOnly
  ReadRegStr $0 HKCU "${ENTRY}" "InstallLocation"
  ${If} $0 != ""
    Abort
  ${EndIf}
FunctionEnd

Section
  Call quit
  SetOutPath "$INSTDIR"
  File "/oname=PawCloser.exe" "${APP}"
  File "/oname=PawCloserPanel.exe" "${PANEL}"
!ifdef VISION
  SetOutPath "$INSTDIR\vision"
  File "${VISION}\vision_worker.exe"
  File "${VISION}\onnxruntime.dll"
  File "${VISION}\palm_detection_mediapipe_2023feb.onnx"
  File "${VISION}\handpose_estimation_mediapipe_2023feb.onnx"
  File "${VISION}\msvcp140.dll"
  File "${VISION}\msvcp140_1.dll"
  File "${VISION}\vcruntime140.dll"
  File "${VISION}\vcruntime140_1.dll"
  File "${VISION}\vision-models.txt"
  File "${VISION}\onnxruntime.txt"
  File "${VISION}\onnxruntime-notices.txt"
  SetOutPath "$INSTDIR"
!endif
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateShortcut "$SMPROGRAMS\PawCloser.lnk" "$INSTDIR\PawCloser.exe"
  WriteRegStr HKCU "${ENTRY}" "DisplayName" "PawCloser"
  WriteRegStr HKCU "${ENTRY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${ENTRY}" "Publisher" "PawCloser"
  WriteRegStr HKCU "${ENTRY}" "DisplayIcon" "$INSTDIR\PawCloser.exe"
  WriteRegStr HKCU "${ENTRY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${ENTRY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKCU "${ENTRY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegDWORD HKCU "${ENTRY}" "NoModify" 1
  WriteRegDWORD HKCU "${ENTRY}" "NoRepair" 1
  SectionGetSize 0 $0
  WriteRegDWORD HKCU "${ENTRY}" "EstimatedSize" $0
SectionEnd

; Remove what was installed, by name. The folder may hold a Python vision pack
; or files that were there before.
Section "Uninstall"
  Call un.quit
  Delete "$INSTDIR\PawCloser.exe"
  Delete "$INSTDIR\PawCloserPanel.exe"
  Delete "$INSTDIR\Uninstall.exe"
  Delete "$INSTDIR\vision\vision_worker.exe"
  Delete "$INSTDIR\vision\onnxruntime.dll"
  Delete "$INSTDIR\vision\palm_detection_mediapipe_2023feb.onnx"
  Delete "$INSTDIR\vision\handpose_estimation_mediapipe_2023feb.onnx"
  Delete "$INSTDIR\vision\msvcp140.dll"
  Delete "$INSTDIR\vision\msvcp140_1.dll"
  Delete "$INSTDIR\vision\vcruntime140.dll"
  Delete "$INSTDIR\vision\vcruntime140_1.dll"
  Delete "$INSTDIR\vision\vision-models.txt"
  Delete "$INSTDIR\vision\onnxruntime.txt"
  Delete "$INSTDIR\vision\onnxruntime-notices.txt"
  RMDir "$INSTDIR\vision"
  RMDir "$INSTDIR"
  Delete "$SMPROGRAMS\PawCloser.lnk"
  ReadRegStr $0 HKCU "${WINDOWS}\Run" "PawCloser"
  ${If} $0 == '"$INSTDIR\PawCloser.exe"'
    DeleteRegValue HKCU "${WINDOWS}\Run" "PawCloser"
    DeleteRegValue HKCU "${WINDOWS}\Explorer\StartupApproved\Run" "PawCloser"
  ${EndIf}
  DeleteRegKey HKCU "${ENTRY}"
  ${If} ${FileExists} "$LOCALAPPDATA\PawCloser\settings.toml"
    MessageBox MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2 "$(Settings)" /SD IDNO IDNO +3
    Delete "$LOCALAPPDATA\PawCloser\settings.toml"
    RMDir "$LOCALAPPDATA\PawCloser"
  ${EndIf}
SectionEnd
