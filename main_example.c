#include "uart_protocol.h"
#include <stdio.h>
#include <string.h>

// 如果没有FreeRTOS，提供模拟实现
#ifndef USE_FREERTOS
TickType_t xTaskGetTickCount(void) {
    return 0;
}

void vTaskDelayUntil(TickType_t* last_wake_time, uint32_t delay) {
    (void)last_wake_time; (void)delay;
}

uint32_t xPortGetFreeHeapSize(void) {
    return 65536; // 模拟64KB可用内存
}

void vTaskStartScheduler(void) {
    printf("Scheduler started (simulation mode)\n");
}

void vTaskDelay(uint32_t ticks) {
    (void)ticks;
}

uint32_t uxQueueMessagesWaiting(QueueHandle_t queue) {
    (void)queue;
    return 0; // 模拟队列为空
}

BaseType_t xTaskCreate(void (*task_func)(void*), const char* name, 
                      uint32_t stack_size, void* params, 
                      uint32_t priority, TaskHandle_t* handle) {
    (void)task_func; (void)name; (void)stack_size; 
    (void)params; (void)priority; (void)handle;
    return pdPASS; // 模拟成功
}
#endif

// 外部函数声明
extern protocol_result_t register_all_handlers(void);
extern void uart_simulate_receive(const uint8_t* data, uint16_t length);

/**
 * @brief 测试任务 - 模拟发送命令
 * @param pvParameters 任务参数
 */
void test_task(void* pvParameters)
{
    // 等待系统初始化完成
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    printf("Starting UART communication test...\n");
    
    while (1) {
        // 测试LED亮度控制
        printf("\n--- Testing LED brightness control ---\n");
        for (uint8_t brightness = 0; brightness <= 255; brightness += 51) {
            uart_send_led_brightness(brightness);
            vTaskDelay(pdMS_TO_TICKS(500));
        }
        
        // 测试音频播放
        printf("\n--- Testing audio playback ---\n");
        uart_send_audio_play("/music/test.mp3");
        vTaskDelay(pdMS_TO_TICKS(1000));
        
        uart_send_audio_play("/sounds/beep.wav");
        vTaskDelay(pdMS_TO_TICKS(1000));
        
        // 测试接收协议包（模拟外部设备发送命令）
        printf("\n--- Testing protocol reception ---\n");
        
        // 模拟接收LED控制命令
        uint8_t led_packet[] = {
            0xFA, 0xFB,         // 包头标识
            0x00, 0x01,         // 包体长度 (1字节)
            0x00, 0x01,         // 主命令码 (LED控制)
            0x00, 0x01,         // 子命令码 (设置亮度)
            0x00, 0x42,         // 序列号 (66)
            0x80,               // 载荷 (亮度值128)
            0x00                // 校验码 (将被重新计算)
        };
        
        // 计算正确的校验码
        uint8_t checksum = 0;
        for (int i = 0; i < 11; i++) {  // 前11个字节
            checksum ^= led_packet[i];
        }
        led_packet[11] = checksum;
        
        uart_simulate_receive(led_packet, sizeof(led_packet));
        vTaskDelay(pdMS_TO_TICKS(500));
        
        // 模拟接收音频播放命令
        const char* audio_file = "/test/audio.ogg";
        uint16_t audio_file_len = strlen(audio_file);
        uint8_t audio_packet[PROTOCOL_HEADER_SIZE + 20];
        
        audio_packet[0] = 0xFA;
        audio_packet[1] = 0xFB;
        audio_packet[2] = (audio_file_len >> 8) & 0xFF;
        audio_packet[3] = audio_file_len & 0xFF;
        audio_packet[4] = 0x00;
        audio_packet[5] = 0x02;
        audio_packet[6] = 0x00;
        audio_packet[7] = 0x01;
        audio_packet[8] = 0x00;
        audio_packet[9] = 0x43;
        
        memcpy(&audio_packet[10], audio_file, audio_file_len);
        
        // 计算校验码
        uint8_t audio_checksum = 0;
        for (int i = 0; i < 10 + audio_file_len; i++) {
            audio_checksum ^= audio_packet[i];
        }
        audio_packet[10 + audio_file_len] = audio_checksum;
        
        uart_simulate_receive(audio_packet, 11 + audio_file_len);
        
        // 等待下一轮测试
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

/**
 * @brief 系统状态监控任务
 * @param pvParameters 任务参数
 */
void monitor_task(void* pvParameters)
{
    TickType_t last_wake_time = xTaskGetTickCount();
    
    while (1) {
        // 每5秒打印一次系统状态
        vTaskDelayUntil(&last_wake_time, pdMS_TO_TICKS(5000));
        
        printf("\n=== System Status ===\n");
        printf("Free heap size: %d bytes\n", xPortGetFreeHeapSize());
        printf("Registered handlers: %d\n", g_uart_framework.handler_count);
        printf("Current sequence number: %d\n", g_uart_framework.seq_counter);
        
        // 打印队列状态
        if (g_uart_framework.rx_queue) {
            printf("RX queue messages: %d\n", uxQueueMessagesWaiting(g_uart_framework.rx_queue));
        }
        if (g_uart_framework.tx_queue) {
            printf("TX queue messages: %d\n", uxQueueMessagesWaiting(g_uart_framework.tx_queue));
        }
        if (g_uart_framework.business_queue) {
            printf("Business queue messages: %d\n", uxQueueMessagesWaiting(g_uart_framework.business_queue));
        }
        printf("=====================\n");
    }
}

/**
 * @brief 主函数
 */
int main(void)
{
    printf("UART Communication Framework Demo\n");
    printf("==================================\n");
    
    // 初始化串口通信框架
    protocol_result_t result = uart_framework_init();
    if (result != PROTOCOL_OK) {
        printf("Failed to initialize UART framework: %d\n", result);
        return -1;
    }
    
    // 注册所有命令处理器
    result = register_all_handlers();
    if (result != PROTOCOL_OK) {
        printf("Failed to register command handlers: %d\n", result);
        return -1;
    }
    
    // 创建测试任务
    xTaskCreate(test_task, 
                "TEST", 
                configMINIMAL_STACK_SIZE * 2, 
                NULL, 
                tskIDLE_PRIORITY + 1, 
                NULL);
    
    // 创建监控任务
    xTaskCreate(monitor_task, 
                "MONITOR", 
                configMINIMAL_STACK_SIZE, 
                NULL, 
                tskIDLE_PRIORITY + 1, 
                NULL);
    
    printf("Starting FreeRTOS scheduler...\n");
    
    // 启动FreeRTOS调度器
    vTaskStartScheduler();
    
    // 正常情况下不会执行到这里
    printf("Scheduler returned unexpectedly\n");
    return -1;
}

/**
 * @brief FreeRTOS空闲任务钩子函数
 */
void vApplicationIdleHook(void)
{
    // 空闲时可以执行低功耗操作
}

/**
 * @brief FreeRTOS栈溢出钩子函数
 */
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    printf("Stack overflow in task: %s\n", pcTaskName);
    // 处理栈溢出错误
    while (1) {
        // 停止系统运行
    }
}

/**
 * @brief FreeRTOS内存分配失败钩子函数
 */
void vApplicationMallocFailedHook(void)
{
    printf("Memory allocation failed\n");
    // 处理内存分配失败
    while (1) {
        // 停止系统运行
    }
}
