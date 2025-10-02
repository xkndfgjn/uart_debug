#!/bin/bash

# 串口通信框架测试编译脚本
# 用于在没有FreeRTOS的环境下测试编译

echo "Building UART Communication Framework (Test Mode)..."

# 编译器设置
CC=gcc
CFLAGS="-Wall -Wextra -std=c99 -O2 -g"
INCLUDES="-I."

# 源文件
SOURCES="uart_protocol.c uart_tasks.c command_handlers.c uart_hardware_example.c main_example.c"

# 输出文件
OUTPUT="uart_framework_test"

# 编译
echo "Compiling..."
$CC $CFLAGS $INCLUDES $SOURCES -o $OUTPUT

if [ $? -eq 0 ]; then
    echo "Build successful! Executable: $OUTPUT"
    echo "Run with: ./$OUTPUT"
else
    echo "Build failed!"
    exit 1
fi
