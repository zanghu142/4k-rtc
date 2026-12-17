@echo off
setlocal

set BUILD_DIR=%cd%\build
set INSTALL_DIR=%cd%\install
set ENABLE_CUDA=%RTC_ENABLE_CUDA%

if "%ENABLE_CUDA%"=="" set ENABLE_CUDA=n

if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"
if not exist "%INSTALL_DIR%" mkdir "%INSTALL_DIR%"

rem Install xmake dependencies declared in xmake.lua (including Asio)
xmake require -y || goto :error

xmake f -vy -m release --builddir="%BUILD_DIR%" --enable_cuda=%ENABLE_CUDA% || goto :error
xmake b -j 12 rtc_console || goto :error
if exist "%BUILD_DIR%\runtime\release\*.exe" for %%F in ("%BUILD_DIR%\runtime\release\*.exe") do if /I not "%%~nxF"=="rtc_console.exe" del /q "%%~fF"
xmake install -o "%INSTALL_DIR%" rtc_console || goto :error

if exist "%INSTALL_DIR%\bin\signaling-server.exe" del /q "%INSTALL_DIR%\bin\signaling-server.exe"

endlocal
exit /b 0

:error
set ERR=%ERRORLEVEL%
endlocal & exit /b %ERR%
