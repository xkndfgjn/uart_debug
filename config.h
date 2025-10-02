#ifndef CONFIG_H
#define CONFIG_H

/**
 * @file config.h
 * @brief 串口通信框架配置文件
 * 
 * 用户可以通过修改此文件来配置框架的行为
 */

// 是否使用FreeRTOS
// 定义此宏以启用FreeRTOS支持，注释掉则使用模拟实现
// #define USE_FREERTOS

// 协议配置
#define PROTOCOL_FLAG           0xFAFB      // 包头标识
#define MAX_PAYLOAD_SIZE        256         // 最大载荷大小
#define MAX_HANDLERS            16          // 最大命令处理器数量

// 队列配置
#define RX_QUEUE_SIZE           10          // 接收队列大小
#define TX_QUEUE_SIZE           10          // 发送队列大小
#define BUSINESS_QUEUE_SIZE     20          // 业务队列大小

// 任务配置
#define UART_RX_TASK_PRIORITY   3           // 接收任务优先级
#define UART_TX_TASK_PRIORITY   2           // 发送任务优先级
#define UART_BIZ_TASK_PRIORITY  1           // 业务任务优先级

#define UART_RX_STACK_SIZE      (configMINIMAL_STACK_SIZE * 2)
#define UART_TX_STACK_SIZE      (configMINIMAL_STACK_SIZE * 2)
#define UART_BIZ_STACK_SIZE     (configMINIMAL_STACK_SIZE * 3)

// 超时配置
#define QUEUE_SEND_TIMEOUT_MS   100         // 队列发送超时时间
#define MUTEX_TAKE_TIMEOUT_MS   1000        // 互斥锁获取超时时间

// 调试配置
#define ENABLE_DEBUG_PRINT      1           // 启用调试打印
#define ENABLE_PROTOCOL_STATS   1           // 启用协议统计

#if ENABLE_DEBUG_PRINT
#define DEBUG_PRINT(fmt, ...) printf("[DEBUG] " fmt "\n", ##__VA_ARGS__)
#else
#define DEBUG_PRINT(fmt, ...)
#endif

// 硬件配置
#define UART_BAUDRATE           115200      // 串口波特率
#define UART_DATA_BITS          8           // 数据位
#define UART_STOP_BITS          1           // 停止位
#define UART_PARITY             0           // 校验位 (0=无, 1=奇, 2=偶)

// 错误处理配置
#define ENABLE_ERROR_RECOVERY   1           // 启用错误恢复
#define MAX_RETRY_COUNT         3           // 最大重试次数

#endif // CONFIG_H
