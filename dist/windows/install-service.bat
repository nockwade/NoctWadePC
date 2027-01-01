@echo off
rem Installs NoctWadePC as a Windows service that runs headless as LocalSystem. From an elevated prompt:
rem   install-service.bat ["C:\Program Files\NoctWadePC\NoctWadePC.exe"]
rem The service runs as SYSTEM, so NoctWadePC.exe must sit in a folder only administrators can write:
rem install NoctWadePC for all users (Program Files), not for one user under AppData.
setlocal

set "EXE=%~1"
if not defined EXE set "EXE=%ProgramFiles%\NoctWadePC\NoctWadePC.exe"
if not exist "%EXE%" (
    echo NoctWadePC.exe not found: "%EXE%"
    exit /b 1
)
fltmc >nul 2>&1 || (
    echo Run this from an elevated Command Prompt.
    exit /b 1
)
sc.exe query NoctWadePC >nul 2>&1 && (
    echo The NoctWadePC service already exists; run uninstall-service.bat first.
    exit /b 1
)

rem No --data-dir: in service mode NoctWadePC uses ProgramData\NoctWadePC and creates it for SYSTEM and Administrators only.
sc.exe create NoctWadePC binPath= "\"%EXE%\" --headless --service" start= delayed-auto obj= LocalSystem DisplayName= "NoctWadePC (headless)" || exit /b 1
sc.exe description NoctWadePC "NoctWadePC proxy manager without a window; manage it with noctwadectl."
rem A crash or any non-zero exit (75: restart requested) restarts the service; the failure count resets after a day.
sc.exe failure NoctWadePC reset= 86400 actions= restart/3000/restart/10000/restart/60000
sc.exe failureflag NoctWadePC 1
sc.exe start NoctWadePC
