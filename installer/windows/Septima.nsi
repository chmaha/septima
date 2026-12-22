Unicode true
!include MUI2.nsh
!include x64.nsh
!include LogicLib.nsh

!define ENTRY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Septima"
!define DOCUMENTS "$COMMONPROGRAMDATA\Septima"

Name "Septima ${VERSION}"
OutFile "${TARGET}"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
BrandingText " "

!insertmacro MUI_PAGE_LICENSE "${FILES}\LICENSE.txt"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE English

Function .onInit
  SetRegView 64
  SetShellVarContext all
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "Septima needs 64-bit Windows." /SD IDOK
    Abort
  ${EndIf}
  System::Call "kernel32::IsProcessorFeaturePresent(i 40) i .r0"
  ${If} $0 == 0
    MessageBox MB_ICONEXCLAMATION|MB_YESNO "Septima needs a processor with AVX2, and none was found. Install it anyway?" /SD IDYES IDYES go
    Abort
    go:
  ${EndIf}
FunctionEnd

Function un.onInit
  SetRegView 64
  SetShellVarContext all
FunctionEnd

Section "VST3"
  RMDir /r "$COMMONFILES64\VST3\Septima.vst3"
  SetOutPath "$COMMONFILES64\VST3"
  File /r "${FILES}\Septima.vst3"
SectionEnd

Section "CLAP"
  SetOutPath "$COMMONFILES64\CLAP"
  File "${FILES}\Septima.clap"
SectionEnd

Section "-Documents"
  SetOutPath "${DOCUMENTS}"
  File "${FILES}\Septima Manual.pdf"
  File "${FILES}\LICENSE.txt"
  File /r "${FILES}\Licences"
  WriteUninstaller "${DOCUMENTS}\Uninstall.exe"
  WriteRegStr HKLM "${ENTRY}" DisplayName "Septima"
  WriteRegStr HKLM "${ENTRY}" DisplayVersion "${VERSION}"
  WriteRegStr HKLM "${ENTRY}" Publisher "chmaha"
  WriteRegStr HKLM "${ENTRY}" URLInfoAbout "https://chmaha.github.io/septima/"
  WriteRegStr HKLM "${ENTRY}" UninstallString '"${DOCUMENTS}\Uninstall.exe"'
  WriteRegDWORD HKLM "${ENTRY}" NoModify 1
  WriteRegDWORD HKLM "${ENTRY}" NoRepair 1
SectionEnd

Section "Uninstall"
  RMDir /r "$COMMONFILES64\VST3\Septima.vst3"
  Delete "$COMMONFILES64\CLAP\Septima.clap"
  RMDir /r "${DOCUMENTS}\Licences"
  Delete "${DOCUMENTS}\Septima Manual.pdf"
  Delete "${DOCUMENTS}\LICENSE.txt"
  Delete "${DOCUMENTS}\Uninstall.exe"
  RMDir "${DOCUMENTS}"
  DeleteRegKey HKLM "${ENTRY}"
SectionEnd
