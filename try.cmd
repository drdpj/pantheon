@echo off
rem Starts Pantheon in QEMU, with a copy of Acorn's disc. The copy is kept, with what you change.
rem usage: try.cmd [OPTIONS FOR QEMU]
setlocal
if not defined QEMU set QEMU=C:\Program Files\qemu\qemu-system-i386.exe
set BUILT=%~dp0..\build\pantheon
if not exist "%BUILT%\disc.dat" copy "%~dp0..\decompile\discs\panos-1.40.dat" "%BUILT%\disc.dat" >nul
start "" "%QEMU%" -name Pantheon -m 256 -kernel "%BUILT%\usual\pantheon.bin" -drive "file=%BUILT%\disc.dat,format=raw,if=ide" %*
