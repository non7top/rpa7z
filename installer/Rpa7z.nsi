; Rpa7z.nsi -- installer for the Rpa7z 7-Zip plugin.
;
; Finds a 64-bit 7-Zip install via its own registry key, copies Rpa7z.dll
; into its Formats\ subfolder, and registers a per-user .rpa file
; association pointing at 7zFM.exe. Requires admin elevation (Program
; Files is not otherwise writable); the file association itself is HKCU
; and would work without elevation, but the DLL placement doesn't.
;
; Built with: makensis -DVERSION=1.0.0 installer/Rpa7z.nsi
; (docker/build.sh passes VERSION automatically; see there for defaults)

!include "MUI2.nsh"

!ifndef VERSION
  !define VERSION "0.0.0-dev"
!endif

!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Rpa7z"
!define ASSOC_PROGID "Rpa7z.Archive"

Name "Rpa7z ${VERSION}"
OutFile "Rpa7zSetup.exe"
Unicode True
RequestExecutionLevel admin
InstallDir "" ; unused -- the real "install dir" is wherever 7-Zip already lives

!define MUI_ABORTWARNING

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "..\LICENSE"
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

Var SevenZipPath

Function .onInit
  SetRegView 64
  ReadRegStr $SevenZipPath HKLM "SOFTWARE\7-Zip" "Path"
  StrCmp $SevenZipPath "" 0 +3
    MessageBox MB_OK|MB_ICONSTOP "7-Zip (64-bit) was not found (no SOFTWARE\7-Zip registry key). Install 7-Zip from 7-zip.org first, then run this installer again."
    Abort
FunctionEnd

Function un.onInit
  SetRegView 64
FunctionEnd

Section "Rpa7z plugin" SecMain
  SetOutPath "$SevenZipPath\Formats"
  File "..\build-win\Rpa7z.dll"
  WriteUninstaller "$SevenZipPath\Formats\Rpa7zUninstall.exe"

  WriteRegStr HKCU "Software\Classes\.rpa" "" "${ASSOC_PROGID}"
  WriteRegStr HKCU "Software\Classes\${ASSOC_PROGID}" "" "Ren'Py RPA Archive"
  WriteRegStr HKCU "Software\Classes\${ASSOC_PROGID}\DefaultIcon" "" '"$SevenZipPath\7zFM.exe",0'
  WriteRegStr HKCU "Software\Classes\${ASSOC_PROGID}\shell\open\command" "" '"$SevenZipPath\7zFM.exe" "%1"'
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, i 0, i 0)'

  WriteRegStr HKLM "${UNINST_KEY}" "DisplayName" "Rpa7z (Ren'Py .rpa plugin for 7-Zip)"
  WriteRegStr HKLM "${UNINST_KEY}" "UninstallString" '"$SevenZipPath\Formats\Rpa7zUninstall.exe"'
  WriteRegStr HKLM "${UNINST_KEY}" "Publisher" "Vladimir Berezhnoy"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoRepair" 1
SectionEnd

Section "Uninstall"
  ReadRegStr $SevenZipPath HKLM "SOFTWARE\7-Zip" "Path"

  Delete "$SevenZipPath\Formats\Rpa7z.dll"

  ; Only remove the .rpa association if it's still ours -- don't clobber
  ; something the user pointed elsewhere after installing this.
  ReadRegStr $0 HKCU "Software\Classes\.rpa" ""
  StrCmp $0 "${ASSOC_PROGID}" 0 +2
    DeleteRegKey HKCU "Software\Classes\.rpa"
  DeleteRegKey HKCU "Software\Classes\${ASSOC_PROGID}"
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, i 0, i 0)'

  DeleteRegKey HKLM "${UNINST_KEY}"

  Delete "$SevenZipPath\Formats\Rpa7zUninstall.exe"
SectionEnd
