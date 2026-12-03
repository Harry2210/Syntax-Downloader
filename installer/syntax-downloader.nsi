; Syntax Downloader Windows Installer Script (NSIS 3.x / MUI2)
Unicode True
!include "MUI2.nsh"
!include "LogicLib.nsh"

!define APP_NAME "Syntax Downloader"
!define APP_VERSION "2.0.1"
!define APP_PUBLISHER "Syntax Downloader"
!define APP_EXE "syntax-downloader.exe"
!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\SyntaxDownloader"
!define NATIVE_HOST_NAME "com.syntax.downloader"
!define EXT_ID_PINNED "nnpckdcdceigkdffaamlckhaelgllooo"
!define EXT_ID_LEGACY "bipnlkimdcbalpjhfdohfkglafnikjla"
!define EXT_ID_STABLE "amepbmlihicokjagofjdnhgmldhoholn"
!define EXT_ID_UNPACKED "hbfbmfebinjmbjmolhfoopjmmeejdblp"
!define EXT_ID_STORE "jaklgbecoeeeapglckfcidkenmmfhhpk"

Var IsUpdate
Var WelcomeTitle
Var WelcomeText
Var DirPageText
Var FinishTitle
Var FinishText

Name "${APP_NAME} ${APP_VERSION}"
OutFile "Syntax-Downloader-Setup-${APP_VERSION}.exe"
InstallDir "$LOCALAPPDATA\Programs\Syntax Downloader"
InstallDirRegKey HKCU "Software\Syntax Downloader" "InstallDir"
RequestExecutionLevel user
SetCompressor /SOLID lzma
ShowInstDetails show
ShowUnInstDetails show

!define MUI_ABORTWARNING
!define MUI_ICON "..\assets\icon.ico"
!define MUI_UNICON "..\assets\icon.ico"
!define MUI_FINISHPAGE_RUN "$INSTDIR\${APP_EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "Launch ${APP_NAME}"

!define MUI_WELCOMEPAGE_TITLE "$WelcomeTitle"
!define MUI_WELCOMEPAGE_TEXT "$WelcomeText"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_COMPONENTS
!define MUI_DIRECTORYPAGE_TEXT_TOP "$DirPageText"
!define MUI_PAGE_CUSTOMFUNCTION_SHOW DirectoryPageShow
!insertmacro MUI_PAGE_DIRECTORY
!define MUI_PAGE_CUSTOMFUNCTION_SHOW InstFilesPageShow
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_TITLE "$FinishTitle"
!define MUI_FINISHPAGE_TEXT "$FinishText"
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

Function .onInit
    StrCpy $IsUpdate 0
    StrCpy $WelcomeTitle "Welcome to ${APP_NAME} Setup"
    StrCpy $WelcomeText "This wizard will install ${APP_NAME} ${APP_VERSION} on your computer.$\r$\n$\r$\nClick Next to continue."
    StrCpy $DirPageText "Setup will install ${APP_NAME} in the folder below."
    StrCpy $FinishTitle "Completing ${APP_NAME} Setup"
    StrCpy $FinishText "Setup has finished installing ${APP_NAME} on your computer."

    StrCpy $0 ""
    StrCpy $1 ""
    ReadRegStr $0 HKCU "Software\Syntax Downloader" "InstallDir"
    ${If} $0 == ""
        ReadRegStr $0 HKCU "${UNINSTALL_KEY}" "InstallLocation"
    ${EndIf}
    ${If} $0 != ""
    ${AndIf} ${FileExists} "$0\${APP_EXE}"
        StrCpy $IsUpdate 1
        StrCpy $INSTDIR $0
    ${Else}
        ReadRegStr $1 HKCU "${UNINSTALL_KEY}" "DisplayVersion"
        ${If} $1 != ""
            StrCpy $IsUpdate 1
        ${EndIf}
    ${EndIf}

    ${If} $IsUpdate == 1
        StrCpy $WelcomeTitle "${APP_NAME} Update"
        StrCpy $WelcomeText "This wizard will update ${APP_NAME} to version ${APP_VERSION} on your computer.$\r$\n$\r$\nClick Next to continue."
        StrCpy $DirPageText "${APP_NAME} is already installed. Setup will update it in the folder below."
        StrCpy $FinishTitle "Completing ${APP_NAME} Update"
        StrCpy $FinishText "Setup has finished updating ${APP_NAME} to version ${APP_VERSION}."
    ${EndIf}
FunctionEnd

