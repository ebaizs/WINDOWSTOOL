Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"

!define APP_NAME "WINDOWS助手"
!define APP_VERSION "2.1.1"
!define APP_PUBLISHER "立诺"
!define APP_KEY "Linuo.WindowsAssistant"
!define APP_UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\WINDOWS助手"

Name "${APP_NAME} ${APP_VERSION}"
OutFile "..\..\dist\WINDOWS助手_Setup.exe"
InstallDir "$PROGRAMFILES64\立诺\WINDOWS助手安装器"
RequestExecutionLevel admin
ShowInstDetails show
ShowUninstDetails show

!define MUI_ABORTWARNING
!define MUI_ICON "..\..\src\linuo.ico"
!define MUI_UNICON "..\..\src\linuo.ico"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_LANGUAGE "SimpChinese"

Section "Install"
  SetOutPath "$INSTDIR"
  File "..\..\dist\WINDOWS助手_V2.1.1_MSIX.msix"
  File "..\..\dist\WINDOWS助手_MSIX_开发证书.cer"
  File "Install-MSIX.ps1"
  File "Uninstall-MSIX.ps1"

  DetailPrint "检查 Windows 版本与安装包..."
  nsExec::ExecToStack 'powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "$v=[Environment]::OSVersion.Version; if($v.Major -lt 10 -or ($v.Major -eq 10 -and $v.Build -lt 17763)){exit 10}"'
  Pop $0
  ${If} $0 != 0
    MessageBox MB_ICONSTOP "当前系统版本过低。WINDOWS助手原生 OCR 安装要求 Windows 10 版本 1809（Build 17763）或更高版本。"
    Abort
  ${EndIf}

  DetailPrint "导入 MSIX 签名证书并安装应用..."
  nsExec::ExecToLog 'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$INSTDIR\Install-MSIX.ps1" -PackagePath "$INSTDIR\WINDOWS助手_V2.1.1_MSIX.msix" -CertificatePath "$INSTDIR\WINDOWS助手_MSIX_开发证书.cer"'
  Pop $0
  ${If} $0 != 0
    MessageBox MB_ICONSTOP "安装失败（退出代码：$0）。\n请检查 Windows 事件查看器中的 AppxDeployment-Server 日志，或联系立诺技术支持。"
    Abort
  ${EndIf}

  WriteUninstaller "$INSTDIR\Uninstall.exe"
  WriteRegStr HKLM "${APP_UNINSTALL_KEY}" "DisplayName" "${APP_NAME}"
  WriteRegStr HKLM "${APP_UNINSTALL_KEY}" "DisplayVersion" "${APP_VERSION}"
  WriteRegStr HKLM "${APP_UNINSTALL_KEY}" "Publisher" "${APP_PUBLISHER}"
  WriteRegStr HKLM "${APP_UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegDWORD HKLM "${APP_UNINSTALL_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${APP_UNINSTALL_KEY}" "NoRepair" 1

  CreateDirectory "$SMPROGRAMS\${APP_NAME}"
  CreateShortcut "$SMPROGRAMS\${APP_NAME}\卸载 ${APP_NAME}.lnk" "$INSTDIR\Uninstall.exe"
  DetailPrint "安装完成。应用已通过 MSIX 注册，可从开始菜单启动。"
SectionEnd

Section "Uninstall"
  nsExec::ExecToLog 'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$INSTDIR\Uninstall-MSIX.ps1" -PackageName "${APP_KEY}"'
  Pop $0
  Delete "$SMPROGRAMS\${APP_NAME}\卸载 ${APP_NAME}.lnk"
  RMDir "$SMPROGRAMS\${APP_NAME}"
  DeleteRegKey HKLM "${APP_UNINSTALL_KEY}"
  Delete "$INSTDIR\WINDOWS助手_V2.1.1_MSIX.msix"
  Delete "$INSTDIR\WINDOWS助手_MSIX_开发证书.cer"
  Delete "$INSTDIR\Install-MSIX.ps1"
  Delete "$INSTDIR\Uninstall-MSIX.ps1"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
SectionEnd
