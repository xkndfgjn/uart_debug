@echo off
REM 串口通信框架测试编译脚本 (Windows版本)
REM 用于在没有FreeRTOS的环境下测试编译

echo Building UART Communication Framework (Test Mode)...

REM 编译器设置 (需要安装MinGW或其他GCC编译器)
set CC=gcc
set CFLAGS=-Wall -Wextra -std=c99 -O2 -g
set INCLUDES=-I.

REM 源文件
set SOURCES=uart_protocol.c uart_tasks.c command_handlers.c uart_hardware_example.c main_example.c

REM 输出文件
set OUTPUT=uart_framework_test.exe

REM 编译
echo Compiling...
%CC% %CFLAGS% %INCLUDES% %SOURCES% -o %OUTPUT%

if %ERRORLEVEL% equ 0 (
    echo Build successful! Executable: %OUTPUT%
    echo Run with: %OUTPUT%
) else (
    echo Build failed!
    exit /b 1
)
