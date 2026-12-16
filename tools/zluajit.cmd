@echo off
setlocal
if "%~1"=="" exit /b 2
set "out=%~f1"
if not exist "%~dp0..\lib" mkdir "%~dp0..\lib"
set "arch=x64"
if /i not "%~2"=="x64" exit /b 2
if not exist "%out%" mkdir "%out%"
if errorlevel 1 exit /b 1
if /i not "%VSCMD_ARG_TGT_ARCH%"=="%arch%" (
  for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do set "vs=%%i"
  call :init
  if errorlevel 1 exit /b 1
)
tar -xzf "%~dp0..\3rdparty\LuaJIT\source.tar.gz" -C "%out%"
if errorlevel 1 exit /b 1
pushd "%out%\src" || exit /b 1
set "CL=/DLUAJIT_ENABLE_CHECKHOOK"
call msvcbuild.bat > "%out%\build.log" 2>&1
findstr /C:"Successfully built LuaJIT" "%out%\build.log" >nul
if errorlevel 1 (
  type "%out%\build.log"
  exit /b 1
)
if not exist lua51.dll exit /b 1
if not exist lua51.lib exit /b 1
if not exist "%~dp0..\include\luajit" mkdir "%~dp0..\include\luajit"
copy /y lua51.dll "%~dp0..\bin\" >nul || exit /b 1
copy /y lua51.lib "%~dp0..\lib\" >nul || exit /b 1
for %%i in (lua.h lua.hpp lauxlib.h lualib.h luajit.h luaconf.h) do copy /y %%i "%~dp0..\include\luajit\" >nul || exit /b 1
popd
exit /b 0
:init
call "%vs%\Common7\Tools\VsDevCmd.bat" -arch=%arch% -no_logo
exit /b %errorlevel%
