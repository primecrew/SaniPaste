; SaniPaste Windows installer (NSIS 3, cross-built on Linux with makensis).
; Same shape as the Organimizer and Encode FFS installers.
; Identity values come from scripts/build-release.sh (-D...).
;
; - Per-user install by default (no administrator rights): %LOCALAPPDATA%\Programs\SaniPaste
; - Optional "for everyone" (Program Files; asks for administrator rights)
; - Start Menu shortcut under PrimeCrew Software\SaniPaste (default on)
; - Desktop shortcut optional, off unless chosen (or /DESKTOP, or already present on upgrade)
; - Listed in Add/Remove Programs (HKCU or HKLM ...\Uninstall\SaniPaste)
; - A later setup finds that entry and upgrades in place (same folder and mode)
; - No splash screen
; - sanipaste.ini stays next to the exe. Setup does not write an ".installed" marker
;   and does not send settings to %APPDATA%. The per-user folder is writable.
; - Uninstall removes the program, the guide, LICENSE, COPYRIGHT, and the shortcuts. sanipaste.ini is kept.
;   The PrimeCrew Software Start Menu folder is removed only when it is empty.
; Silent: setup.exe /S [/ALLUSERS] [/DESKTOP] [/D=path]   uninstall.exe /S [/ALLUSERS]

Unicode true
Target amd64-unicode
!ifndef APP_NAME
  !error "Build with scripts/build-release.sh"
!endif
!ifndef PUBLISHER
  !error "Build with scripts/build-release.sh (PUBLISHER is required)"
!endif
!ifndef DOCS_DIR
  !error "DOCS_DIR (docs\, with index.html) is required"
!endif

; The guide's own files only. sanipaste.ini is not in docs\ and is never deleted here.
!macro RemoveGuide
  Delete "$INSTDIR\docs\images\*.png"
  RMDir "$INSTDIR\docs\images"
  Delete "$INSTDIR\docs\*.html"
  RMDir "$INSTDIR\docs"
!macroend

!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"
!include "nsDialogs.nsh"
!include "x64.nsh"
!include "Sections.nsh"

Name "${APP_NAME}"
OutFile "${OUTFILE}"
RequestExecutionLevel user
SetCompressor /SOLID lzma
BrandingText "${PUBLISHER}"
ShowInstDetails show
ShowUninstDetails show

VIProductVersion "${VERSION4}"
VIAddVersionKey "ProductName" "${APP_NAME}"
VIAddVersionKey "CompanyName" "${PUBLISHER}"
VIAddVersionKey "FileDescription" "${APP_NAME} setup"
VIAddVersionKey "FileVersion" "${APP_VERSION}"
VIAddVersionKey "ProductVersion" "${APP_VERSION}"
VIAddVersionKey "LegalCopyright" "Copyright (C) 2026 ${PUBLISHER}"
VIAddVersionKey "OriginalFilename" "${APP_NAME}-setup.exe"

!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\${APP_ID}"

Var AllUsers
Var RadioMe
Var RadioAll
Var WantDesktop
Var Upgrade
Var InstalledVersion
Var WelcomeMsg
Var WelcomeTitle
Var FinishTitle
Var FinishMsg
Var Banner
Var PathLabel
Var BannerFont

!define MUI_ICON "${ICON}"
!define MUI_UNICON "${ICON}"
!define MUI_ABORTWARNING
!define MUI_COMPONENTSPAGE_SMALLDESC
!define ABOUT_TEXT "${APP_NAME} checks clipboard text when you ask, from the notification area. It can put a cleaned copy back. It does not watch the clipboard, and sanipaste.ini stays next to the program."
!define MUI_WELCOMEPAGE_TITLE "$WelcomeTitle"
!define MUI_WELCOMEPAGE_TITLE_3LINES
!define MUI_WELCOMEPAGE_TEXT "$WelcomeMsg"
!define MUI_FINISHPAGE_TITLE "$FinishTitle"
!define MUI_FINISHPAGE_TEXT "$FinishMsg"
!define MUI_FINISHPAGE_RUN "$INSTDIR\${APP_EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "Start ${APP_NAME} now"

!insertmacro MUI_PAGE_WELCOME
Page custom InstallModePage InstallModeLeave
!define MUI_PAGE_HEADER_TEXT "New installation"
!define MUI_PAGE_HEADER_SUBTEXT "Choose where to install ${APP_NAME} v${APP_VERSION}."
!define MUI_DIRECTORYPAGE_TEXT_TOP "Setup will install ${APP_NAME} in the folder below. To use another folder, click Browse. sanipaste.ini is created next to the program, so choose a folder you can write to."
!define MUI_DIRECTORYPAGE_TEXT_DESTINATION "Install to:"
!define MUI_PAGE_CUSTOMFUNCTION_PRE DirectoryPagePre
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_COMPONENTS
Page custom ReadyPage
!insertmacro MUI_PAGE_INSTFILES
!define MUI_PAGE_CUSTOMFUNCTION_PRE FinishPre
!insertmacro MUI_PAGE_FINISH

