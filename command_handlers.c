#include "uart_protocol.h"
#include <stdio.h>
#include <string.h>

// 假设的硬件控制接口函数（需要根据具体硬件实现）
extern void led_set_brightness(uint8_t brightness);
extern void led_blink_control(uint16_t duration_ms, uint16_t interval_ms, uint8_t blink_mode);
extern int audio_play_file(const char* file_path);
extern int audio_play_file_with_format(uint8_t audio_format, const char* file_path);

/**
 * @brief LED控制命令处理器
 * @param packet 协议包
 * @return 处理结果
 */
protocol_result_t led_control_handler(const uart_protocol_t* packet)
{
    if (packet == NULL) {
        return PROTOCOL_ERROR_HANDLER_FAILED;
    }
    
    switch (packet->subId) {
        case SUBCMD_LED_SET_BRIGHTNESS:
        {
            if (packet->length != 1) {
                printf("LED brightness command: invalid payload length %d\n", packet->length);
                return PROTOCOL_ERROR_INVALID_LENGTH;
            }
            
            uint8_t brightness = packet->payload[0];
            printf("Setting LED brightness to %d\n", brightness);
            
            // 调用硬件控制函数
            led_set_brightness(brightness);
            
            // 发送响应包（可选）
            uint8_t response = 0x00; // 成功响应
            uart_send_packet(packet->mainId, packet->subId, &response, 1);
            
            return PROTOCOL_OK;
        }
        
        case SUBCMD_LED_BLINK_CONTROL:
        {
            // LED闪烁控制协议需要5个字节：duration_ms(2) + interval_ms(2) + blink_mode(1)
            if (packet->length != 5) {
                printf("LED blink control command: invalid payload length %d, expected 5\n", 
                       packet->length);
                return PROTOCOL_ERROR_INVALID_LENGTH;
            }
            
            // 安全地逐字节解析，避免强转导致的对齐问题
            uint16_t duration_ms = (packet->payload[0] << 8) | packet->payload[1];  // 大端序
            uint16_t interval_ms = (packet->payload[2] << 8) | packet->payload[3];  // 大端序
            uint8_t blink_mode = packet->payload[4];
            
            printf("LED Blink Control - Duration: %d ms, Interval: %d ms, Mode: %d\n",
                   duration_ms, interval_ms, blink_mode);
            
            // 验证闪烁模式
            if (blink_mode != LED_BLINK_MODE_NORMAL && 
                blink_mode != LED_BLINK_MODE_FLOWING) {
                printf("Invalid blink mode: %d\n", blink_mode);
                uint8_t error_response = 0x02; // 参数错误
                uart_send_packet(packet->mainId, packet->subId, &error_response, 1);
                return PROTOCOL_ERROR_HANDLER_FAILED;
            }
            
            // 调用硬件控制函数
            led_blink_control(duration_ms, interval_ms, blink_mode);
            
            // 发送成功响应包
            uint8_t response = 0x00; // 成功响应
            uart_send_packet(packet->mainId, packet->subId, &response, 1);
            
            return PROTOCOL_OK;
        }
        
        default:
            printf("Unknown LED control sub-command: 0x%04X\n", packet->subId);
            return PROTOCOL_ERROR_NO_HANDLER;
    }
}

/**
 * @brief 音频控制命令处理器
 * @param packet 协议包
 * @return 处理结果
 */
