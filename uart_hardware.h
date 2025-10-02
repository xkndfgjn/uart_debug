#ifndef UART_HARDWARE_H
#define UART_HARDWARE_H

#include <stdint.h>

/**
 * @brief UART硬件接口函数声明
 * 这些函数需要根据具体的硬件平台实现
 */

/**
 * @brief 初始化UART硬件
 */
void uart_hardware_init(void);

/**
 * @brief 从UART读取一个字节
 * @param byte 输出参数，读取到的字节
 * @return 0成功，非0失败
 */
int uart_read_byte(uint8_t* byte);

/**
 * @brief 向UART写入多个字节
 * @param buffer 要发送的数据缓冲区
 * @param length 数据长度
 * @return 0成功，非0失败
 */
int uart_write_bytes(const uint8_t* buffer, uint16_t length);

/**
 * @brief 检查UART接收缓冲区是否有数据
 * @return 1有数据，0无数据
 */
int uart_data_available(void);

/**
 * @brief 清空UART接收缓冲区
 */
void uart_flush_rx_buffer(void);

/**
 * @brief 等待UART发送完成
 */
void uart_wait_tx_complete(void);

/**
 * @brief 获取系统时间戳（毫秒）
 * @return 系统时间戳
 */
uint32_t get_system_tick(void);

#endif // UART_HARDWARE_H