Function DirectoryPageShow
    ${If} $IsUpdate == 1
        !insertmacro MUI_HEADER_TEXT "Updating ${APP_NAME}" "Setup will update ${APP_NAME} in the folder below."
        GetDlgItem $0 $HWNDPARENT 1
        SendMessage $0 0x000C 0 "STR:Update"
    ${EndIf}
FunctionEnd

Function InstFilesPageShow
    ${If} $IsUpdate == 1
        !insertmacro MUI_HEADER_TEXT "Updating ${APP_NAME}" "Please wait while ${APP_NAME} is being updated."
        GetDlgItem $0 $HWNDPARENT 1
        SendMessage $0 0x000C 0 "STR:Update"
    ${EndIf}
FunctionEnd

; Escapes single backslashes '\' as '\\' for JSON strings. Input: $0, Output: $0
Function EscapeJsonPath
    Push $1
    Push $2
    Push $3
    Push $4
    StrLen $1 $0
    StrCpy $2 ""
    StrCpy $3 0
    ${DoWhile} $3 < $1
        StrCpy $4 $0 1 $3
        ${If} $4 == "\"
            StrCpy $2 "$2\\"
        ${Else}
            StrCpy $2 "$2$4"
        ${EndIf}
        IntOp $3 $3 + 1
    ${Loop}
    StrCpy $0 $2
    Pop $4
    Pop $3
    Pop $2
    Pop $1
FunctionEnd

Section "${APP_NAME} (Required)" SecCore
    SectionIn RO

    ; Close any running instance before replacing files
    nsExec::ExecToStack 'taskkill /IM ${APP_EXE}'
    Pop $0
    Pop $1
    Sleep 400
    nsExec::ExecToStack 'taskkill /F /IM ${APP_EXE}'
    Pop $0
    Pop $1

    ; Remove any legacy extra files from older installs
    Delete "$INSTDIR\README.md"
    Delete "$INSTDIR\PRIVACY.md"
    RMDir /r "$INSTDIR\assets"
    RMDir /r "$INSTDIR\extension"
    Delete "$SMPROGRAMS\${APP_NAME}\Browser Extension Folder.lnk"

    SetOutPath "$INSTDIR"
    File "..\build\${APP_EXE}"

    SetOutPath "$INSTDIR\bin"
    File "..\bin\yt-dlp.exe"
    File "..\bin\deno.exe"
    File "..\bin\ffmpeg.exe"
    File "..\bin\ffprobe.exe"

    WriteUninstaller "$INSTDIR\Uninstall.exe"

    ; Write Native Messaging manifest via the C++ engine (handles UTF-8 + all Chromium keys)
    nsExec::ExecToStack '"$INSTDIR\${APP_EXE}" --register-native-host'
    Pop $0
    Pop $1

    ; Fallback: guarantee manifest if native helper did not write it
    ${IfNot} ${FileExists} "$APPDATA\${NATIVE_HOST_NAME}\syntax-downloader-native-host.json"
        CreateDirectory "$APPDATA\${NATIVE_HOST_NAME}"
        StrCpy $0 "$INSTDIR\${APP_EXE}"
        Call EscapeJsonPath

        FileOpen $R0 "$APPDATA\${NATIVE_HOST_NAME}\syntax-downloader-native-host.json" w
        ${If} $R0 != ""
            FileWrite $R0 "{$\r$\n"
            FileWrite $R0 '  "name": "${NATIVE_HOST_NAME}",$\r$\n'
            FileWrite $R0 '  "description": "Syntax Downloader browser launcher",$\r$\n'
            FileWrite $R0 '  "path": "$0",$\r$\n'
            FileWrite $R0 '  "type": "stdio",$\r$\n'
            FileWrite $R0 '  "allowed_origins": [$\r$\n'
            FileWrite $R0 '    "chrome-extension://${EXT_ID_PINNED}/",$\r$\n'
            FileWrite $R0 '    "chrome-extension://${EXT_ID_LEGACY}/",$\r$\n'
            FileWrite $R0 '    "chrome-extension://${EXT_ID_STABLE}/",$\r$\n'
            FileWrite $R0 '    "chrome-extension://${EXT_ID_UNPACKED}/",$\r$\n'
            FileWrite $R0 '    "chrome-extension://${EXT_ID_STORE}/"$\r$\n'
            FileWrite $R0 '  ]$\r$\n'
            FileWrite $R0 "}$\r$\n"
            FileClose $R0
        ${EndIf}
    ${EndIf}

    ; Register HKCU NativeMessagingHosts for Chromium-based browsers
    StrCpy $1 "$APPDATA\${NATIVE_HOST_NAME}\syntax-downloader-native-host.json"
    WriteRegStr HKCU "Software\Google\Chrome\NativeMessagingHosts\${NATIVE_HOST_NAME}" "" "$1"
    WriteRegStr HKCU "Software\Microsoft\Edge\NativeMessagingHosts\${NATIVE_HOST_NAME}" "" "$1"
    WriteRegStr HKCU "Software\BraveSoftware\Brave-Browser\NativeMessagingHosts\${NATIVE_HOST_NAME}" "" "$1"
    WriteRegStr HKCU "Software\Vivaldi\NativeMessagingHosts\${NATIVE_HOST_NAME}" "" "$1"
    WriteRegStr HKCU "Software\Chromium\NativeMessagingHosts\${NATIVE_HOST_NAME}" "" "$1"

    ; Start Menu shortcuts
    CreateDirectory "$SMPROGRAMS\${APP_NAME}"
    CreateShortcut "$SMPROGRAMS\${APP_NAME}\${APP_NAME}.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
    CreateShortcut "$SMPROGRAMS\${APP_NAME}\Uninstall ${APP_NAME}.lnk" "$INSTDIR\Uninstall.exe" "" "$INSTDIR\${APP_EXE}" 0

    ; Install metadata & Add/Remove Programs entry
    WriteRegStr HKCU "Software\Syntax Downloader" "InstallDir" "$INSTDIR"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayName" "${APP_NAME}"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayVersion" "${APP_VERSION}"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "Publisher" "${APP_PUBLISHER}"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "DisplayIcon" "$INSTDIR\${APP_EXE},0"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
    WriteRegDWORD HKCU "${UNINSTALL_KEY}" "NoModify" 1
    WriteRegDWORD HKCU "${UNINSTALL_KEY}" "NoRepair" 1
    WriteRegDWORD HKCU "${UNINSTALL_KEY}" "EstimatedSize" 472000
