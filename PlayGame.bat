@echo off
rem Builds the game if needed, then starts it without opening the editor.
set UE=C:\UE_5.8\Engine
call "%UE%\Build\BatchFiles\Build.bat" CopsAndRobbersEditor Win64 Development -Project="%~dp0CopsAndRobbers.uproject" -WaitMutex -NoHotReloadFromIDE
if errorlevel 1 (
    pause
    exit /b 1
)
start "" "%UE%\Binaries\Win64\UnrealEditor.exe" "%~dp0CopsAndRobbers.uproject" -game -windowed -ResX=1600 -ResY=900
