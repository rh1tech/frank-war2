; FRANK War2 — Warcraft II, reimplemented: RP2350 boards, macOS, Windows
; https://github.com/rh1tech/frank-war2
;
; Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>, https://rh1.tech
; SPDX-License-Identifier: GPL-3.0-or-later
;
; The Windows installer (NSIS 3): both programs into Program Files, Start
; menu and desktop shortcuts, an entry in Apps & features, an uninstaller
; that keeps the player's game files and saved games.
; desktop/build_win.sh runs it:
;   makensis -DVERSION=1.00 -DMAJOR=1 -DMINOR=0 -DSRC=<the programs> -DROOT=<the repo> -DOUT=<setup.exe> installer.nsi

Unicode true
ManifestDPIAware true
SetCompressor /SOLID lzma

!include "MUI2.nsh"
!include "x64.nsh"

!define APP "FRANK War2"
!define PUBLISHER "Mikhail Matveev (rh1.tech)"
!define URL "https://github.com/rh1tech/frank-war2"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\FRANK War2"

Name "${APP} ${VERSION}"
OutFile "${OUT}"
InstallDir "$PROGRAMFILES64\${APP}"
InstallDirRegKey HKLM "${UNINST_KEY}" "InstallLocation"
RequestExecutionLevel admin
BrandingText "${APP} ${VERSION} - ${URL}"

VIProductVersion "${MAJOR}.${MINOR}.0.0"
VIAddVersionKey "ProductName" "${APP}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "FileDescription" "${APP} ${VERSION} Setup"
VIAddVersionKey "CompanyName" "rh1.tech"
VIAddVersionKey "LegalCopyright" "(c) 2026 Mikhail Matveev, GPL-3.0. No game data is included."

!define MUI_ICON "${ROOT}\desktop\win\frank-war2.ico"
!define MUI_UNICON "${ROOT}\desktop\win\frank-war2.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "${ROOT}\desktop\win\installer-side.bmp"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "${ROOT}\desktop\win\installer-side.bmp"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_RIGHT
!define MUI_HEADERIMAGE_BITMAP "${ROOT}\desktop\win\installer-head.bmp"
!define MUI_ABORTWARNING

!define MUI_WELCOMEPAGE_TITLE "${APP} ${VERSION}"
!define MUI_WELCOMEPAGE_TEXT "Warcraft II in two editions, played from your own discs:$\r$\n$\r$\n\
  FRANK War2 PSX: the 1997 PlayStation game. It needs your PlayStation disc, WarCraft II: The Dark Saga (USA).$\r$\n$\r$\n\
  FRANK War2 PC: the DOS game's look. It needs the same PlayStation disc and your Warcraft II PC CD.$\r$\n$\r$\n\
  No game data is included. At the first start, drag your disc images onto the window.$\r$\n$\r$\n\
  An unofficial fan project, not affiliated with Blizzard Entertainment."
!insertmacro MUI_PAGE_WELCOME
!define MUI_LICENSEPAGE_TEXT_TOP "FRANK War2 is free software under the GNU General Public License 3.0."
!insertmacro MUI_PAGE_LICENSE "${ROOT}\LICENSE"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\FRANK War2 PC.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Start FRANK War2 PC"
!define MUI_FINISHPAGE_RUN_NOTCHECKED
!define MUI_FINISHPAGE_LINK "How to install and play: the project's page"
!define MUI_FINISHPAGE_LINK_LOCATION "${URL}/blob/main/INSTALL.md#8-on-windows"
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

Function .onInit
    ${IfNot} ${RunningX64}
        MessageBox MB_ICONSTOP "${APP} needs 64-bit Windows."
        Abort
    ${EndIf}
    SetRegView 64
FunctionEnd

