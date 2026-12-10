@echo off
setlocal
pushd "%~dp0" || exit /b 1
runtime\node.exe windows\launch.mjs %*
set "result=%errorlevel%"
popd
if not "%result%"=="0" pause
exit /b %result%
