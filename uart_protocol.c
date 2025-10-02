#include "uart_protocol.h"
#include <string.h>

// 如果没有FreeRTOS，提供模拟实现
#ifndef USE_FREERTOS
int xQueueSend(QueueHandle_t queue, const void* item, uint32_t timeout) {
    (void)queue; (void)item; (void)timeout;
    return pdTRUE; // 模拟成功
}
#endif

// 全局框架实例
uart_framework_t g_uart_framework = {0};

/**
 * @brief 计算校验码
 * @param data 数据缓冲区
 * @param length 数据长度
 * @return 校验码
 */
uint8_t calculate_checksum(const uint8_t* data, uint16_t length)
{
    uint8_t checksum = 0;
    for (uint16_t i = 0; i < length; i++) {
        checksum ^= data[i];
    }
    return checksum;
}

/**
 * @brief 解析协议包
 * @param buffer 接收缓冲区
 * @param buffer_len 缓冲区长度
 * @param packet 解析后的协议包
 * @return 解析结果
 */
protocol_result_t parse_protocol_packet(const uint8_t* buffer, uint16_t buffer_len, uart_protocol_t* packet)
{
    if (buffer == NULL || packet == NULL || buffer_len < PROTOCOL_HEADER_SIZE) {
        return PROTOCOL_ERROR_INVALID_LENGTH;
    }
    
    // 解析协议头
    uint16_t offset = 0;
    
    // 包头标识 (大端序)
    packet->flag = (buffer[offset] << 8) | buffer[offset + 1];
    offset += 2;
    
    if (packet->flag != PROTOCOL_FLAG) {
        return PROTOCOL_ERROR_INVALID_FLAG;
    }
    
    // 包体长度 (大端序)
    packet->length = (buffer[offset] << 8) | buffer[offset + 1];
    offset += 2;
    
    // 检查长度是否合法
    if (packet->length > MAX_PAYLOAD_SIZE || 
        buffer_len < (PROTOCOL_HEADER_SIZE + packet->length)) {
        return PROTOCOL_ERROR_INVALID_LENGTH;
    }
    
    // 命令主码 (大端序)
    packet->mainId = (buffer[offset] << 8) | buffer[offset + 1];
    offset += 2;
    
    // 命令子码 (大端序)
    packet->subId = (buffer[offset] << 8) | buffer[offset + 1];
    offset += 2;
    
    // 协议序列号 (大端序)
    packet->seq = (buffer[offset] << 8) | buffer[offset + 1];
    offset += 2;
    
    // 协议内容
    if (packet->length > 0) {
        memcpy(packet->payload, &buffer[offset], packet->length);
    }
    offset += packet->length;
    
    // 协议校验码
    packet->checksum = buffer[offset];
    
    // 验证校验码
    uint8_t calculated_checksum = calculate_checksum(buffer, offset);
    if (calculated_checksum != packet->checksum) {
        return PROTOCOL_ERROR_INVALID_CHECKSUM;
    }
    
    return PROTOCOL_OK;
}

/**
 * @brief 序列化协议包
 * @param packet 协议包
 * @param buffer 输出缓冲区
 * @param buffer_len 输出缓冲区长度
 */
void serialize_protocol_packet(const uart_protocol_t* packet, uint8_t* buffer, uint16_t* buffer_len)
{
    uint16_t offset = 0;
    
    // 包头标识 (大端序)
    buffer[offset++] = (packet->flag >> 8) & 0xFF;
    buffer[offset++] = packet->flag & 0xFF;
    
    // 包体长度 (大端序)
    buffer[offset++] = (packet->length >> 8) & 0xFF;
    buffer[offset++] = packet->length & 0xFF;
    
    // 命令主码 (大端序)
    buffer[offset++] = (packet->mainId >> 8) & 0xFF;
    buffer[offset++] = packet->mainId & 0xFF;
    
    // 命令子码 (大端序)
    buffer[offset++] = (packet->subId >> 8) & 0xFF;
    buffer[offset++] = packet->subId & 0xFF;
    
    // 协议序列号 (大端序)
    buffer[offset++] = (packet->seq >> 8) & 0xFF;
    buffer[offset++] = packet->seq & 0xFF;
    
    // 协议内容
    if (packet->length > 0) {
        memcpy(&buffer[offset], packet->payload, packet->length);
        offset += packet->length;
    }
    
    // 计算并添加校验码
    uint8_t checksum = calculate_checksum(buffer, offset);
    buffer[offset++] = checksum;
    
    *buffer_len = offset;
}

/**
 * @brief 注册命令处理器
 * @param mainId 主命令码
 * @param subId 子命令码
 * @param handler 处理函数
 * @return 注册结果
 */
protocol_result_t uart_register_handler(uint16_t mainId, uint16_t subId, command_handler_t handler)
{
    if (g_uart_framework.handler_count >= MAX_HANDLERS) {
        return PROTOCOL_ERROR_NO_HANDLER;
    }
    
    // 检查是否已经注册
    for (uint8_t i = 0; i < g_uart_framework.handler_count; i++) {
        if (g_uart_framework.handlers[i].mainId == mainId && 
            g_uart_framework.handlers[i].subId == subId) {
            // 更新已存在的处理器
            g_uart_framework.handlers[i].handler = handler;
            return PROTOCOL_OK;
        }
    }
    
    // 添加新的处理器
    g_uart_framework.handlers[g_uart_framework.handler_count].mainId = mainId;
    g_uart_framework.handlers[g_uart_framework.handler_count].subId = subId;
    g_uart_framework.handlers[g_uart_framework.handler_count].handler = handler;
    g_uart_framework.handler_count++;
    
    return PROTOCOL_OK;
}

