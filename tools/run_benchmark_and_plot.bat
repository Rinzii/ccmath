@echo off
wsl.exe --cd "%~dp0.." --exec bash tools/run_benchmark_and_plot.sh %*
exit /b %ERRORLEVEL%
