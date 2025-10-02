# UART Communication Framework Makefile
# 这是一个示例Makefile，需要根据具体的编译环境进行调整

# 编译器设置
CC = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy
SIZE = arm-none-eabi-size

# 项目名称
PROJECT = uart_framework

# 源文件
SOURCES = \
    main_example.c \
    uart_protocol.c \
    uart_tasks.c \
    command_handlers.c \
    uart_hardware_example.c

# 头文件路径
INCLUDES = \
    -I. \
    -IFreeRTOS/Source/include \
    -IFreeRTOS/Source/portable/GCC/ARM_CM4F \
    -ICMSIS/Include

# 编译选项
CFLAGS = \
    -mcpu=cortex-m4 \
    -mthumb \
    -mfpu=fpv4-sp-d16 \
    -mfloat-abi=hard \
    -Wall \
    -Wextra \
    -Werror \
    -std=c99 \
    -O2 \
    -g3 \
    -DUSE_HAL_DRIVER \
    -DSTM32F407xx

# 链接选项
LDFLAGS = \
    -mcpu=cortex-m4 \
    -mthumb \
    -mfpu=fpv4-sp-d16 \
    -mfloat-abi=hard \
    -specs=nano.specs \
    -T$(LDSCRIPT) \
    -Wl,-Map=$(BUILD_DIR)/$(PROJECT).map,--cref \
    -Wl,--gc-sections

# 构建目录
BUILD_DIR = build

# 目标文件
OBJECTS = $(SOURCES:%.c=$(BUILD_DIR)/%.o)

# 默认目标
all: $(BUILD_DIR)/$(PROJECT).elf $(BUILD_DIR)/$(PROJECT).hex $(BUILD_DIR)/$(PROJECT).bin

# 创建构建目录
$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

# 编译源文件
$(BUILD_DIR)/%.o: %.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

# 链接生成ELF文件
$(BUILD_DIR)/$(PROJECT).elf: $(OBJECTS)
	$(CC) $(OBJECTS) $(LDFLAGS) -o $@
	$(SIZE) $@

# 生成HEX文件
$(BUILD_DIR)/$(PROJECT).hex: $(BUILD_DIR)/$(PROJECT).elf
	$(OBJCOPY) -O ihex $< $@

# 生成BIN文件
$(BUILD_DIR)/$(PROJECT).bin: $(BUILD_DIR)/$(PROJECT).elf
	$(OBJCOPY) -O binary -S $< $@

# 清理
clean:
	rm -rf $(BUILD_DIR)

# 重新构建
rebuild: clean all

# 调试信息
debug:
	@echo "Sources: $(SOURCES)"
	@echo "Objects: $(OBJECTS)"
	@echo "Includes: $(INCLUDES)"
	@echo "CFLAGS: $(CFLAGS)"

# 代码格式化（需要安装clang-format）
format:
	clang-format -i *.c *.h

# 静态分析（需要安装cppcheck）
analyze:
	cppcheck --enable=all --std=c99 $(SOURCES)

# 文档生成（需要安装doxygen）
docs:
	doxygen Doxyfile

.PHONY: all clean rebuild debug format analyze docs
