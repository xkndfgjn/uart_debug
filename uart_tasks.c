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
extern uint32_t get_system_tick(void); // 获取系统时间戳

// 接收缓冲区
static uint8_t rx_buffer[MAX_PACKET_SIZE * 2]; // 增大缓冲区以支持多包处理
static uint16_t rx_buffer_index = 0;
static uint32_t last_receive_time = 0; // 最后接收时间，用于超时检测

// 接收超时时间（毫秒）
#define RX_TIMEOUT_MS 100

/**
 * @brief 处理接收缓冲区中的所有完整包
 * @return 处理的包数量
 */
static int process_complete_packets(void)
{
    int processed_count = 0;
    uint16_t offset = 0;
    
    while (offset < rx_buffer_index) {
        // 检查剩余数据是否足够包含包头
        if (rx_buffer_index - offset < 2) {
            break;
        }
        
        // 查找包头标识
        uint16_t flag = (rx_buffer[offset] << 8) | rx_buffer[offset + 1];
        if (flag != PROTOCOL_FLAG) {
            // 包头不正确，向前移动一个字节继续查找
            offset++;
            continue;
        }
        
        // 检查是否有足够的数据包含长度字段
        if (rx_buffer_index - offset < 4) {
            break;
        }
        
        // 解析长度字段
        uint16_t length = (rx_buffer[offset + 2] << 8) | rx_buffer[offset + 3];
        uint16_t expected_packet_size = PROTOCOL_HEADER_SIZE + length;
        
        // 检查长度是否合法
        if (length > MAX_PAYLOAD_SIZE) {
            // 长度非法，跳过这个字节继续查找
            offset++;
            continue;
        }
        
        // 检查是否有完整的包
        if (rx_buffer_index - offset < expected_packet_size) {
            // 数据不够，等待更多数据
            break;
        }
        
        // 解析协议包
        uart_protocol_t packet;
        protocol_result_t result = parse_protocol_packet(&rx_buffer[offset], expected_packet_size, &packet);
        
        if (result == PROTOCOL_OK) {
            // 将解析成功的包发送到业务处理队列
            if (xQueueSend(g_uart_framework.business_queue, &packet, 0) != pdTRUE) {
                // 队列满，丢弃包
                printf("Business queue full, packet dropped\n");
            } else {
                processed_count++;
                printf("Packet processed: MainID=0x%04X, SubID=0x%04X, Seq=%d\n", 
                       packet.mainId, packet.subId, packet.seq);
            }
        } else {
            printf("Protocol parse error: %d at offset %d\n", result, offset);
        }
        
        // 移动到下一个可能的包位置
        offset += expected_packet_size;
    }
    
    // 移除已处理的数据
    if (offset > 0) {
        if (offset >= rx_buffer_index) {
            // 所有数据都已处理
            rx_buffer_index = 0;
        } else {
            // 移动剩余数据到缓冲区开头
            memmove(rx_buffer, rx_buffer + offset, rx_buffer_index - offset);
            rx_buffer_index -= offset;
        }
    }
    
    return processed_count;
}

/**
 * @brief 串口接收任务
 * @param pvParameters 任务参数
 */
void uart_receive_task(void* pvParameters)
{
    uint8_t byte;
    uint32_t current_time;
    
    // 初始化接收时间
    last_receive_time = get_system_tick();
    
    while (1) {
        current_time = get_system_tick();
        
        // 检查接收超时
        if (rx_buffer_index > 0 && (current_time - last_receive_time) > RX_TIMEOUT_MS) {
            printf("RX timeout, clearing buffer (had %d bytes)\n", rx_buffer_index);
            rx_buffer_index = 0;
            last_receive_time = current_time;
        }
        
        // 从串口读取一个字节
        if (uart_read_byte(&byte) == 0) {
            // 防止缓冲区溢出
            if (rx_buffer_index >= sizeof(rx_buffer)) {
                printf("RX buffer overflow, clearing buffer\n");
                rx_buffer_index = 0;
            }
            
            // 存储接收到的字节
            rx_buffer[rx_buffer_index++] = byte;
            last_receive_time = current_time;
            
            // 尝试处理缓冲区中的完整包
            int processed = process_complete_packets();
            if (processed > 0) {
                printf("Processed %d packet(s)\n", processed);
            }
        }
        
        // 定期处理缓冲区中可能的完整包（即使没有新数据）
        if (rx_buffer_index > 0) {
            process_complete_packets();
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
