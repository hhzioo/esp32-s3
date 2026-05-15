#ifndef TOUCH_LVGL_H
#define TOUCH_LVGL_H

#include "lvgl.h"
#include "esp_lvgl_port.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"

/**
 * @brief 初始化LVGL核心和显示驱动
 * @param lcd_io LCD面板IO句柄
 * @param lcd_panel LCD面板句柄
 * @param hres 水平分辨率
 * @param vres 垂直分辨率
 * @param buffer_lines 缓冲区行数
 * @return ESP_OK表示成功
 */
esp_err_t lvgl_init(esp_lcd_panel_io_handle_t lcd_io, 
                    esp_lcd_panel_handle_t lcd_panel,
                    uint16_t hres, 
                    uint16_t vres, 
                    uint16_t buffer_lines);

/**
 * @brief 初始化LVGL触摸输入驱动
 * @return LVGL输入设备指针
 */
lv_indev_t* touch_lvgl_init(void);

#endif // TOUCH_LVGL_H