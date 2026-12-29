!searchreplace EXEFILE "${INPUT}" "/" "\"
!searchreplace SETUPFILE "${OUTPUT}" "/" "\"
Unicode true
ManifestDPIAware true
RequestExecutionLevel user
!include "MUI2.nsh"
!include "LogicLib.nsh"
!define ARP "Software\Microsoft\Windows\CurrentVersion\Uninstall\JITNotepad"
!define PRODUCT "JIT NOTEPAD"
Name "JIT NOTEPAD"
OutFile "${SETUPFILE}"
InstallDir "$LOCALAPPDATA\Programs\JIT NOTEPAD"
SetCompressor /SOLID lzma
VIProductVersion "1.0.0.0"
VIAddVersionKey "ProductName" "JIT NOTEPAD"
VIAddVersionKey "CompanyName" "JIT STUDIO"
VIAddVersionKey "LegalCopyright" "Copyright (c) 2026 JIT STUDIO"
VIAddVersionKey "FileDescription" "JIT NOTEPAD Setup"
VIAddVersionKey "FileVersion" "1.0.0"
!define MUI_ICON "assets\JITNotepad.ico"
!define MUI_UNICON "assets\JITNotepad.ico"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Korean"
LangString desktopLink ${LANG_ENGLISH} "Desktop shortcut"
LangString desktopLink ${LANG_KOREAN} "바탕 화면 바로 가기"
LangString types ${LANG_ENGLISH} "Add to Open with for .txt (does not change defaults)"
LangString types ${LANG_KOREAN} ".txt 연결 프로그램 목록에 추가 (기본 앱 유지)"
LangString failed ${LANG_ENGLISH} "Setup failed. Close JIT NOTEPAD and check the destination."
LangString failed ${LANG_KOREAN} "설치하지 못했습니다. JIT NOTEPAD를 닫고 설치 경로를 확인하세요."
LangString unfailed ${LANG_ENGLISH} "Close JIT NOTEPAD and retry uninstall."
LangString unfailed ${LANG_KOREAN} "JIT NOTEPAD를 닫고 다시 제거하세요."
Section "JIT NOTEPAD" app
 SectionIn RO
 SetShellVarContext current
 SetRegView 64
 SetOutPath "$INSTDIR"
 IfFileExists "$INSTDIR\installed.flag" known
 IfFileExists "$INSTDIR\JITNotepad.exe" error
 IfFileExists "$INSTDIR\Uninstall.exe" error
 known:
 ClearErrors
 File "/oname=JITNotepad.exe" "${EXEFILE}"
 IfErrors error
 FileOpen $0 "$INSTDIR\installed.flag" w
 FileWrite $0 "JIT NOTEPAD 1.0.0"
 FileClose $0
 WriteUninstaller "$INSTDIR\Uninstall.exe"
 IfErrors error
 WriteRegStr HKCU "${ARP}" "DisplayName" "JIT NOTEPAD"
 WriteRegStr HKCU "${ARP}" "DisplayVersion" "1.0.0"
 WriteRegStr HKCU "${ARP}" "Publisher" "JIT STUDIO"
 WriteRegStr HKCU "${ARP}" "InstallLocation" "$INSTDIR"
 WriteRegStr HKCU "${ARP}" "DisplayIcon" "$INSTDIR\JITNotepad.exe"
 WriteRegStr HKCU "${ARP}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
 WriteRegStr HKCU "${ARP}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
 WriteRegDWORD HKCU "${ARP}" "NoModify" 1
 WriteRegDWORD HKCU "${ARP}" "NoRepair" 1
 IfErrors error
 IfFileExists "$SMPROGRAMS\JIT NOTEPAD.lnk" done
 CreateShortcut "$SMPROGRAMS\JIT NOTEPAD.lnk" "$INSTDIR\JITNotepad.exe"
 IfErrors error
 WriteRegDWORD HKCU "${ARP}" "StartLink" 1
 Goto done
 error:
 MessageBox MB_OK|MB_ICONSTOP "$(failed)" /SD IDOK
 SetErrorLevel 1
 Abort
 done:
SectionEnd
Section "$(types)" reg
 ExecWait '"$INSTDIR\JITNotepad.exe" --register-txt' $0
 ${If} $0 != 0
  SetErrorLevel 1
  Abort
 ${EndIf}
SectionEnd
Section /o "$(desktopLink)" desk
 IfFileExists "$DESKTOP\JIT NOTEPAD.lnk" skip
 CreateShortcut "$DESKTOP\JIT NOTEPAD.lnk" "$INSTDIR\JITNotepad.exe"
 IfErrors skip
 WriteRegDWORD HKCU "${ARP}" "DesktopLink" 1
 skip:
SectionEnd
Section "Uninstall"
 SetShellVarContext current
 SetRegView 64
 ReadRegStr $0 HKCU "${ARP}" "InstallLocation"
 StrCmp $0 "$INSTDIR" 0 error
 IfFileExists "$INSTDIR\installed.flag" 0 error
 IfFileExists "$INSTDIR\JITNotepad.exe" 0 cleanup
 ExecWait '"$INSTDIR\JITNotepad.exe" --unregister' $0
 StrCmp $0 "0" 0 error
 ClearErrors
 Delete "$INSTDIR\JITNotepad.exe"
 IfErrors error
 cleanup:
 ReadRegDWORD $0 HKCU "${ARP}" "StartLink"
 StrCmp $0 1 0 +2
 Delete "$SMPROGRAMS\JIT NOTEPAD.lnk"
 ReadRegDWORD $0 HKCU "${ARP}" "DesktopLink"
 StrCmp $0 1 0 +2
 Delete "$DESKTOP\JIT NOTEPAD.lnk"
 DeleteRegKey HKCU "${ARP}"
 Delete "$INSTDIR\installed.flag"
 Delete "$INSTDIR\Uninstall.exe"
 RMDir "$INSTDIR"
 Goto done
 error:
 MessageBox MB_ICONSTOP|MB_OK "$(unfailed)" /SD IDOK
 SetErrorLevel 1
 Abort
 done:
SectionEnd

