#include "uart_hardware.h"
#include "uart_protocol.h"
#include <stdio.h>
#include <time.h>

// 如果没有FreeRTOS，提供模拟实现
#ifndef USE_FREERTOS
uint32_t uxQueueMessagesWaiting(QueueHandle_t queue) {
    (void)queue;
    return 0; // 模拟队列为空
}

void vTaskDelay(uint32_t ticks) {
    (void)ticks;
}

QueueHandle_t xQueueCreate(uint32_t length, uint32_t item_size) {
    (void)length; (void)item_size;
    return (QueueHandle_t)1; // 返回非空指针
}

int xQueueReceive(QueueHandle_t queue, void* buffer, uint32_t timeout) {
    (void)queue; (void)buffer; (void)timeout;
    return pdTRUE; // 模拟成功
}

int xQueueSend(QueueHandle_t queue, const void* item, uint32_t timeout) {
    (void)queue; (void)item; (void)timeout;
    return pdTRUE; // 模拟成功
}
#endif

// 模拟UART硬件的示例实现
// 实际使用时需要替换为真实的硬件驱动代码

// 模拟接收缓冲区
static QueueHandle_t uart_rx_queue = NULL;
static QueueHandle_t uart_tx_queue = NULL;

/**
 * @brief 初始化UART硬件（示例实现）
 */
void uart_hardware_init(void)
{
    // 创建模拟的UART收发队列
    uart_rx_queue = xQueueCreate(256, sizeof(uint8_t));
    uart_tx_queue = xQueueCreate(256, sizeof(uint8_t));
    
    if (uart_rx_queue == NULL || uart_tx_queue == NULL) {
        printf("Failed to create UART simulation queues\n");
        return;
    }
    
    printf("UART hardware initialized (simulation mode)\n");
    
    // 实际硬件初始化代码示例：
    /*
    // 配置UART参数
    UART_InitTypeDef uart_init;
    uart_init.BaudRate = 115200;
    uart_init.WordLength = UART_WORDLENGTH_8B;
    uart_init.StopBits = UART_STOPBITS_1;
    uart_init.Parity = UART_PARITY_NONE;
    uart_init.Mode = UART_MODE_TX_RX;
    uart_init.HwFlowCtl = UART_HWCONTROL_NONE;
    
    // 初始化UART
    HAL_UART_Init(&huart1);
    
    // 启用UART接收中断
    HAL_UART_Receive_IT(&huart1, &rx_byte, 1);
    */
}

/**
 * @brief 从UART读取一个字节（示例实现）
 * @param byte 输出参数，读取到的字节
 * @return 0成功，非0失败
 */
int uart_read_byte(uint8_t* byte)
{
    if (uart_rx_queue == NULL || byte == NULL) {
        return -1;
    }
    
    // 非阻塞方式从队列读取数据
    if (xQueueReceive(uart_rx_queue, byte, 0) == pdTRUE) {
        return 0;
    }
    
    return -1; // 无数据可读
    
    // 实际硬件读取代码示例：
    /*
    if (HAL_UART_Receive(&huart1, byte, 1, 0) == HAL_OK) {
        return 0;
    }
    return -1;
    */
}

/**
 * @brief 向UART写入多个字节（示例实现）
 * @param buffer 要发送的数据缓冲区
 * @param length 数据长度
 * @return 0成功，非0失败
 */
int uart_write_bytes(const uint8_t* buffer, uint16_t length)
{
    if (uart_tx_queue == NULL || buffer == NULL || length == 0) {
        return -1;
    }
    
    // 将数据发送到发送队列（模拟发送）
    for (uint16_t i = 0; i < length; i++) {
        if (xQueueSend(uart_tx_queue, &buffer[i], pdMS_TO_TICKS(10)) != pdTRUE) {
            printf("UART TX queue full, byte %d dropped\n", i);
            return -1;
        }
    }
    
    printf("UART TX: Sent %d bytes\n", length);
    return 0;
    
    // 实际硬件发送代码示例：
    /*
    if (HAL_UART_Transmit(&huart1, (uint8_t*)buffer, length, 1000) == HAL_OK) {
        return 0;
    }
    return -1;
    */
}

/**
 * @brief 检查UART接收缓冲区是否有数据（示例实现）
 * @return 1有数据，0无数据
 */
int uart_data_available(void)
{
    if (uart_rx_queue == NULL) {
        return 0;
    }
    
    return (uxQueueMessagesWaiting(uart_rx_queue) > 0) ? 1 : 0;
    
    // 实际硬件检查代码示例：
    /*
    return (__HAL_UART_GET_FLAG(&huart1, UART_FLAG_RXNE) != RESET) ? 1 : 0;
    */
}

/**
 * @brief 清空UART接收缓冲区（示例实现）
 */
void uart_flush_rx_buffer(void)
{
    if (uart_rx_queue == NULL) {
        return;
    }
    
    uint8_t dummy;
    while (xQueueReceive(uart_rx_queue, &dummy, 0) == pdTRUE) {
        // 清空队列
    }
    
    // 实际硬件清空代码示例：
    /*
    __HAL_UART_FLUSH_DRREGISTER(&huart1);
    */
}

/**
 * @brief 等待UART发送完成（示例实现）
 */
void uart_wait_tx_complete(void)
{
    if (uart_tx_queue == NULL) {
        return;
    }
    
    // 等待发送队列为空
    while (uxQueueMessagesWaiting(uart_tx_queue) > 0) {
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    
    // 实际硬件等待代码示例：
    /*
    while (__HAL_UART_GET_FLAG(&huart1, UART_FLAG_TC) == RESET) {
        // 等待发送完成
    }
    */
}

/**
 * @brief 模拟接收数据的函数（用于测试）
 * @param data 要模拟接收的数据
 * @param length 数据长度
 */
void uart_simulate_receive(const uint8_t* data, uint16_t length)
{
    if (uart_rx_queue == NULL || data == NULL) {
        return;
    }
    
    for (uint16_t i = 0; i < length; i++) {
        if (xQueueSend(uart_rx_queue, &data[i], 0) != pdTRUE) {
            printf("UART RX simulation queue full\n");
            break;
        }
    }
    
    printf("UART RX: Simulated receiving %d bytes\n", length);
}

/**
 * @brief 获取系统时间戳示例实现
 * @return 系统时间戳（毫秒）
 */
uint32_t get_system_tick(void)
{
#ifdef USE_FREERTOS
    // 在FreeRTOS环境下使用xTaskGetTickCount
    return xTaskGetTickCount() * portTICK_PERIOD_MS;
#else
    // 在非FreeRTOS环境下使用标准C库
    static uint32_t start_time = 0;
    if (start_time == 0) {
        start_time = (uint32_t)time(NULL);
    }
    return ((uint32_t)time(NULL) - start_time) * 1000;
#endif
}