; ---------------------------------------------------------------------------
;  Stream Downloader - Windows installer (NSIS 3, Unicode)
;  Per-user installation; no administrator privileges required.
; ---------------------------------------------------------------------------

Unicode true
RequestExecutionLevel user

!include "MUI2.nsh"
!include "FileFunc.nsh"

!define PROJECT_ROOT "${__FILEDIR__}\.."
!define APP_NAME "Stream Downloader"
!define APP_VERSION "2.0.0"
!define APP_PUBLISHER "Julien48003"
!define APP_EXE "StreamDownloader.exe"
!define APP_REGKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\StreamDownloader"
!define APP_UNINSTALL_KEY "Software\Julien48003\Stream Downloader"

Name "${APP_NAME} ${APP_VERSION}"
OutFile "${PROJECT_ROOT}\build\installer\StreamDownloader-${APP_VERSION}-Setup.exe"
InstallDir "$LOCALAPPDATA\Programs\Stream Downloader"
InstallDirRegKey HKCU "${APP_UNINSTALL_KEY}" "InstallDir"
BrandingText "${APP_NAME} ${APP_VERSION}"
ShowInstDetails show
ShowUninstDetails show

VIProductVersion "2.0.0.0"
VIAddVersionKey /LANG=1033 "ProductName" "${APP_NAME}"
VIAddVersionKey /LANG=1033 "ProductVersion" "${APP_VERSION}"
VIAddVersionKey /LANG=1033 "FileDescription" "${APP_NAME} installer"
VIAddVersionKey /LANG=1033 "FileVersion" "2.0.0.0"
VIAddVersionKey /LANG=1033 "CompanyName" "${APP_PUBLISHER}"
VIAddVersionKey /LANG=1033 "LegalCopyright" "Copyright (c) 2026 Julien48003"
VIAddVersionKey /LANG=1033 "OriginalFilename" "StreamDownloader-${APP_VERSION}-Setup.exe"

Icon "${PROJECT_ROOT}\resources\app.ico"
UninstallIcon "${PROJECT_ROOT}\resources\app.ico"

!define MUI_ABORTWARNING
!define MUI_ICON "${PROJECT_ROOT}\resources\app.ico"
!define MUI_UNICON "${PROJECT_ROOT}\resources\app.ico"
!define MUI_FINISHPAGE_RUN "$INSTDIR\${APP_EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "Launch ${APP_NAME}"
!define MUI_FINISHPAGE_LINK "Open the documentation"
!define MUI_FINISHPAGE_LINK_LOCATION "$INSTDIR\docs\HELP.md"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${PROJECT_ROOT}\LICENSE"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

LangString DESC_Application ${LANG_ENGLISH} "The Stream Downloader application, its runtime components (yt-dlp, ffmpeg) and documentation."
LangString DESC_Desktop ${LANG_ENGLISH} "Create a desktop shortcut."

Section "Application (required)" SEC_APPLICATION
    SectionIn RO
    SetShellVarContext current
    SetOutPath "$INSTDIR"
    SetOverwrite on

    ; The installer/ folder contains the installer itself: exclude it.
    File /r /x "installer" "${PROJECT_ROOT}\release\*.*"

    CreateDirectory "$SMPROGRAMS\${APP_NAME}"
    CreateShortcut "$SMPROGRAMS\${APP_NAME}\${APP_NAME}.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
    CreateShortcut "$SMPROGRAMS\${APP_NAME}\${APP_NAME} Help.lnk" "$INSTDIR\docs\HELP.md"
    CreateShortcut "$SMPROGRAMS\${APP_NAME}\Uninstall ${APP_NAME}.lnk" "$INSTDIR\Uninstall.exe"

    WriteUninstaller "$INSTDIR\Uninstall.exe"

    WriteRegStr HKCU "${APP_UNINSTALL_KEY}" "InstallDir" "$INSTDIR"
    WriteRegStr HKCU "${APP_REGKEY}" "DisplayName" "${APP_NAME}"
    WriteRegStr HKCU "${APP_REGKEY}" "DisplayVersion" "${APP_VERSION}"
    WriteRegStr HKCU "${APP_REGKEY}" "Publisher" "${APP_PUBLISHER}"
    WriteRegStr HKCU "${APP_REGKEY}" "DisplayIcon" "$INSTDIR\${APP_EXE}"
    WriteRegStr HKCU "${APP_REGKEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${APP_REGKEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
    WriteRegStr HKCU "${APP_REGKEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
    WriteRegDWORD HKCU "${APP_REGKEY}" "NoModify" 1
    WriteRegDWORD HKCU "${APP_REGKEY}" "NoRepair" 1

    ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
    IntFmt $0 "0x%08X" $0
    WriteRegDWORD HKCU "${APP_REGKEY}" "EstimatedSize" "$0"
SectionEnd

Section "Desktop shortcut" SEC_DESKTOP
    CreateShortcut "$DESKTOP\${APP_NAME}.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
SectionEnd

Section "-Uninstall"
    SetShellVarContext current
    Delete "$SMPROGRAMS\${APP_NAME}\${APP_NAME}.lnk"
    Delete "$SMPROGRAMS\${APP_NAME}\${APP_NAME} Help.lnk"
    Delete "$SMPROGRAMS\${APP_NAME}\Uninstall ${APP_NAME}.lnk"
    RMDir "$SMPROGRAMS\${APP_NAME}"

    Delete "$DESKTOP\${APP_NAME}.lnk"

    DeleteRegKey HKCU "${APP_REGKEY}"
    DeleteRegKey HKCU "${APP_UNINSTALL_KEY}"

    IfSilent keep_user_data
    MessageBox MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2 \
        "Do you also want to remove the Stream Downloader settings, history and logs?$\r$\n$\r$\nDownloaded files will never be deleted." \
        IDYES remove_user_data

    keep_user_data:
        Goto remove_program

    remove_user_data:
        RMDir /r "$APPDATA\Julien48003\Stream Downloader"
        RMDir /r "$LOCALAPPDATA\Julien48003\Stream Downloader"
        RMDir "$APPDATA\Julien48003"
        RMDir "$LOCALAPPDATA\Julien48003"

    remove_program:
        SetOutPath "$TEMP"
        Delete "$INSTDIR\${APP_EXE}"
        RMDir /r "$INSTDIR"
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
    !insertmacro MUI_DESCRIPTION_TEXT ${SEC_APPLICATION} $(DESC_Application)
    !insertmacro MUI_DESCRIPTION_TEXT ${SEC_DESKTOP} $(DESC_Desktop)
!insertmacro MUI_FUNCTION_DESCRIPTION_END
