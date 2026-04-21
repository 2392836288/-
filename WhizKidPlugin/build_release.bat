@echo off
setlocal

set "SCRIPT_DIR=%~dp0"
set "PS_SCRIPT=%SCRIPT_DIR%build_whizkid.ps1"

if not exist "%PS_SCRIPT%" (
  echo [ERROR] Missing script: "%PS_SCRIPT%"
  echo.
  exit /b 1
)

echo [INFO] Building WhizKidPlugin (Release^|x64^|Rebuild)...
powershell -NoProfile -ExecutionPolicy Bypass -File "%PS_SCRIPT%" -Configuration Release -Platform x64 -Target Rebuild
set "EXIT_CODE=%ERRORLEVEL%"
echo.

if not "%EXIT_CODE%"=="0" (
  echo [FAILED] Build failed with exit code %EXIT_CODE%.
  exit /b %EXIT_CODE%
)

echo [OK] Build completed successfully.
exit /b 0
