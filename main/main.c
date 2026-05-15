#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "st7789.h"
#include "cst816s.h"
#include "touch_lvgl.h"
#include "ui.h"
#include "wifi.h"
#include "sntp.h"
#include "esp_lcd_panel_ops.h"
#include "esp_heap_caps.h"

static const char *TAG = "MAIN";

// ==================== 测试模式开关 ====================
// 1 = 仅测试ST7789驱动（填充白屏）
// 0 = 正常运行所有模块
#define TEST_LCD_ONLY  0

/* ================= 主函数 ================= */
void app_main(void)
{
    
#if TEST_LCD_ONLY
    // ========== 仅测试LCD模块 ==========
    printf("===========================================\n");
    printf("  [TEST MODE] ST7789 LCD Test\n");
    printf("  Resolution: 240x320\n");
    printf("===========================================\n");

    /* 初始化 LCD */
    ESP_LOGI(TAG, "Initializing LCD...");
    esp_lcd_panel_io_handle_t lcd_io = NULL;
    esp_lcd_panel_handle_t lcd_panel = NULL;
    st7789_init(&lcd_io, &lcd_panel);
    ESP_LOGI(TAG, "LCD initialized");

    /* 测试: 填充全屏白色 */
    ESP_LOGI(TAG, "Filling screen with white color...");
    
    // RGB565白色 = 0xFFFF
    const uint16_t white_color = 0xFFFF;
    
    // 分配缓冲区（一行的大小）
    uint16_t *line_buffer = heap_caps_malloc(ST7789_WIDTH * sizeof(uint16_t), MALLOC_CAP_DMA);
    if (!line_buffer) {
        ESP_LOGE(TAG, "Failed to allocate line buffer");
        return;
    }
    
    // 填充白色数据
    for (int i = 0; i < ST7789_WIDTH; i++) {
        line_buffer[i] = white_color;
    }
    
    // 逐行写入全屏
    for (int y = 0; y < ST7789_HEIGHT; y++) {
        ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(lcd_panel, 0, y, ST7789_WIDTH, y + 1, line_buffer));
    }
    
    // 释放缓冲区
    heap_caps_free(line_buffer);
    
    ESP_LOGI(TAG, "Screen filled with white. Test complete.");
    ESP_LOGI(TAG, "If you see full white screen, ST7789 driver is working correctly.");
    
    // 保持运行
    while(1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    
#else
    // ========== 正常运行模式 ==========
    printf("===========================================\n");
    printf("  ESP32-S3 LVGL Smart Terminal\n");
    printf("  LCD: ST7789 (240x320)\n");
    printf("  Touch: CST816S\n");
    printf("  LVGL: 9.2.2\n");
    printf("===========================================\n");

    /* 使用 BSP 组件初始化 LCD */
    ESP_LOGI(TAG, "Initializing LCD with BSP driver...");
    esp_lcd_panel_io_handle_t lcd_io = NULL;
    esp_lcd_panel_handle_t lcd_panel = NULL;
    st7789_init(&lcd_io, &lcd_panel);
    ESP_LOGI(TAG, "LCD initialized");

    /* 初始化触摸硬件 */
    ESP_LOGI(TAG, "Initializing touch hardware...");
    ESP_ERROR_CHECK(cst816s_init());
    ESP_LOGI(TAG, "Touch hardware initialized");

    /* LVGL 初始化 - 封装在 BSP 组件中 */
    ESP_LOGI(TAG, "Initializing LVGL...");
    // 传入物理分辨率：240宽 × 320高（竖屏）
    ESP_ERROR_CHECK(lvgl_init(lcd_io, lcd_panel, ST7789_WIDTH, ST7789_HEIGHT, 20));

    /* 初始化LVGL触摸输入驱动 */
    ESP_LOGI(TAG, "Initializing LVGL touch input...");
    touch_lvgl_init();
    ESP_LOGI(TAG, "LVGL touch input initialized");

    /* UI 初始化 */
    ESP_LOGI(TAG, "Initializing UI...");
    ui_init();
    ESP_LOGI(TAG, "UI initialized");
    

#endif

}