protocol_result_t audio_control_handler(const uart_protocol_t* packet)
{
    if (packet == NULL) {
        return PROTOCOL_ERROR_HANDLER_FAILED;
    }
    
    switch (packet->subId) {
        case SUBCMD_AUDIO_PLAY_FILE:
        {
            if (packet->length == 0 || packet->length > MAX_PAYLOAD_SIZE - 1) {
                printf("Audio play command: invalid payload length %d\n", packet->length);
                return PROTOCOL_ERROR_INVALID_LENGTH;
            }
            
            // 检查是否为带格式的音频协议（安全解析，避免字节对齐问题）
            if (packet->length >= 2) { // 至少需要格式字段和长度字段
                // 安全地逐字节解析，避免强转导致的对齐问题
                uint8_t audio_format = packet->payload[0];
                uint8_t path_length = packet->payload[1];
                
                // 验证路径长度和总长度
                if (path_length > 0 && (2 + path_length) <= packet->length) {
                    
                    // 安全地提取音频路径
                    char file_path[MAX_PAYLOAD_SIZE];
                    if (path_length > 0) {  // path_length是uint8_t，最大255，总是小于MAX_PAYLOAD_SIZE(256)
                        memcpy(file_path, &packet->payload[2], path_length);
                        file_path[path_length] = '\0';
                        
                        printf("Playing audio file with format: %d, path: %s\n", 
                               audio_format, file_path);
                        
                        // 验证音频格式
                        if (audio_format != AUDIO_FORMAT_MP3 &&
                            audio_format != AUDIO_FORMAT_WAV &&
                            audio_format != AUDIO_FORMAT_OGG) {
                            printf("Unsupported audio format: %d\n", audio_format);
                            uint8_t error_response = 0x02; // 格式不支持
                            uart_send_packet(packet->mainId, packet->subId, &error_response, 1);
                            return PROTOCOL_ERROR_HANDLER_FAILED;
                        }
                        
                        // 调用带格式的音频播放函数
                        int result = audio_play_file_with_format(audio_format, file_path);
                        
                        // 发送响应包
                        uint8_t response = (result == 0) ? 0x00 : 0x01; // 0x00成功，0x01失败
                        uart_send_packet(packet->mainId, packet->subId, &response, 1);
                        
                        return (result == 0) ? PROTOCOL_OK : PROTOCOL_ERROR_HANDLER_FAILED;
                    } else {
                        printf("Audio path too long: %d bytes\n", path_length);
                        uint8_t error_response = 0x03; // 路径过长
                        uart_send_packet(packet->mainId, packet->subId, &error_response, 1);
                        return PROTOCOL_ERROR_HANDLER_FAILED;
                    }
                }
            }
            
            // 兼容原有的简单文件路径协议
            char file_path[MAX_PAYLOAD_SIZE];
            memcpy(file_path, packet->payload, packet->length);
            file_path[packet->length] = '\0';
            
            printf("Playing audio file (legacy mode): %s\n", file_path);
            
            // 调用音频播放函数
            int result = audio_play_file(file_path);
            
            // 发送响应包
            uint8_t response = (result == 0) ? 0x00 : 0x01; // 0x00成功，0x01失败
            uart_send_packet(packet->mainId, packet->subId, &response, 1);
            
            return (result == 0) ? PROTOCOL_OK : PROTOCOL_ERROR_HANDLER_FAILED;
        }
        
        default:
            printf("Unknown audio control sub-command: 0x%04X\n", packet->subId);
            return PROTOCOL_ERROR_NO_HANDLER;
    }
}

/**
 * @brief 注册所有命令处理器
 * @return 注册结果
 */
protocol_result_t register_all_handlers(void)
{
    protocol_result_t result;
    
    // 注册LED亮度控制处理器
    result = uart_register_handler(CMD_LED_CONTROL, SUBCMD_LED_SET_BRIGHTNESS, led_control_handler);
    if (result != PROTOCOL_OK) {
        printf("Failed to register LED brightness control handler\n");
        return result;
    }
    
    // 注册LED闪烁控制处理器
    result = uart_register_handler(CMD_LED_CONTROL, SUBCMD_LED_BLINK_CONTROL, led_control_handler);
    if (result != PROTOCOL_OK) {
        printf("Failed to register LED blink control handler\n");
        return result;
    }
    
    // 注册音频控制处理器
    result = uart_register_handler(CMD_AUDIO_CONTROL, SUBCMD_AUDIO_PLAY_FILE, audio_control_handler);
    if (result != PROTOCOL_OK) {
        printf("Failed to register audio control handler\n");
        return result;
    }
    
    printf("All command handlers registered successfully\n");
    return PROTOCOL_OK;
}

