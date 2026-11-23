@echo off
setlocal
set "ZA_ARCH=%~1"
if not defined ZA_ARCH set "ZA_ARCH=x64"
call "%~dp0build-msvc.cmd" %ZA_ARCH%
if errorlevel 1 exit /b 1
for %%i in ("%~dp0..\..") do set "ZA_ROOT=%%~fi"
set "ZA_OUTPUT=%ZA_ROOT%\build\dotnet-%ZA_ARCH%"
"%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:exe /platform:%ZA_ARCH% /out:"%ZA_OUTPUT%\za_binding_test.exe" "%~dp0ZaProtocolNative.cs" "%ZA_ROOT%\tests\dotnet\NativeSmoke.cs"
if errorlevel 1 exit /b 2
"%ZA_OUTPUT%\za_binding_test.exe"
exit /b %ERRORLEVEL%
