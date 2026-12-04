@echo off
setlocal

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo Visual Studio Installer's vswhere.exe was not found.
    echo Install the Visual Studio C++ Build Tools, including the MSVC x64 tools and Windows SDK.
    exit /b 1
)

for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSINSTALL=%%I"
if not defined VSINSTALL (
    echo No Visual Studio installation with the MSVC x64 C++ tools was found.
    echo Install the Visual Studio C++ Build Tools and Windows SDK, then try again.
    exit /b 1
)

call "%VSINSTALL%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 1

pushd "%~dp0"
cl.exe /nologo /TC /W4 /O2 /DUNICODE /D_UNICODE main.c /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib comdlg32.lib advapi32.lib /OUT:BrianTheme.exe
set "BUILD_RESULT=%ERRORLEVEL%"
popd
exit /b %BUILD_RESULT%
