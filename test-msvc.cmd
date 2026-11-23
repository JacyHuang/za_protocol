@echo off
setlocal
set "ZA_ARCH=%~1"
if not defined ZA_ARCH set "ZA_ARCH=x64"
if not "%ZA_ARCH%"=="x64" if not "%ZA_ARCH%"=="x86" exit /b 2
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "ZA_VS=%%i"
if not defined ZA_VS exit /b 3
call "%ZA_VS%\VC\Auxiliary\Build\vcvarsall.bat" %ZA_ARCH% >nul
if errorlevel 1 exit /b 4
set "ZA_ROOT=%~dp0"
if not exist "%ZA_ROOT%build\msvc-%ZA_ARCH%" mkdir "%ZA_ROOT%build\msvc-%ZA_ARCH%"
pushd "%ZA_ROOT%build\msvc-%ZA_ARCH%"
for %%t in (protocol service) do (
    cl /nologo /utf-8 /TC /std:c11 /W4 /WX /I"%ZA_ROOT%include" "%ZA_ROOT%src\codec\za_proto_codec.c" "%ZA_ROOT%src\service\za_proto_service.c" "%ZA_ROOT%tests\test_%%t.c" /Fe:za_%%t_test.exe
    if errorlevel 1 exit /b 5
    za_%%t_test.exe
    if errorlevel 1 exit /b 6
)
cl /nologo /utf-8 /TC /std:c11 /W4 /WX /I"%ZA_ROOT%include" /c "%ZA_ROOT%examples\baremetal.c" "%ZA_ROOT%examples\luban_lite.c"
if errorlevel 1 exit /b 7
cl /nologo /utf-8 /TP /W4 /WX /I"%ZA_ROOT%include" "%ZA_ROOT%src\codec\za_proto_codec.c" "%ZA_ROOT%src\service\za_proto_service.c" "%ZA_ROOT%tests\test_cpp.cpp" /Fe:za_cpp_test.exe
if errorlevel 1 exit /b 8
za_cpp_test.exe
if errorlevel 1 exit /b 9
cl /nologo /utf-8 /TC /std:c11 /W4 /WX /I"%ZA_ROOT%include" /I"%ZA_ROOT%tests\luban_mock" "%ZA_ROOT%port\luban_lite\za_proto_port.c" "%ZA_ROOT%tests\test_luban_port.c" /Fe:za_luban_port_test.exe
if errorlevel 1 exit /b 10
za_luban_port_test.exe
if errorlevel 1 exit /b 11
popd
exit /b 0