!define MUI_UNCONFIRMPAGE_TEXT_TOP "${APP_NAME} will be removed from the folder below. sanipaste.ini in that folder is kept."
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

Function TrimDir
  Push $1
  Push $2
  StrLen $1 $0
  ${If} $1 > 0
    IntOp $1 $1 - 1
    StrCpy $2 $0 1 $1
    ${If} $2 == "\"
      StrCpy $0 $0 $1
    ${EndIf}
  ${EndIf}
  Pop $2
  Pop $1
FunctionEnd

Function DetectExistingInstall
  ${If} $AllUsers != 1
    ClearErrors
    ReadRegStr $0 HKCU "${UNINST_KEY}" "InstallLocation"
    ${If} $0 != ""
      Call TrimDir
      ${If} ${FileExists} "$0\${APP_EXE}"
        ReadRegStr $1 HKCU "${UNINST_KEY}" "DisplayVersion"
        StrCpy $INSTDIR $0
        StrCpy $InstalledVersion $1
        StrCpy $AllUsers 0
        StrCpy $Upgrade 1
        Return
      ${EndIf}
    ${EndIf}
  ${EndIf}
  ClearErrors
  ReadRegStr $0 HKLM "${UNINST_KEY}" "InstallLocation"
  ${If} $0 != ""
    Call TrimDir
    ${If} ${FileExists} "$0\${APP_EXE}"
      ReadRegStr $1 HKLM "${UNINST_KEY}" "DisplayVersion"
      StrCpy $INSTDIR $0
      StrCpy $InstalledVersion $1
      StrCpy $AllUsers 1
      StrCpy $Upgrade 1
      Return
    ${EndIf}
  ${EndIf}
FunctionEnd

Function SetModeTexts
  ${If} $Upgrade == 1
    ${If} $InstalledVersion == ""
      StrCpy $Banner "Updating existing installation: ${APP_NAME} (version unknown) → v${APP_VERSION}"
    ${Else}
      StrCpy $Banner "Updating existing installation: ${APP_NAME} v$InstalledVersion → v${APP_VERSION}"
    ${EndIf}
    StrCpy $PathLabel "Installed in:"
    StrCpy $WelcomeTitle "$Banner"
    ${If} $AllUsers == 1
      StrCpy $1 "for everyone on this PC"
    ${Else}
      StrCpy $1 "just for you"
    ${EndIf}
    StrCpy $WelcomeMsg "$PathLabel$\r$\n$INSTDIR$\r$\n$\r$\nThe update stays in this folder ($1). sanipaste.ini next to the program is kept.$\r$\n$\r$\n${ABOUT_TEXT}"
  ${Else}
    StrCpy $Banner "New installation"
    StrCpy $PathLabel "Install to:"
    StrCpy $WelcomeTitle "New installation"
    StrCpy $WelcomeMsg "This installs ${APP_NAME} v${APP_VERSION} by ${PUBLISHER}.$\r$\n$\r$\n${ABOUT_TEXT}$\r$\n$\r$\nYou can choose who gets it and where it goes on the next pages. The recommended folder is writable, and sanipaste.ini stays next to the program."
  ${EndIf}
FunctionEnd

Function DirectoryPagePre
  ${If} $Upgrade == 1
    Abort
  ${EndIf}
FunctionEnd

Function ExeIsInUse
  FindWindow $0 "SaniPasteTray" "${APP_NAME}"
  ${If} $0 != 0
    Push 1
    Return
  ${EndIf}
  ${IfNot} ${FileExists} "$INSTDIR\${APP_EXE}"
    Push 0
    Return
  ${EndIf}
  System::Call 'kernel32::CreateFileW(w "$INSTDIR\${APP_EXE}", i 0x80000000, i 0, p 0, i 3, i 0, p 0) p .r0'
  StrCmp $0 "-1" ExeIsInUse_Yes
  StrCmp $0 "0xFFFFFFFF" ExeIsInUse_Yes
  StrCmp $0 "0xFFFFFFFFFFFFFFFF" ExeIsInUse_Yes
  System::Call 'kernel32::CloseHandle(p r0)'
  Push 0
  Return
  ExeIsInUse_Yes:
  Push 1
FunctionEnd

