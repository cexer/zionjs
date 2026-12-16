@echo off
setlocal
cd /d "%~dp0"
set "CFG=dll-release"
if /i "%~1"=="d" (
  set "CFG=dll-debug"
)
where zmake.bat >nul 2>&1 || (echo Add zmake\bin to PATH first. & exit /b 1)
call zmake.bat vs2022 || exit /b 1
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.Component.MSBuild -property installationPath`) do set "VS=%%i"
if not defined VS exit /b 1
if not exist lib mkdir lib
if not exist bin mkdir bin
for %%i in (bin\lua51.dll lib\lua51.lib include\luajit\luajit.h) do if not exist %%i (
  call tools\zluajit.cmd build\luajit x64 || exit /b 1
)
"%VS%\MSBuild\Current\Bin\MSBuild.exe" zionjs-vs2022.sln /p:Platform=x64 /p:Configuration=%CFG% /m /nologo /v:m
exit /b %errorlevel%
