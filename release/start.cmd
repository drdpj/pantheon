@echo off
rem Starts Pantheon in QEMU, with the discs beside this. What you change on them is kept.
rem usage: start.cmd [OPTIONS FOR QEMU]
cd /d "%~dp0"
if not defined QEMU set QEMU=%ProgramFiles%\qemu\qemu-system-i386.exe
if not exist "%QEMU%" (
    echo QEMU is not there: %QEMU%
    echo Get it from https://www.qemu.org/download/ or set QEMU to where it is.
    pause
    exit /b 1
)
start "" "%QEMU%" -name Pantheon -m 256 -kernel pantheon.bin -drive file=panos.dat,format=raw,if=ide -drive file=work.img,format=raw,if=ide -drive file=own.img,format=raw,if=ide -drive file=pcc.img,format=raw,if=ide %*
