@echo off
setlocal
cd /d "%~dp0..\.."
set "out=build\counter"
if not exist "%out%\app" mkdir "%out%\app" || exit /b 1
xcopy /E /I /Q /Y bin\zionjs "%out%\zionjs" >nul || exit /b 1
copy /Y bin\*.dll "%out%\" >nul || exit /b 1
copy /Y examples\counter\counter.zut "%out%\zionjs\components\" >nul || exit /b 1
copy /Y examples\counter\app.* "%out%\app\" >nul || exit /b 1
cl /nologo /O2 /utf-8 /Iinclude examples\counter\main.c lib\zionjs.lib /Fo"%out%\main.obj" /Fe"%out%\counter.exe"
exit /b %errorlevel%
