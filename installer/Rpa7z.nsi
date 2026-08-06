; Rpa7z.nsi -- installer for the Rpa7z 7-Zip plugin.
;
; Finds a 64-bit 7-Zip install via its own registry key and copies
; Rpa7z.dll into its Formats\ subfolder -- and *only* that file goes into
; Formats\. 7-Zip's own CCodecs::LoadDllsFromFolder() (in
; CPP/7zip/UI/Common/LoadCodecs.cpp) enumerates every file in that
; directory and unconditionally attempts to LoadLibrary() it, with no
; extension filter at all -- so anything else placed there (an earlier
; version of this installer put the uninstaller there) gets treated as a
; broken codec and can throw a "Codec load error" at 7-Zip on every single
; archive operation, not just .rpa ones. Everything that isn't the plugin
; DLL itself -- the uninstaller, uninstall registry bookkeeping -- lives in
; its own dedicated $INSTDIR instead.
;
; Built with: makensis -DVERSION=1.0.0 installer/Rpa7z.nsi
; (docker/build.sh passes VERSION automatically; see there for defaults)

!include "MUI2.nsh"

!ifndef VERSION
  !define VERSION "0.0.0-dev"
!endif
; VIProductVersion requires a strict X.X.X.X numeric quad -- unlike VERSION
; above, which is a free-form display string (e.g. from `git describe`).
; docker/build.sh derives and passes this separately.
!ifndef VERSION_NUMERIC
  !define VERSION_NUMERIC "0.0.0.0"
!endif

!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Rpa7z"
!define ASSOC_PROGID "Rpa7z.Archive"

Name "Rpa7z ${VERSION}"
; Versioned so multiple downloads don't collide/overwrite each other.
; The plugin DLL itself keeps a fixed name (see SecMain) -- 7-Zip's
; Formats\ folder convention doesn't care about the installer's name.
OutFile "Rpa7zSetup-${VERSION}.exe"
VIProductVersion "${VERSION_NUMERIC}"
VIAddVersionKey "ProductName" "Rpa7z"
VIAddVersionKey "FileDescription" "Rpa7z installer -- Ren'Py .rpa plugin for 7-Zip"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "Copyright (c) 2026 Vladimir Berezhnoy"
Unicode True
RequestExecutionLevel admin
InstallDir "$PROGRAMFILES64\Rpa7z"

!define MUI_ABORTWARNING
!define MUI_ICON "..\assets\rpa7z.ico"
!define MUI_UNICON "..\assets\rpa7z.ico"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "..\LICENSE"
!insertmacro MUI_PAGE_COMPONENTS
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
  SectionIn RO ; required -- this is the actual plugin, everything else is bookkeeping/UX

  SetOutPath "$SevenZipPath\Formats"
  File "..\build-win\Rpa7z.dll"

  SetOutPath "$INSTDIR"
  WriteUninstaller "$INSTDIR\Rpa7zUninstall.exe"

  WriteRegStr HKLM "${UNINST_KEY}" "DisplayName" "Rpa7z (Ren'Py .rpa plugin for 7-Zip)"
  WriteRegStr HKLM "${UNINST_KEY}" "UninstallString" '"$INSTDIR\Rpa7zUninstall.exe"'
  WriteRegStr HKLM "${UNINST_KEY}" "Publisher" "Vladimir Berezhnoy"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoRepair" 1
SectionEnd

Section "Associate .rpa files with 7-Zip" SecAssoc
  WriteRegStr HKCU "Software\Classes\.rpa" "" "${ASSOC_PROGID}"
  WriteRegStr HKCU "Software\Classes\${ASSOC_PROGID}" "" "Ren'Py RPA Archive"
  WriteRegStr HKCU "Software\Classes\${ASSOC_PROGID}\DefaultIcon" "" '"$SevenZipPath\Formats\Rpa7z.dll",0'
  WriteRegStr HKCU "Software\Classes\${ASSOC_PROGID}\shell\open\command" "" '"$SevenZipPath\7zFM.exe" "%1"'
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, i 0, i 0)'
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecMain} "The 7-Zip format plugin itself. Required."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecAssoc} "Makes double-clicking a .rpa file open it in 7-Zip's file manager. Optional -- without this you can still open .rpa archives via 7-Zip's right-click menu or command line."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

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

  Delete "$INSTDIR\Rpa7zUninstall.exe"
  RMDir "$INSTDIR"
SectionEnd
