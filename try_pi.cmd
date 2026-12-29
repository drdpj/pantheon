@echo off
rem Starts Pantheon in QEMU as a Raspberry Pi 3, or a Pi Zero, with a copy of Acorn's disc on its
rem memory card. The copy is kept, with what you change.
rem The card has room for one of Pantheon's own discs: "pc:format 5 yes" makes it, as "pfs:".
rem usage: try_pi.cmd [zero] [OPTIONS FOR QEMU]
setlocal
if not defined QEMU_PI set QEMU_PI=C:\Program Files\qemu\qemu-system-aarch64.exe
set BUILT=%~dp0..\build\pantheon
set MACHINE=raspi3b
set KERNEL=%BUILT%\pi64\usual\pantheon.bin
set OPTIONS=%*
if /i not "%~1"=="zero" goto start
set MACHINE=raspi0
rem QEMU puts a flat 32-bit file in the wrong place, so this is the whole ELF file.
set KERNEL=%BUILT%\pi32\usual\pantheon.exe
set OPTIONS=%2 %3 %4 %5 %6 %7 %8 %9
:start
if not exist "%BUILT%\card-own.img" copy "%BUILT%\examples_card.img" "%BUILT%\card-own.img" >nul
start "" "%QEMU_PI%" -name Pantheon -M %MACHINE% -kernel "%KERNEL%" -device usb-kbd -device usb-tablet -drive "file=%BUILT%\card-own.img,format=raw,if=sd" %OPTIONS%