Function CheckAppNotRunning
  CheckAppNotRunning_Retry:
  Call ExeIsInUse
  Pop $0
  ${If} $0 == 0
    Return
  ${EndIf}
  ${If} ${Silent}
    SetErrorLevel 1618
    Abort "${APP_NAME} is running. Close it and run setup again."
  ${EndIf}
  MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "${APP_NAME} is running.$\r$\n$\r$\nPlease close it and click Retry to continue, or Cancel to stop setup." IDRETRY CheckAppNotRunning_Retry
  Abort
FunctionEnd

!macro SetMode
  ${If} $AllUsers == 1
    SetShellVarContext all
  ${Else}
    SetShellVarContext current
  ${EndIf}
!macroend

Function IsAdmin
  UserInfo::GetAccountType
  Pop $0
  ${If} $0 == "Admin"
    Push 1
  ${Else}
    Push 0
  ${EndIf}
FunctionEnd

Function DefaultDir
  ${If} $AllUsers == 1
    ${If} ${RunningX64}
      StrCpy $INSTDIR "$PROGRAMFILES64\${APP_DIRNAME}"
    ${Else}
      StrCpy $INSTDIR "$PROGRAMFILES\${APP_DIRNAME}"
    ${EndIf}
  ${Else}
    StrCpy $INSTDIR "$LOCALAPPDATA\Programs\${APP_DIRNAME}"
  ${EndIf}
FunctionEnd

Function InstallModePage
  ${If} $Upgrade == 1
  ${OrIf} $AllUsers == 1
    Abort
  ${EndIf}
  !insertmacro MUI_HEADER_TEXT "Who should get ${APP_NAME}?" "Choose whether to install it just for you or for everyone on this PC."
  nsDialogs::Create 1018
  Pop $0
  ${NSD_CreateRadioButton} 0 10u 100% 12u "&Just for me (recommended – no administrator rights needed)"
  Pop $RadioMe
  ${NSD_CreateLabel} 12u 24u 95% 24u "Installs to $LOCALAPPDATA\Programs\${APP_DIRNAME}. That folder is writable, and sanipaste.ini stays next to the program."
  Pop $0
  ${NSD_CreateRadioButton} 0 54u 100% 12u "For &everyone on this PC (needs administrator rights)"
  Pop $RadioAll
  ${NSD_CreateLabel} 12u 68u 95% 28u "Installs to Program Files. Windows will ask for permission. sanipaste.ini still stays next to the program, so that folder has to stay writable."
  Pop $0
  ${NSD_Check} $RadioMe
  nsDialogs::Show
FunctionEnd

Function InstallModeLeave
  ${NSD_GetState} $RadioAll $0
  ${If} $0 == ${BST_CHECKED}
    Call IsAdmin
    Pop $1
    ${If} $1 != 1
      ExecShell "runas" "$EXEPATH" "/ALLUSERS"
      Quit
    ${EndIf}
    StrCpy $AllUsers 1
  ${Else}
    StrCpy $AllUsers 0
  ${EndIf}
  Call DefaultDir
FunctionEnd

