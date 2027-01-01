@echo off
setlocal
cd /d "%~dp0"
if not defined VCToolsInstallDir (
    for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
)
where cl >nul 2>nul || (echo Open the x64 Native Tools Command Prompt to build Meditations. & exit /b 1)
set "OUT=..\build\cpp"
set "CHECKS=%OUT%\maintenance.obj %OUT%\dashboard.obj %OUT%\duplicates.obj %OUT%\warnings.obj"
set "CHECKS=%CHECKS% %OUT%\discovery.obj %OUT%\meaning.obj %OUT%\replace.obj %OUT%\access.obj %OUT%\search.obj"
set "IM=deps\imgui"
if not exist "%OUT%" mkdir "%OUT%"
set "FLAGS=/nologo /std:c++20 /EHsc /O2 /MT /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_WIN32_WINNT=0x0A00 /DIMGUI_USER_CONFIG=\"config.h\" /I. /I%IM% /I%IM%\backends"
set "LIBS=user32.lib gdi32.lib opengl32.lib ole32.lib windowscodecs.lib shell32.lib comdlg32.lib dwmapi.lib imm32.lib winsqlite3.lib advapi32.lib bcrypt.lib"
if /I "%1"=="quick" goto app
if /I "%1"=="test" goto test
cl %FLAGS% /Fo%OUT%\ /MP4 /c %IM%\imgui.cpp %IM%\imgui_draw.cpp %IM%\imgui_tables.cpp %IM%\imgui_widgets.cpp %IM%\misc\cpp\imgui_stdlib.cpp %IM%\backends\imgui_impl_win32.cpp %IM%\backends\imgui_impl_opengl2.cpp wiki.cpp tiddlywiki.cpp || exit /b 1
if /I "%1"=="core" exit /b 0
:app
rc /nologo /fo %OUT%\meditations.res meditations.rc || exit /b 1
cl %FLAGS% /Fo%OUT%\ /MP4 /c main.cpp reader.cpp app.cpp fields.cpp tabs.cpp maintenance.cpp dashboard.cpp duplicates.cpp warnings.cpp discovery.cpp meaning.cpp replace.cpp access.cpp search.cpp commands.cpp || exit /b 1
link /nologo /SUBSYSTEM:CONSOLE /OUT:%OUT%\MeditationsWiki.exe %OUT%\commands.obj %OUT%\access.obj %OUT%\search.obj %OUT%\wiki.obj user32.lib ole32.lib winsqlite3.lib bcrypt.lib || exit /b 1
echo Built build\cpp\MeditationsWiki.exe
link /nologo /SUBSYSTEM:WINDOWS /OUT:%OUT%\Meditations.exe %CHECKS% %OUT%\main.obj %OUT%\app.obj %OUT%\reader.obj %OUT%\fields.obj %OUT%\tabs.obj %OUT%\wiki.obj %OUT%\tiddlywiki.obj %OUT%\imgui*.obj %OUT%\meditations.res %LIBS% || exit /b 1
echo Built build\cpp\Meditations.exe
if /I "%1"=="all" goto test
exit /b 0
:test
if not exist "%OUT%\check" mkdir "%OUT%\check"
cl %FLAGS% /DMEDITATIONS_CHECK /Fo%OUT%\test_main.obj /c main.cpp || exit /b 1
link /nologo /SUBSYSTEM:WINDOWS /OUT:%OUT%\check\MeditationsCheck.exe %CHECKS% %OUT%\test_main.obj %OUT%\app.obj %OUT%\reader.obj %OUT%\fields.obj %OUT%\tabs.obj %OUT%\wiki.obj %OUT%\tiddlywiki.obj %OUT%\imgui*.obj %OUT%\meditations.res %LIBS% || exit /b 1