// 硬件接口的示例实现（实际使用时需要替换为真实的硬件控制代码）

/**
 * @brief LED亮度控制示例实现
 * @param brightness 亮度值 (0-255)
 */
void led_set_brightness(uint8_t brightness)
{
    // 这里应该是实际的LED硬件控制代码
    // 例如：PWM输出控制、GPIO控制等
    printf("Hardware: LED brightness set to %d/255\n", brightness);
    
    // 示例：如果使用PWM控制LED
    // pwm_set_duty_cycle(LED_PWM_CHANNEL, (brightness * 100) / 255);
}

/**
 * @brief LED闪烁控制示例实现
 * @param duration_ms LED点亮时长（毫秒）
 * @param interval_ms LED间隔时长（毫秒）
 * @param blink_mode 闪烁模式
 */
void led_blink_control(uint16_t duration_ms, uint16_t interval_ms, uint8_t blink_mode)
{
    // 这里应该是实际的LED闪烁控制代码
    printf("Hardware: LED blink control - Duration: %d ms, Interval: %d ms, Mode: ", 
           duration_ms, interval_ms);
    
    switch (blink_mode) {
        case LED_BLINK_MODE_NORMAL:
            printf("Normal Blink\n");
            // 实现普通闪烁逻辑
            // 例如：启动定时器，按照duration_ms和interval_ms控制LED开关
            break;
            
        case LED_BLINK_MODE_FLOWING:
            printf("Flowing Light\n");
            // 实现流水灯效果
            // 例如：如果有多个LED，依次点亮形成流水效果
            break;
            
        default:
            printf("Unknown Mode\n");
            break;
    }
    
    // 示例：启动硬件定时器或FreeRTOS任务来实现闪烁
    // xTimerStart(led_blink_timer, 0);
}

/**
 * @brief 音频文件播放示例实现
 * @param file_path 音频文件路径
 * @return 0成功，非0失败
 */
int audio_play_file(const char* file_path)
{
    // 这里应该是实际的音频播放代码
    // 例如：调用音频解码库、控制音频芯片等
    printf("Hardware: Playing audio file: %s\n", file_path);
    
    // 示例：检查文件是否存在（简化版本）
    if (strstr(file_path, ".mp3") == NULL && 
        strstr(file_path, ".wav") == NULL && 
        strstr(file_path, ".ogg") == NULL) {
        printf("Unsupported audio format\n");
        return -1;
    }
    
    // 示例：模拟播放成功
    printf("Audio playback started successfully\n");
    return 0;
}

/**
 * @brief 带格式的音频文件播放示例实现
 * @param audio_format 音频格式
 * @param file_path 音频文件路径
 * @return 0成功，非0失败
 */
int audio_play_file_with_format(uint8_t audio_format, const char* file_path)
{
    // 这里应该是实际的音频播放代码
    printf("Hardware: Playing audio file with format %d: %s\n", audio_format, file_path);
    
    // 根据音频格式选择相应的解码器
    switch (audio_format) {
        case AUDIO_FORMAT_MP3:
            printf("Using MP3 decoder\n");
            // 调用MP3解码器
            // mp3_decoder_play(file_path);
            break;
            
        case AUDIO_FORMAT_WAV:
            printf("Using WAV decoder\n");
            // 调用WAV解码器
            // wav_decoder_play(file_path);
            break;
            
        case AUDIO_FORMAT_OGG:
            printf("Using OGG decoder\n");
            // 调用OGG解码器
            // ogg_decoder_play(file_path);
            break;
            
        default:
            printf("Unsupported audio format: %d\n", audio_format);
            return -1;
    }
    
    // 示例：模拟播放成功
    printf("Audio playback with format started successfully\n");
    return 0;
}