Section "${APP_NAME} (required)" SecApp
  SectionIn RO
  !insertmacro SetMode
  Call CheckAppNotRunning
  SetOutPath "$INSTDIR"
  File "/oname=${APP_EXE}" "${EXE_PATH}"
  File "/oname=README.md" "${SRC_DIR}\README.md"
  File "/oname=LICENSE" "${SRC_DIR}\LICENSE"
  File "/oname=COPYRIGHT" "${SRC_DIR}\COPYRIGHT"
  !insertmacro RemoveGuide
  SetOutPath "$INSTDIR\docs"
  File "${DOCS_DIR}\*.html"
  SetOutPath "$INSTDIR\docs\images"
  File "${DOCS_DIR}\images\*.png"
  ; README.md shows these screenshots. The offline guide does not have to embed them.
  File "/oname=guide-light.png" "${SRC_DIR}\docs\images\guide-light.png"
  File "/oname=guide-dark.png" "${SRC_DIR}\docs\images\guide-dark.png"
  File "/oname=tray-menu-dark.png" "${SRC_DIR}\docs\images\tray-menu-dark.png"
  SetOutPath "$INSTDIR"
  WriteUninstaller "$INSTDIR\uninstall.exe"

  ${If} $AllUsers == 1
    StrCpy $2 "/ALLUSERS"
  ${Else}
    StrCpy $2 "/CURRENTUSER"
  ${EndIf}
  ${GetSize} "$INSTDIR" "/S=0K" $3 $4 $5
  IntFmt $3 "0x%08X" $3
  ${If} $AllUsers == 1
    WriteRegStr HKLM "${UNINST_KEY}" "DisplayName" "${APP_NAME}"
    WriteRegStr HKLM "${UNINST_KEY}" "DisplayVersion" "${APP_VERSION}"
    WriteRegStr HKLM "${UNINST_KEY}" "Publisher" "${PUBLISHER}"
    WriteRegStr HKLM "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\${APP_EXE},0"
    WriteRegStr HKLM "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKLM "${UNINST_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe" $2'
    WriteRegStr HKLM "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" $2 /S'
    WriteRegDWORD HKLM "${UNINST_KEY}" "NoModify" 1
    WriteRegDWORD HKLM "${UNINST_KEY}" "NoRepair" 1
    WriteRegDWORD HKLM "${UNINST_KEY}" "EstimatedSize" $3
  ${Else}
    WriteRegStr HKCU "${UNINST_KEY}" "DisplayName" "${APP_NAME}"
    WriteRegStr HKCU "${UNINST_KEY}" "DisplayVersion" "${APP_VERSION}"
    WriteRegStr HKCU "${UNINST_KEY}" "Publisher" "${PUBLISHER}"
    WriteRegStr HKCU "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\${APP_EXE},0"
    WriteRegStr HKCU "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${UNINST_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe" $2'
    WriteRegStr HKCU "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" $2 /S'
    WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
    WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1
    WriteRegDWORD HKCU "${UNINST_KEY}" "EstimatedSize" $3
  ${EndIf}
SectionEnd

Section "Start Menu shortcut" SecStart
  !insertmacro SetMode
  CreateDirectory "$SMPROGRAMS\${PUBLISHER}"
  Delete "$SMPROGRAMS\${PUBLISHER}\${APP_NAME}.lnk"
  CreateShortcut "$SMPROGRAMS\${PUBLISHER}\${APP_NAME}.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
  Delete "$SMPROGRAMS\${APP_NAME}.lnk"
SectionEnd

Section /o "Desktop shortcut" SecDesktop
  !insertmacro SetMode
  Delete "$DESKTOP\${APP_NAME}.lnk"
  CreateShortcut "$DESKTOP\${APP_NAME}.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
SectionEnd

Function ReadyPage
  Call SetModeTexts
  !insertmacro MUI_HEADER_TEXT "Ready to install" "Check the details below, then click Install."
  nsDialogs::Create 1018
  Pop $0
  ${If} $0 == error
    Abort
  ${EndIf}
  CreateFont $BannerFont "$(^Font)" 10 700
  ${NSD_CreateLabel} 0 0 100% 22u "  $Banner"
  Pop $1
  ${NSD_AddStyle} $1 ${SS_CENTERIMAGE}
  SendMessage $1 ${WM_SETFONT} $BannerFont 1
  ${If} $Upgrade == 1
    SetCtlColors $1 0x000000 0xFFF2CC
  ${Else}
    SetCtlColors $1 0x000000 0xDDEBF7
  ${EndIf}
  ${NSD_CreateLabel} 0 30u 100% 10u "$PathLabel"
  Pop $1
  ${NSD_CreateLabel} 8u 41u 97% 20u "$INSTDIR"
  Pop $1
  ${If} $AllUsers == 1
    StrCpy $2 "Everyone on this PC (Program Files)"
  ${Else}
    StrCpy $2 "Just you (no administrator rights)"
  ${EndIf}
  StrCpy $3 "Start Menu: "
  ${If} ${SectionIsSelected} ${SecStart}
    StrCpy $3 "$3${PUBLISHER}\${APP_NAME}"
  ${Else}
    StrCpy $3 "$3no shortcut"
  ${EndIf}
  ${If} ${SectionIsSelected} ${SecDesktop}
    StrCpy $3 "$3$\r$\nDesktop: shortcut"
  ${Else}
    StrCpy $3 "$3$\r$\nDesktop: no shortcut"
  ${EndIf}
  ${NSD_CreateLabel} 0 66u 100% 38u "Installed for: $2$\r$\n$3$\r$\nSettings: sanipaste.ini next to the program"
  Pop $1
  ${If} $Upgrade == 1
    ${NSD_CreateLabel} 0 110u 100% 24u "Click Install to update. sanipaste.ini is kept."
  ${Else}
    ${NSD_CreateLabel} 0 110u 100% 24u "Click Install to start."
  ${EndIf}
  Pop $1
  GetDlgItem $1 $HWNDPARENT 1
  SendMessage $1 ${WM_SETTEXT} 0 "STR:$(^InstallBtn)"
  nsDialogs::Show
FunctionEnd

Function FinishPre
  ${If} $Upgrade == 1
    StrCpy $FinishTitle "${APP_NAME} is up to date"
    StrCpy $FinishMsg "Updated to v${APP_VERSION} in $INSTDIR$\r$\n$\r$\nsanipaste.ini next to the program was kept."
  ${Else}
    StrCpy $FinishTitle "${APP_NAME} is installed"
    StrCpy $FinishMsg "Installed v${APP_VERSION} to $INSTDIR$\r$\n$\r$\nFind it in the Start Menu under ${PUBLISHER}."
  ${EndIf}
FunctionEnd

Function .onInstSuccess
  ${If} ${Silent}
    Exec "$INSTDIR\${APP_EXE}"
  ${EndIf}
FunctionEnd

Function .onInit
  StrCpy $AllUsers 0
  StrCpy $WantDesktop 0
  StrCpy $Upgrade 0
  StrCpy $InstalledVersion ""
  StrCpy $WelcomeMsg ""
  ${GetParameters} $R0
  ClearErrors
  ${GetOptions} $R0 "/ALLUSERS" $R1
  ${IfNot} ${Errors}
    StrCpy $AllUsers 1
  ${EndIf}
  ClearErrors
  ${GetOptions} $R0 "/DESKTOP" $R1
  ${IfNot} ${Errors}
    StrCpy $WantDesktop 1
  ${EndIf}
  ${If} $INSTDIR == ""
    Call DetectExistingInstall
  ${EndIf}
  ${If} $AllUsers == 1
    Call IsAdmin
    Pop $0
    ${If} $0 != 1
      ${If} ${Silent}
        SetErrorLevel 740
        Quit
      ${EndIf}
      ExecShell "runas" "$EXEPATH" "/ALLUSERS"
      Quit
    ${EndIf}
  ${EndIf}
  ${If} $INSTDIR == ""
    Call DefaultDir
  ${EndIf}
  ${If} $Upgrade == 0
    ${If} ${FileExists} "$INSTDIR\${APP_EXE}"
      StrCpy $Upgrade 1
    ${EndIf}
  ${EndIf}
  Call SetModeTexts
  ${If} $Upgrade == 1
    !insertmacro SetMode
    ${If} ${FileExists} "$DESKTOP\${APP_NAME}.lnk"
      StrCpy $WantDesktop 1
    ${EndIf}
  ${EndIf}
  ${If} $WantDesktop == 1
    SectionGetFlags ${SecDesktop} $0
    IntOp $0 $0 | ${SF_SELECTED}
    SectionSetFlags ${SecDesktop} $0
  ${EndIf}
FunctionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecApp} "The program, the readme, the license, and the offline user guide."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecStart} "A shortcut in the Start Menu, under ${PUBLISHER}."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecDesktop} "A shortcut on the desktop."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Function un.IsAdmin
  UserInfo::GetAccountType
  Pop $0
  ${If} $0 == "Admin"
    Push 1
  ${Else}
    Push 0
  ${EndIf}
