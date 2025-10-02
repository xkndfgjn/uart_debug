#include "uart_protocol.h"
#include <stdio.h>
#include <string.h>

// 如果没有FreeRTOS，提供模拟实现
#ifndef USE_FREERTOS
int xQueueReceive(QueueHandle_t queue, void* buffer, uint32_t timeout) {
    (void)queue; (void)buffer; (void)timeout;
    return pdTRUE; // 模拟成功
}

int xSemaphoreTake(SemaphoreHandle_t sem, uint32_t timeout) {
    (void)sem; (void)timeout;
    return pdTRUE; // 模拟成功
}

void xSemaphoreGive(SemaphoreHandle_t sem) {
    (void)sem;
}

void vTaskDelay(uint32_t ticks) {
    (void)ticks;
}

QueueHandle_t xQueueCreate(uint32_t length, uint32_t item_size) {
    (void)length; (void)item_size;
    return (QueueHandle_t)1; // 返回非空指针
}

SemaphoreHandle_t xSemaphoreCreateMutex(void) {
    return (SemaphoreHandle_t)1; // 返回非空指针
}

BaseType_t xTaskCreate(void (*task_func)(void*), const char* name, 
                      uint32_t stack_size, void* params, 
                      uint32_t priority, TaskHandle_t* handle) {
    (void)task_func; (void)name; (void)stack_size; 
    (void)params; (void)priority; (void)handle;
    return pdPASS; // 模拟成功
}

int xQueueSend(QueueHandle_t queue, const void* item, uint32_t timeout) {
    (void)queue; (void)item; (void)timeout;
    return pdTRUE; // 模拟成功
}
#else
// 声明外部FreeRTOS函数
extern int xQueueSend(QueueHandle_t queue, const void* item, uint32_t timeout);
#endif

#ifndef USE_FREERTOS
// 在非FreeRTOS模式下的其他函数实现
#endif

// 声明process_received_packet函数
protocol_result_t process_received_packet(const uart_protocol_t* packet);

// 假设的UART硬件接口函数（需要根据具体硬件实现）
extern int uart_read_byte(uint8_t* byte);
extern int uart_write_bytes(const uint8_t* buffer, uint16_t length);
extern void uart_hardware_init(void);

// 接收缓冲区
static uint8_t rx_buffer[MAX_PACKET_SIZE];
static uint16_t rx_buffer_index = 0;

/**
 * @brief 串口接收任务
 * @param pvParameters 任务参数
 */
