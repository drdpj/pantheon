@echo off
rem Starts Pantheon in QEMU, with a copy of Acorn's disc, and one with the examples. The copies are
rem kept, with what you change.
rem usage: try.cmd [OPTIONS FOR QEMU]
setlocal
if not defined QEMU set QEMU=C:\Program Files\qemu\qemu-system-i386.exe
set BUILT=%~dp0..\build\pantheon
if not exist "%BUILT%\disc.dat" copy "%~dp0..\decompile\discs\panos-1.40.dat" "%BUILT%\disc.dat" >nul
if not exist "%BUILT%\work.img" copy "%BUILT%\examples.img" "%BUILT%\work.img" >nul
start "" "%QEMU%" -name Pantheon -m 256 -kernel "%BUILT%\usual\pantheon.bin" -drive "file=%BUILT%\disc.dat,format=raw,if=ide" -drive "file=%BUILT%\work.img,format=raw,if=ide" %*
