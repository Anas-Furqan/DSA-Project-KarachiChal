@echo off
rem copies the clean demo accounts (docs\DEMO_ACCOUNTS.md) back into data\
cd /d "%~dp0"
tasklist /FI "IMAGENAME eq karachichal.exe" 2>nul | find /I "karachichal.exe" >nul
if not errorlevel 1 (
    echo ERROR: stop the KarachiChal server first ^(Ctrl+C in its window^), otherwise it saves over the restored files.
    exit /b 1
)
copy /y data\demo\users.json data\ >nul
copy /y data\demo\drivers.json data\ >nul
copy /y data\demo\rides.json data\ >nul
copy /y data\demo\roads.json data\ >nul
copy /y data\demo\settings.json data\ >nul
echo demo data restored, start the server with build.bat run