FunctionEnd

Section "un.${APP_NAME}" UnSecApp
  SectionIn RO
  !insertmacro SetMode
  Delete "$SMPROGRAMS\${PUBLISHER}\${APP_NAME}.lnk"
  RMDir "$SMPROGRAMS\${PUBLISHER}"
  Delete "$SMPROGRAMS\${APP_NAME}.lnk"
  Delete "$DESKTOP\${APP_NAME}.lnk"
  Delete "$INSTDIR\${APP_EXE}"
  Delete "$INSTDIR\README.md"
  Delete "$INSTDIR\LICENSE"
  Delete "$INSTDIR\COPYRIGHT"
  !insertmacro RemoveGuide
  Delete "$INSTDIR\uninstall.exe"
  ; sanipaste.ini stays. RMDir removes the folder only when nothing else is left.
  RMDir "$INSTDIR"
  ${If} $AllUsers == 1
    DeleteRegKey HKLM "${UNINST_KEY}"
  ${Else}
    DeleteRegKey HKCU "${UNINST_KEY}"
  ${EndIf}
SectionEnd

Function un.onInit
  StrCpy $AllUsers 0
  ${GetParameters} $R0
  ClearErrors
  ${GetOptions} $R0 "/ALLUSERS" $R1
  ${IfNot} ${Errors}
    StrCpy $AllUsers 1
    Call un.IsAdmin
    Pop $0
    ${If} $0 != 1
      ${If} ${Silent}
        SetErrorLevel 740
        Quit
      ${EndIf}
      ExecShell "runas" "$EXEPATH" "/ALLUSERS"
      Quit
    ${EndIf}
  ${EndIf}
FunctionEnd
