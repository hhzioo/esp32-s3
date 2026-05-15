#ifndef ST7789_H
#define ST7789_H

#include "esp_lcd_panel_dev.h"
#include "esp_lcd_panel_io.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_ops.h"
#include "driver/gpio.h"

// ==================== 引脚定义 ====================
#define ST7789_PIN_SCK    15
#define ST7789_PIN_MOSI   7
#define ST7789_PIN_CS     4
#define ST7789_PIN_DC     6
#define ST7789_PIN_RST    5
#define ST7789_PIN_BL     16

// ==================== 屏幕参数 ====================
#define ST7789_WIDTH      240
#define ST7789_HEIGHT     320
#define ST7789_SPI_HOST   SPI2_HOST
#define ST7789_SPI_FREQ   (40 * 1000 * 1000)  // 40MHz
#define ST7789_PIXEL_CLK_HZ  (40 * 1000 * 1000)  // 40MHz 像素时钟

// ==================== 函数声明 ====================
void st7789_init(esp_lcd_panel_io_handle_t *out_io, esp_lcd_panel_handle_t *out_panel);
void st7789_set_backlight(uint8_t brightness);

#endif // ST7789_H