Section "-Common"
    SetOutPath "$INSTDIR"
    File "${SRC}\Read Me.txt"
    File "/oname=LICENSE.txt" "${ROOT}\LICENSE"
    WriteUninstaller "$INSTDIR\Uninstall.exe"
    CreateDirectory "$SMPROGRAMS\${APP}"
    ; the game's folder: the imported files and the saved games (made by the programs)
    CreateDirectory "$APPDATA\rh1tech\${APP}"
    CreateShortcut "$SMPROGRAMS\${APP}\Game Folder (files and saves).lnk" "$APPDATA\rh1tech\${APP}"
    CreateShortcut "$SMPROGRAMS\${APP}\Uninstall ${APP}.lnk" "$INSTDIR\Uninstall.exe"
    WriteRegStr HKLM "${UNINST_KEY}" "DisplayName" "${APP}"
    WriteRegStr HKLM "${UNINST_KEY}" "DisplayVersion" "${VERSION}"
    WriteRegStr HKLM "${UNINST_KEY}" "Publisher" "${PUBLISHER}"
    WriteRegStr HKLM "${UNINST_KEY}" "URLInfoAbout" "${URL}"
    WriteRegStr HKLM "${UNINST_KEY}" "HelpLink" "${URL}/blob/main/INSTALL.md"
    WriteRegStr HKLM "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKLM "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\FRANK War2 PC.exe,0"
    WriteRegStr HKLM "${UNINST_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
    WriteRegStr HKLM "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
    WriteRegDWORD HKLM "${UNINST_KEY}" "NoModify" 1
    WriteRegDWORD HKLM "${UNINST_KEY}" "NoRepair" 1
    WriteRegDWORD HKLM "${UNINST_KEY}" "EstimatedSize" 7000
SectionEnd

Section "FRANK War2 PSX (the PlayStation game)" SecPSX
    SetOutPath "$INSTDIR"
    File "${SRC}\FRANK War2 PSX.exe"
    CreateShortcut "$SMPROGRAMS\${APP}\FRANK War2 PSX.lnk" "$INSTDIR\FRANK War2 PSX.exe"
SectionEnd

Section "FRANK War2 PC (the DOS game's look)" SecPC
    SetOutPath "$INSTDIR"
    File "${SRC}\FRANK War2 PC.exe"
    CreateShortcut "$SMPROGRAMS\${APP}\FRANK War2 PC.lnk" "$INSTDIR\FRANK War2 PC.exe"
SectionEnd

Section "Desktop shortcuts" SecDesktop
    IfFileExists "$INSTDIR\FRANK War2 PSX.exe" 0 +2
        CreateShortcut "$DESKTOP\FRANK War2 PSX.lnk" "$INSTDIR\FRANK War2 PSX.exe"
    IfFileExists "$INSTDIR\FRANK War2 PC.exe" 0 +2
        CreateShortcut "$DESKTOP\FRANK War2 PC.lnk" "$INSTDIR\FRANK War2 PC.exe"
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
    !insertmacro MUI_DESCRIPTION_TEXT ${SecPSX} "Warcraft II: The Dark Saga as the PlayStation game plays and looks. Needs your PlayStation disc."
    !insertmacro MUI_DESCRIPTION_TEXT ${SecPC} "The same game with the DOS version's look at 640x480. Needs the PlayStation disc and your Warcraft II PC CD."
    !insertmacro MUI_DESCRIPTION_TEXT ${SecDesktop} "Shortcuts on the desktop."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Function un.onInit
    SetRegView 64
FunctionEnd

Section "Uninstall"
    Delete "$INSTDIR\FRANK War2 PSX.exe"
    Delete "$INSTDIR\FRANK War2 PC.exe"
    Delete "$INSTDIR\Read Me.txt"
    Delete "$INSTDIR\LICENSE.txt"
    Delete "$INSTDIR\Uninstall.exe"
    RMDir "$INSTDIR"
    Delete "$DESKTOP\FRANK War2 PSX.lnk"
    Delete "$DESKTOP\FRANK War2 PC.lnk"
    RMDir /r "$SMPROGRAMS\${APP}"
    DeleteRegKey HKLM "${UNINST_KEY}"
    ; the imported game files and the saved games stay
    DetailPrint "Your game files and saved games stay in $APPDATA\rh1tech\${APP}."
SectionEnd
