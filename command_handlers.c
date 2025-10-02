#include "uart_protocol.h"
#include <stdio.h>
#include <string.h>

// 假设的硬件控制接口函数（需要根据具体硬件实现）
extern void led_set_brightness(uint8_t brightness);
extern int audio_play_file(const char* file_path);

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
            
            // 确保字符串以null结尾
            char file_path[MAX_PAYLOAD_SIZE];
            memcpy(file_path, packet->payload, packet->length);
            file_path[packet->length] = '\0';
            
            printf("Playing audio file: %s\n", file_path);
            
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
    
    // 注册LED控制处理器
    result = uart_register_handler(CMD_LED_CONTROL, SUBCMD_LED_SET_BRIGHTNESS, led_control_handler);
    if (result != PROTOCOL_OK) {
        printf("Failed to register LED control handler\n");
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
