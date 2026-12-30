!include "MUI2.nsh"

Name "Tetriboy Neo v1.0.2"
OutFile "Tetriboy_Neo_Setup.exe"
InstallDir "$PROGRAMFILES64\Tetriboy Neo"
InstallDirRegKey HKLM "Software\TetriboyNeo" "Install_Dir"
RequestExecutionLevel admin

!define MUI_ABORTWARNING

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\tetriboy.exe"
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

Section "Tetriboy Neo" SecMain
    SetOutPath "$INSTDIR"
    File /r "..\dist\Tetriboy_Neo\*.*"

    WriteRegStr HKLM "Software\TetriboyNeo" "Install_Dir" "$INSTDIR"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\TetriboyNeo" "DisplayName" "Tetriboy Neo"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\TetriboyNeo" "DisplayVersion" "1.0.2"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\TetriboyNeo" "UninstallString" '"$INSTDIR\uninstall.exe"'
    WriteUninstaller "$INSTDIR\uninstall.exe"

    CreateDirectory "$SMPROGRAMS\Tetriboy Neo"
    CreateShortcut "$SMPROGRAMS\Tetriboy Neo\Tetriboy Neo.lnk" "$INSTDIR\tetriboy.exe"
    CreateShortcut "$SMPROGRAMS\Tetriboy Neo\Uninstall.lnk" "$INSTDIR\uninstall.exe"
    CreateShortcut "$DESKTOP\Tetriboy Neo.lnk" "$INSTDIR\tetriboy.exe"
SectionEnd

Section "Uninstall"
    Delete "$DESKTOP\Tetriboy Neo.lnk"
    Delete "$SMPROGRAMS\Tetriboy Neo\Tetriboy Neo.lnk"
    Delete "$SMPROGRAMS\Tetriboy Neo\Uninstall.lnk"
    RMDir "$SMPROGRAMS\Tetriboy Neo"
    RMDir /r "$INSTDIR"
    DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\TetriboyNeo"
    DeleteRegKey HKLM "Software\TetriboyNeo"
SectionEnd
