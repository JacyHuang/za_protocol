@echo off
setlocal
set "ZA_ARCH=%~1"
if not defined ZA_ARCH set "ZA_ARCH=x64"
if not "%ZA_ARCH%"=="x64" if not "%ZA_ARCH%"=="x86" exit /b 2
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "ZA_VS=%%i"
if not defined ZA_VS exit /b 3
call "%ZA_VS%\VC\Auxiliary\Build\vcvarsall.bat" %ZA_ARCH% >nul
if errorlevel 1 exit /b 4
for %%i in ("%~dp0..\..") do set "ZA_ROOT=%%~fi"
set "ZA_OUTPUT=%~2"
if not defined ZA_OUTPUT set "ZA_OUTPUT=%ZA_ROOT%\build\dotnet-%ZA_ARCH%"
if not exist "%ZA_OUTPUT%" mkdir "%ZA_OUTPUT%"
pushd "%ZA_OUTPUT%"
cl /nologo /utf-8 /TC /std:c11 /W4 /WX /O2 /MT /LD /I"%ZA_ROOT%\include" "%ZA_ROOT%\src\codec\za_proto_codec.c" "%ZA_ROOT%\src\service\za_proto_service.c" "%ZA_ROOT%\bindings\dotnet\za_proto_dotnet.c" /link /DEF:"%ZA_ROOT%\bindings\dotnet\za_proto_dotnet.def" /OUT:za_protocol_native.dll /IMPLIB:za_protocol_native.lib
set "ZA_RESULT=%ERRORLEVEL%"
popd
exit /b %ZA_RESULT%