void uart_receive_task(void* pvParameters)
{
    uint8_t byte;
    uart_protocol_t packet;
    
    while (1) {
        // 从串口读取一个字节
        if (uart_read_byte(&byte) == 0) {
            rx_buffer[rx_buffer_index++] = byte;
            
            // 防止缓冲区溢出
            if (rx_buffer_index >= MAX_PACKET_SIZE) {
                rx_buffer_index = 0;
                continue;
            }
            
            // 检查是否接收到完整的包头
            if (rx_buffer_index >= 2) {
                uint16_t flag = (rx_buffer[0] << 8) | rx_buffer[1];
                if (flag != PROTOCOL_FLAG) {
                    // 包头不正确，重新同步
                    memmove(rx_buffer, rx_buffer + 1, rx_buffer_index - 1);
                    rx_buffer_index--;
                    continue;
                }
            }
            
            // 检查是否接收到长度字段
            if (rx_buffer_index >= 4) {
                uint16_t length = (rx_buffer[2] << 8) | rx_buffer[3];
                uint16_t expected_packet_size = PROTOCOL_HEADER_SIZE + length;
                
                // 检查长度是否合法
                if (length > MAX_PAYLOAD_SIZE) {
                    rx_buffer_index = 0;
                    continue;
                }
                
                // 检查是否接收到完整的包
                if (rx_buffer_index >= expected_packet_size) {
                    // 解析协议包
                    protocol_result_t result = parse_protocol_packet(rx_buffer, expected_packet_size, &packet);
                    
                    if (result == PROTOCOL_OK) {
                        // 将解析成功的包发送到业务处理队列
                        if (xQueueSend(g_uart_framework.business_queue, &packet, 0) != pdTRUE) {
                            // 队列满，丢弃包
                            printf("Business queue full, packet dropped\n");
                        }
                    } else {
                        printf("Protocol parse error: %d\n", result);
                    }
                    
                    // 重置接收缓冲区
                    rx_buffer_index = 0;
                }
            }
        }
        
        // 让出CPU时间
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

/**
 * @brief 串口发送任务
 * @param pvParameters 任务参数
 */
void uart_transmit_task(void* pvParameters)
{
    uart_protocol_t packet;
    uint8_t tx_buffer[MAX_PACKET_SIZE];
    uint16_t tx_buffer_len;
    
    while (1) {
        // 从发送队列获取待发送的包
        if (xQueueReceive(g_uart_framework.tx_queue, &packet, portMAX_DELAY) == pdTRUE) {
            // 获取发送互斥锁
            if (xSemaphoreTake(g_uart_framework.tx_mutex, pdMS_TO_TICKS(1000)) == pdTRUE) {
                // 序列化协议包
                serialize_protocol_packet(&packet, tx_buffer, &tx_buffer_len);
                
                // 发送数据
                if (uart_write_bytes(tx_buffer, tx_buffer_len) != 0) {
                    printf("UART transmit error\n");
                }
                
                // 释放发送互斥锁
                xSemaphoreGive(g_uart_framework.tx_mutex);
            } else {
                printf("Failed to acquire TX mutex\n");
            }
        }
    }
}

/**
 * @brief 业务逻辑处理任务
 * @param pvParameters 任务参数
 */
void uart_business_task(void* pvParameters)
{
    uart_protocol_t packet;
    
    while (1) {
        // 从业务处理队列获取待处理的包
        if (xQueueReceive(g_uart_framework.business_queue, &packet, portMAX_DELAY) == pdTRUE) {
            // 处理接收到的协议包
            protocol_result_t result = process_received_packet(&packet);
            
            if (result != PROTOCOL_OK) {
                printf("Command processing error: %d, MainID: 0x%04X, SubID: 0x%04X\n", 
                       result, packet.mainId, packet.subId);
            }
        }
    }
}

/**
 * @brief 初始化串口通信框架
 * @return 初始化结果
 */
protocol_result_t uart_framework_init(void)
{
    // 初始化全局框架结构
    memset(&g_uart_framework, 0, sizeof(uart_framework_t));
    
    // 创建队列
    g_uart_framework.rx_queue = xQueueCreate(10, sizeof(uart_protocol_t));
    g_uart_framework.tx_queue = xQueueCreate(10, sizeof(uart_protocol_t));
    g_uart_framework.business_queue = xQueueCreate(20, sizeof(uart_protocol_t));
    
    if (g_uart_framework.rx_queue == NULL || 
        g_uart_framework.tx_queue == NULL || 
        g_uart_framework.business_queue == NULL) {
        return PROTOCOL_ERROR_HANDLER_FAILED;
    }
    
    // 创建互斥锁
    g_uart_framework.tx_mutex = xSemaphoreCreateMutex();
    if (g_uart_framework.tx_mutex == NULL) {
        return PROTOCOL_ERROR_HANDLER_FAILED;
    }
    
    // 初始化串口硬件
    uart_hardware_init();
    
    // 创建任务
    BaseType_t result;
    
    result = xTaskCreate(uart_receive_task, 
                        "UART_RX", 
                        configMINIMAL_STACK_SIZE * 2, 
                        NULL, 
                        tskIDLE_PRIORITY + 3, 
                        &g_uart_framework.rx_task_handle);
    if (result != pdPASS) {
        return PROTOCOL_ERROR_HANDLER_FAILED;
    }
    
    result = xTaskCreate(uart_transmit_task, 
                        "UART_TX", 
                        configMINIMAL_STACK_SIZE * 2, 
                        NULL, 
                        tskIDLE_PRIORITY + 2, 
                        &g_uart_framework.tx_task_handle);
    if (result != pdPASS) {
        return PROTOCOL_ERROR_HANDLER_FAILED;
    }
    
    result = xTaskCreate(uart_business_task, 
                        "UART_BIZ", 
                        configMINIMAL_STACK_SIZE * 3, 
                        NULL, 
                        tskIDLE_PRIORITY + 1, 
                        &g_uart_framework.business_task_handle);
    if (result != pdPASS) {
        return PROTOCOL_ERROR_HANDLER_FAILED;
    }
    
    // 初始化序列号计数器
    g_uart_framework.seq_counter = 0;
    
    printf("UART communication framework initialized successfully\n");
    return PROTOCOL_OK;
}
