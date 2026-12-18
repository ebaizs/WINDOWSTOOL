@echo off
chcp 65001 >nul
title WINDOWS助手 - Microsoft Translator 配置
echo.
echo WINDOWS助手需要 Microsoft Translator（Azure AI Translator）订阅密钥和区域。
echo 此配置不会在程序设置界面显示，密钥保存在当前 Windows 用户环境变量中。
echo.
set /p "TR_KEY=请输入 Azure Translator 密钥: "
if "%TR_KEY%"=="" (
  echo 未输入密钥，未作修改。
  pause
  exit /b 1
)
set /p "TR_REGION=请输入 Azure Translator 资源区域（例如 eastasia）: "
if "%TR_REGION%"=="" (
  echo 未输入区域，未作修改。
  pause
  exit /b 1
)
setx LINUO_TRANSLATOR_KEY "%TR_KEY%" >nul
setx LINUO_TRANSLATOR_REGION "%TR_REGION%" >nul
set "TR_KEY="
set "TR_REGION="
echo.
echo 配置已写入当前 Windows 用户环境变量。
echo 请完全退出并重新启动 WINDOWS助手；如未生效，请注销并重新登录 Windows。
pause
