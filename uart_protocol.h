#ifndef UART_PROTOCOL_H
#define UART_PROTOCOL_H

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "config.h"

// FreeRTOS includes (需要根据实际FreeRTOS安装路径调整)
#ifdef USE_FREERTOS
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#else
// 如果没有FreeRTOS，定义基本类型
typedef void* QueueHandle_t;
typedef void* SemaphoreHandle_t;
typedef void* TaskHandle_t;
typedef uint32_t TickType_t;
typedef int BaseType_t;
#define pdTRUE 1
#define pdFALSE 0
#define pdPASS 1
#define pdMS_TO_TICKS(ms) (ms)
#define portMAX_DELAY 0xFFFFFFFF
#define configMINIMAL_STACK_SIZE 128
#define tskIDLE_PRIORITY 0
#endif

// 协议常量定义
#define PROTOCOL_FLAG           0xFAFB      // 包头标识
#define PROTOCOL_HEADER_SIZE    11          // 协议头大小（不包括payload）
#define MAX_PAYLOAD_SIZE        256         // 最大payload大小
#define MAX_PACKET_SIZE         (PROTOCOL_HEADER_SIZE + MAX_PAYLOAD_SIZE)
#define MAX_HANDLERS            16          // 最大命令处理器数量

// 命令码定义
#define CMD_LED_CONTROL         0x0001      // LED控制主命令码
#define CMD_AUDIO_CONTROL       0x0002      // 音频控制主命令码

#define SUBCMD_LED_SET_BRIGHTNESS   0x0001  // LED设置亮度子命令
#define SUBCMD_AUDIO_PLAY_FILE      0x0001  // 音频播放文件子命令

// 协议结构体定义
typedef struct {
    uint16_t flag;          // 包头标识 0xFAFB
    uint16_t length;        // 包体长度
    uint16_t mainId;        // 命令主码
    uint16_t subId;         // 命令子码
    uint16_t seq;           // 协议序列号
    uint8_t payload[MAX_PAYLOAD_SIZE];  // 协议内容
    uint8_t checksum;       // 协议校验码
} uart_protocol_t;

// 协议处理结果
typedef enum {
    PROTOCOL_OK = 0,
    PROTOCOL_ERROR_INVALID_FLAG,
    PROTOCOL_ERROR_INVALID_LENGTH,
    PROTOCOL_ERROR_INVALID_CHECKSUM,
    PROTOCOL_ERROR_NO_HANDLER,
    PROTOCOL_ERROR_HANDLER_FAILED
} protocol_result_t;

// 命令处理器函数类型
typedef protocol_result_t (*command_handler_t)(const uart_protocol_t* packet);

// 命令处理器注册结构
typedef struct {
    uint16_t mainId;
    uint16_t subId;
    command_handler_t handler;
} command_handler_entry_t;

// 串口通信框架结构
typedef struct {
    QueueHandle_t rx_queue;         // 接收队列
    QueueHandle_t tx_queue;         // 发送队列
    QueueHandle_t business_queue;   // 业务处理队列
    SemaphoreHandle_t tx_mutex;     // 发送互斥锁
    
    TaskHandle_t rx_task_handle;    // 接收任务句柄
    TaskHandle_t tx_task_handle;    // 发送任务句柄
    TaskHandle_t business_task_handle; // 业务任务句柄
    
    command_handler_entry_t handlers[MAX_HANDLERS];  // 命令处理器数组
    uint8_t handler_count;          // 已注册处理器数量
    
    uint16_t seq_counter;           // 序列号计数器
} uart_framework_t;

// 全局框架实例
extern uart_framework_t g_uart_framework;

// 函数声明
protocol_result_t uart_framework_init(void);
protocol_result_t uart_register_handler(uint16_t mainId, uint16_t subId, command_handler_t handler);
protocol_result_t uart_send_packet(uint16_t mainId, uint16_t subId, const uint8_t* payload, uint16_t payload_len);
uint8_t calculate_checksum(const uint8_t* data, uint16_t length);
protocol_result_t parse_protocol_packet(const uint8_t* buffer, uint16_t buffer_len, uart_protocol_t* packet);
void serialize_protocol_packet(const uart_protocol_t* packet, uint8_t* buffer, uint16_t* buffer_len);
protocol_result_t process_received_packet(const uart_protocol_t* packet);

// 任务函数声明
void uart_receive_task(void* pvParameters);
void uart_transmit_task(void* pvParameters);
void uart_business_task(void* pvParameters);

// 具体命令处理函数声明
protocol_result_t led_control_handler(const uart_protocol_t* packet);
protocol_result_t audio_control_handler(const uart_protocol_t* packet);

// 便利发送函数声明
protocol_result_t uart_send_led_brightness(uint8_t brightness);
protocol_result_t uart_send_audio_play(const char* file_path);

#endif // UART_PROTOCOL_H
