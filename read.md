### 串口通信框架
- 实现一个嵌入式通信框架运行在FreeRTOS上，实现一个串口通信，包括串口协议的接收和发送和协议的逻辑处理，要求接收协议一个在一个FreeRTOS任务，发送协议一个FreeRTOS任务，业务逻辑处理在一个FreeRTOS任务

### 串口通信协议定义如下
- 包头标识 flag 2字节 0xFAFB
- 包体长度 length 2字节 
- 命令主码 mianId 2字节
- 命令子码 subId 2字节 
- 协议序列号 seq 2字节
- 协议内容 payload 字节数组
- 协议校验码 checksum 1字节

###  框架封装要求
- 协议接收使用命令码注册handler机制
- 发送协议封装为不同的协议发送函数

### 协议定义

## 打开LED灯协议体定义 (已完成)
**命令码**: CMD_LED_CONTROL (0x0001) + SUBCMD_LED_BLINK_CONTROL (0x0002)
**协议结构**:
- 打开LED时长 2字节 单位毫秒 (duration_ms)
- 打开LED间隔 2字节 单位毫秒 (interval_ms)  
- LED闪烁方式 1字节 (blink_mode)
  - 0x01: 普通闪烁 (LED_BLINK_MODE_NORMAL)
  - 0x02: 流水灯效果 (LED_BLINK_MODE_FLOWING)

**发送函数**: `uart_send_led_blink_control(duration_ms, interval_ms, blink_mode)`

## 播放指定的音频文件 (已完成)
**命令码**: CMD_AUDIO_CONTROL (0x0002) + SUBCMD_AUDIO_PLAY_FILE (0x0001)
**协议结构**:
- 音频格式 1字节 (audio_format)
  - 0x01: MP3格式 (AUDIO_FORMAT_MP3)
  - 0x02: WAV格式 (AUDIO_FORMAT_WAV)
  - 0x03: OGG格式 (AUDIO_FORMAT_OGG)
- 音频路径长度 1字节 (path_length)
- 音频路径 变长字段 (audio_path)

**发送函数**: 
- `uart_send_audio_play(file_path)` - 兼容模式
- `uart_send_audio_play_with_format(audio_format, file_path)` - 带格式

## 粘包处理机制 (已完善)

### 改进的粘包处理特性：
1. **多包处理能力**: 一次可以处理接收缓冲区中的多个完整包
2. **智能包头同步**: 自动查找和同步到正确的包头标识
3. **接收超时机制**: 防止半包长时间占用缓冲区（超时时间：100ms）
4. **缓冲区溢出保护**: 防止缓冲区溢出导致系统崩溃
5. **错误恢复机制**: 遇到错误包时能够正确恢复并继续处理

### 处理流程：
1. 逐字节接收数据到缓冲区
2. 实时检测接收超时，清理半包数据
3. 在缓冲区中查找包头标识(0xFAFB)
4. 验证包长度字段的合法性
5. 检测完整包并进行解析
6. 处理多个连续的完整包
7. 移除已处理的数据，保留未完成的包数据

### 关键函数：
- `process_complete_packets()`: 处理缓冲区中所有完整包
- `uart_receive_task()`: 改进的接收任务，支持超时和多包处理

## 字节对齐安全性 (已修复)

### 问题描述：
原始实现中使用强制类型转换`(audio_play_control_t*)packet->payload`存在字节对齐风险，可能导致：
- 在某些架构上访问未对齐的内存
- 结构体padding导致的数据错位
- 大小端序问题

### 解决方案：
1. **逐字节解析**: 避免结构体强转，改用逐字节读取
2. **显式字节序处理**: 明确使用大端序进行多字节数据传输
3. **安全边界检查**: 增强长度验证和缓冲区边界检查

### 修复的协议解析：
```c
// LED闪烁控制 - 安全解析
uint16_t duration_ms = (packet->payload[0] << 8) | packet->payload[1];  // 大端序
uint16_t interval_ms = (packet->payload[2] << 8) | packet->payload[3];  // 大端序
uint8_t blink_mode = packet->payload[4];

// 音频播放控制 - 安全解析
uint8_t audio_format = packet->payload[0];
uint8_t path_length = packet->payload[1];
memcpy(file_path, &packet->payload[2], path_length);
```
