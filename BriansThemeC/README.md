# Brian's Theme — Native C

A small native Windows desktop version of Brian's Theme, built with the Win32 API. The original C# project in the repository is separate and unchanged.

## Requirements

- Windows 10 or later
- Visual Studio Code
- Visual Studio 2022 Build Tools or Visual Studio with **Desktop development with C++**, the MSVC x64 tools, and a Windows SDK

No third-party libraries are used. The C compiler and Windows SDK are only needed to build; do not install anything if they are already available.

## Open and build in VS Code

1. Open this `BriansThemeC` folder in Visual Studio Code.
2. Run **Terminal: Run Build Task** (or press `Ctrl+Shift+B`).
3. Run `BrianTheme.exe` from this folder.

The task runs `build.bat`, which locates Visual Studio's MSVC installation and initializes its x64 compiler environment. To build manually, open a Visual Studio Developer Command Prompt in this folder and run:

```bat
cl.exe /nologo /TC /W4 /O2 /DUNICODE /D_UNICODE main.c /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib comdlg32.lib advapi32.lib /OUT:BrianTheme.exe
```

## Using the app

- Press **Enter** on the title screen to start the branching-line animation.
- Press **Escape** to return to the title.
- Open **Settings > Preferences** to change the light/dark colors, choose whether to follow the Windows app theme, and adjust animation timing.
- Preferences are saved to `%APPDATA%\BriansThemeC\settings.ini`.