/**
 * @brief 查找命令处理器
 * @param mainId 主命令码
 * @param subId 子命令码
 * @return 处理器函数指针，未找到返回NULL
 */
static command_handler_t find_command_handler(uint16_t mainId, uint16_t subId)
{
    for (uint8_t i = 0; i < g_uart_framework.handler_count; i++) {
        if (g_uart_framework.handlers[i].mainId == mainId && 
            g_uart_framework.handlers[i].subId == subId) {
            return g_uart_framework.handlers[i].handler;
        }
    }
    return NULL;
}

/**
 * @brief 发送协议包
 * @param mainId 主命令码
 * @param subId 子命令码
 * @param payload 载荷数据
 * @param payload_len 载荷长度
 * @return 发送结果
 */
protocol_result_t uart_send_packet(uint16_t mainId, uint16_t subId, const uint8_t* payload, uint16_t payload_len)
{
    if (payload_len > MAX_PAYLOAD_SIZE) {
        return PROTOCOL_ERROR_INVALID_LENGTH;
    }
    
    uart_protocol_t packet = {0};
    packet.flag = PROTOCOL_FLAG;
    packet.length = payload_len;
    packet.mainId = mainId;
    packet.subId = subId;
    packet.seq = ++g_uart_framework.seq_counter;
    
    if (payload_len > 0 && payload != NULL) {
        memcpy(packet.payload, payload, payload_len);
    }
    
    // 将包发送到发送队列
    if (xQueueSend(g_uart_framework.tx_queue, &packet, pdMS_TO_TICKS(100)) != pdTRUE) {
        return PROTOCOL_ERROR_HANDLER_FAILED;
    }
    
    return PROTOCOL_OK;
}

/**
 * @brief 处理接收到的协议包
 * @param packet 协议包
 * @return 处理结果
 */
protocol_result_t process_received_packet(const uart_protocol_t* packet)
{
    command_handler_t handler = find_command_handler(packet->mainId, packet->subId);
    if (handler == NULL) {
        return PROTOCOL_ERROR_NO_HANDLER;
    }
    
    return handler(packet);
}

/**
 * @brief 发送LED亮度控制命令
 * @param brightness 亮度值 (0-255)
 * @return 发送结果
 */
protocol_result_t uart_send_led_brightness(uint8_t brightness)
{
    return uart_send_packet(CMD_LED_CONTROL, SUBCMD_LED_SET_BRIGHTNESS, &brightness, 1);
}

/**
 * @brief 发送LED闪烁控制命令
 * @param duration_ms LED点亮时长（毫秒）
 * @param interval_ms LED间隔时长（毫秒）
 * @param blink_mode 闪烁模式
 * @return 发送结果
 */
protocol_result_t uart_send_led_blink_control(uint16_t duration_ms, uint16_t interval_ms, uint8_t blink_mode)
{
    // 安全地构建协议数据，避免结构体对齐问题
    uint8_t payload[5];
    payload[0] = (duration_ms >> 8) & 0xFF;  // 大端序高字节
    payload[1] = duration_ms & 0xFF;         // 大端序低字节
    payload[2] = (interval_ms >> 8) & 0xFF;  // 大端序高字节
    payload[3] = interval_ms & 0xFF;         // 大端序低字节
    payload[4] = blink_mode;
    
    return uart_send_packet(CMD_LED_CONTROL, SUBCMD_LED_BLINK_CONTROL, payload, 5);
}

/**
 * @brief 发送音频播放命令
 * @param file_path 文件路径
 * @return 发送结果
 */
protocol_result_t uart_send_audio_play(const char* file_path)
{
    if (file_path == NULL) {
        return PROTOCOL_ERROR_INVALID_LENGTH;
    }
    
    uint16_t path_len = strlen(file_path);
    if (path_len > MAX_PAYLOAD_SIZE) {
        return PROTOCOL_ERROR_INVALID_LENGTH;
    }
    
    return uart_send_packet(CMD_AUDIO_CONTROL, SUBCMD_AUDIO_PLAY_FILE, 
                           (const uint8_t*)file_path, path_len);
}

/**
 * @brief 发送带格式的音频播放命令
 * @param audio_format 音频格式
 * @param file_path 文件路径
 * @return 发送结果
 */
protocol_result_t uart_send_audio_play_with_format(uint8_t audio_format, const char* file_path)
{
    if (file_path == NULL) {
        return PROTOCOL_ERROR_INVALID_LENGTH;
    }
    
    uint16_t path_len = strlen(file_path);
    uint16_t total_len = 2 + path_len; // format(1) + length(1) + path(path_len)
    
    if (total_len > MAX_PAYLOAD_SIZE || path_len > 255) {
        return PROTOCOL_ERROR_INVALID_LENGTH;
    }
    
    // 安全地构建协议数据，避免结构体对齐问题
    uint8_t buffer[MAX_PAYLOAD_SIZE];
    buffer[0] = audio_format;           // 音频格式
    buffer[1] = (uint8_t)path_len;      // 路径长度
    memcpy(&buffer[2], file_path, path_len); // 音频路径
    
    return uart_send_packet(CMD_AUDIO_CONTROL, SUBCMD_AUDIO_PLAY_FILE, buffer, total_len);
}
