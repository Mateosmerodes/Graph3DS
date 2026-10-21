@echo off
rem Graph3DS - compila desde Windows usando MSYS2 + devkitPro.
rem Uso: build.bat [objetivo make]   (p.ej. build.bat, build.bat test, build.bat clean)
rem Variable opcional MSYS2_ROOT (por defecto %USERPROFILE%\msys64 o C:\msys64 / C:\devkitPro\msys2)
setlocal
if "%MSYS2_ROOT%"=="" (
  if exist "%USERPROFILE%\msys64\usr\bin\bash.exe" set "MSYS2_ROOT=%USERPROFILE%\msys64"
)
if "%MSYS2_ROOT%"=="" (
  if exist "C:\devkitPro\msys2\usr\bin\bash.exe" set "MSYS2_ROOT=C:\devkitPro\msys2"
)
if "%MSYS2_ROOT%"=="" (
  if exist "C:\msys64\usr\bin\bash.exe" set "MSYS2_ROOT=C:\msys64"
)
if "%MSYS2_ROOT%"=="" (
  echo No se encuentra MSYS2. Define MSYS2_ROOT. & exit /b 1
)
set MSYSTEM=MSYS
set CHERE_INVOKING=1
"%MSYS2_ROOT%\usr\bin\bash.exe" -lc "source /etc/profile.d/devkit-env.sh 2>/dev/null; export PATH=$PATH:/ucrt64/bin:$DEVKITPRO/tools/bin; make %*"
exit /b %ERRORLEVEL%
