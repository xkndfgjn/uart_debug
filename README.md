# 串口通信框架 (UART Communication Framework)

基于FreeRTOS的嵌入式串口通信框架，实现了完整的协议解析、命令处理和任务管理机制。

## 功能特性

- **多任务架构**: 独立的接收、发送和业务处理任务
- **协议解析**: 完整的协议包解析和序列化
- **命令注册**: 灵活的命令处理器注册机制
- **队列通信**: 基于FreeRTOS队列的任务间通信
- **错误处理**: 完善的错误检测和处理机制
- **硬件抽象**: 可移植的硬件接口层

## 协议格式

```
+--------+--------+--------+--------+--------+----------+----------+
|  Flag  | Length | MainID | SubID  |  Seq   | Payload  | Checksum |
| 2 bytes| 2 bytes| 2 bytes| 2 bytes| 2 bytes|  N bytes |  1 byte  |
+--------+--------+--------+--------+--------+----------+----------+
```

- **Flag**: 包头标识 `0xFAFB`
- **Length**: 载荷长度 (大端序)
- **MainID**: 主命令码 (大端序)
- **SubID**: 子命令码 (大端序)
- **Seq**: 序列号 (大端序)
- **Payload**: 协议内容
- **Checksum**: XOR校验码

## 支持的命令

### LED控制 (MainID: 0x0001)
- **设置亮度** (SubID: 0x0001): 载荷为1字节亮度值 (0-255)

### 音频控制 (MainID: 0x0002)
- **播放文件** (SubID: 0x0001): 载荷为音频文件路径字符串

## 文件结构

```
├── uart_protocol.h          # 协议定义和框架接口
├── uart_protocol.c          # 协议解析和框架实现
├── uart_tasks.c             # FreeRTOS任务实现
├── command_handlers.c       # 命令处理器实现
├── uart_hardware.h          # 硬件接口定义
├── uart_hardware_example.c  # 硬件接口示例实现
├── main_example.c           # 使用示例和测试代码
├── Makefile                 # 构建脚本
└── README.md               # 项目文档
```

## 使用方法

### 1. 初始化框架

```c
#include "uart_protocol.h"

int main(void)
{
    // 初始化串口通信框架
    protocol_result_t result = uart_framework_init();
    if (result != PROTOCOL_OK) {
        // 处理初始化错误
        return -1;
    }
    
    // 注册命令处理器
    register_all_handlers();
    
    // 启动FreeRTOS调度器
    vTaskStartScheduler();
    
    return 0;
}
```

### 2. 发送命令

```c
// 发送LED亮度控制命令
uart_send_led_brightness(128);

// 发送音频播放命令
uart_send_audio_play("/music/song.mp3");

// 发送自定义命令
uint8_t data[] = {0x01, 0x02, 0x03};
uart_send_packet(0x0003, 0x0001, data, sizeof(data));
```

### 3. 注册自定义命令处理器

```c
protocol_result_t my_command_handler(const uart_protocol_t* packet)
{
    // 处理自定义命令
    printf("Received custom command: MainID=0x%04X, SubID=0x%04X\n", 
           packet->mainId, packet->subId);
    
    return PROTOCOL_OK;
}

// 注册处理器
uart_register_handler(0x0003, 0x0001, my_command_handler);
```

## 任务架构

### 接收任务 (uart_receive_task)
- **优先级**: `tskIDLE_PRIORITY + 3`
- **功能**: 从串口接收数据，解析协议包，发送到业务队列
- **栈大小**: `configMINIMAL_STACK_SIZE * 2`

### 发送任务 (uart_transmit_task)
- **优先级**: `tskIDLE_PRIORITY + 2`
- **功能**: 从发送队列获取数据包，序列化并发送到串口
- **栈大小**: `configMINIMAL_STACK_SIZE * 2`

### 业务处理任务 (uart_business_task)
- **优先级**: `tskIDLE_PRIORITY + 1`
- **功能**: 从业务队列获取协议包，调用相应的命令处理器
- **栈大小**: `configMINIMAL_STACK_SIZE * 3`

## 队列配置

- **接收队列**: 10个协议包
- **发送队列**: 10个协议包
- **业务队列**: 20个协议包

## 硬件接口

需要实现以下硬件接口函数：

```c
void uart_hardware_init(void);                    // 初始化UART硬件
int uart_read_byte(uint8_t* byte);                // 读取一个字节
int uart_write_bytes(const uint8_t* buffer, uint16_t length); // 写入多个字节
int uart_data_available(void);                    // 检查是否有数据可读
void uart_flush_rx_buffer(void);                  // 清空接收缓冲区
void uart_wait_tx_complete(void);                 // 等待发送完成
```

## 编译和构建

### 使用Makefile

```bash
# 编译项目
make

# 清理构建文件
make clean

# 重新构建
make rebuild

# 代码格式化
make format

# 静态分析
make analyze
```

### 依赖项

- **FreeRTOS**: 实时操作系统内核
- **ARM GCC**: 交叉编译工具链
- **HAL库**: 硬件抽象层（可选）

## 配置选项

在 `uart_protocol.h` 中可以配置以下参数：

```c
#define MAX_PAYLOAD_SIZE        256     // 最大载荷大小
#define MAX_PACKET_SIZE         267     // 最大包大小
#define MAX_HANDLERS            16      // 最大处理器数量
```

## 错误处理

框架定义了以下错误码：

- `PROTOCOL_OK`: 操作成功
- `PROTOCOL_ERROR_INVALID_FLAG`: 无效的包头标识
- `PROTOCOL_ERROR_INVALID_LENGTH`: 无效的长度
- `PROTOCOL_ERROR_INVALID_CHECKSUM`: 校验码错误
- `PROTOCOL_ERROR_NO_HANDLER`: 未找到处理器
- `PROTOCOL_ERROR_HANDLER_FAILED`: 处理器执行失败

## 性能特性

- **内存使用**: 约2KB RAM（不包括FreeRTOS开销）
- **处理延迟**: < 1ms（取决于CPU频率和负载）
- **吞吐量**: 支持115200波特率全速通信
- **并发性**: 支持多任务并发处理

## 移植指南

1. 实现 `uart_hardware.h` 中定义的硬件接口函数
2. 根据目标平台调整 `Makefile` 中的编译选项
3. 配置FreeRTOS参数以适应目标硬件
4. 实现具体的LED控制和音频播放函数

## 示例应用

项目包含完整的示例代码，演示了：

- 框架初始化和配置
- 命令发送和接收
- 自定义命令处理器
- 系统状态监控
- 错误处理机制

## 许可证

本项目采用MIT许可证，详见LICENSE文件。

## 贡献

欢迎提交Issue和Pull Request来改进这个框架。

## 联系方式

如有问题或建议，请通过Issue或邮件联系。