SectionEnd

Section "Desktop Shortcut" SecDesktop
    CreateShortcut "$DESKTOP\${APP_NAME}.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
SectionEnd

Section /o "Start Automatically with Windows" SecAutostart
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "${APP_NAME}" '"$INSTDIR\${APP_EXE}" --minimized'
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
    !insertmacro MUI_DESCRIPTION_TEXT ${SecCore} "Installs Syntax Downloader, bundled media engines (yt-dlp, deno, ffmpeg), and Native Messaging host registration so the browser extension auto-launches the app when needed."
    !insertmacro MUI_DESCRIPTION_TEXT ${SecDesktop} "Creates a Desktop shortcut for quick access."
    !insertmacro MUI_DESCRIPTION_TEXT ${SecAutostart} "Starts Syntax Downloader minimized in the system tray at Windows sign-in."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
    nsExec::ExecToStack 'taskkill /IM ${APP_EXE}'
    Pop $0
    Pop $1
    Sleep 400
    nsExec::ExecToStack 'taskkill /F /IM ${APP_EXE}'
    Pop $0
    Pop $1

    Delete "$DESKTOP\${APP_NAME}.lnk"
    RMDir /r "$SMPROGRAMS\${APP_NAME}"

    DeleteRegKey HKCU "Software\Google\Chrome\NativeMessagingHosts\${NATIVE_HOST_NAME}"
    DeleteRegKey HKCU "Software\Microsoft\Edge\NativeMessagingHosts\${NATIVE_HOST_NAME}"
    DeleteRegKey HKCU "Software\BraveSoftware\Brave-Browser\NativeMessagingHosts\${NATIVE_HOST_NAME}"
    DeleteRegKey HKCU "Software\Vivaldi\NativeMessagingHosts\${NATIVE_HOST_NAME}"
    DeleteRegKey HKCU "Software\Chromium\NativeMessagingHosts\${NATIVE_HOST_NAME}"
    DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "${APP_NAME}"
    DeleteRegKey HKCU "Software\Syntax Downloader"
    DeleteRegKey HKCU "${UNINSTALL_KEY}"

    Delete "$APPDATA\${NATIVE_HOST_NAME}\syntax-downloader-native-host.json"

    RMDir /r "$INSTDIR\bin"
    RMDir /r "$INSTDIR\assets"
    RMDir /r "$INSTDIR\extension"
    Delete "$INSTDIR\${APP_EXE}"
    Delete "$INSTDIR\README.md"
    Delete "$INSTDIR\PRIVACY.md"
    Delete "$INSTDIR\Uninstall.exe"
    RMDir "$INSTDIR"
SectionEnd
