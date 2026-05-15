#include "touch_lvgl.h"
#include "cst816s.h"
#include "esp_log.h"

static const char *TAG = "TOUCH_LVGL";

// 物理屏幕分辨率: 240(宽) x 320(高)
// 旋转后逻辑分辨率: 320(宽) x 240(高)
// 
// CST816S坐标范围定义（根据实际硬件测试）:
// - X轴对应屏幕短边: 0-239
// - Y轴对应屏幕长边: 0-319
#define TOUCH_RAW_MAX_X  239   // CST816S X坐标最大值 (物理宽度-1 = 240-1)
#define TOUCH_RAW_MAX_Y  319   // CST816S Y坐标最大值 (物理高度-1 = 320-1)

/**
 * @brief LVGL触摸输入读取回调函数
 * 
 * 根据ESP-IDF官方示例标准实现：
 * - LCD配置：swap_xy=true, mirror_x=false, mirror_y=true
 * - 触摸公式依据旋转角度动态计算
 * 
 * @param indev LVGL输入设备句柄
 * @param data LVGL输入数据（输出）
 */
static void touch_read_cb(lv_indev_t * indev, lv_indev_data_t * data)
{
    static cst816s_data_t touch_data;
    
    // 默认状态: 未按下
    data->state = LV_INDEV_STATE_RELEASED;
    data->point.x = 0;
    data->point.y = 0;
    
    // 检查是否有触摸事件
    if (cst816s_available()) {
        esp_err_t ret = cst816s_read_touch(&touch_data);
        
        if (ret == ESP_OK && touch_data.available) {
            uint16_t x_raw = touch_data.x;  // CST816S物理坐标: X轴 0-239
            uint16_t y_raw = touch_data.y;  // CST816S物理坐标: Y轴 0-319
            
            // 对齐原项目机制：直接应用固定映射公式
            // 原项目：x = 320 - touch.data.y; y = touch.data.x;
            data->point.x = 320 -1 - y_raw;  // 物理Y镜像 → 逻辑X
            data->point.y = x_raw;        // 物理X直接 → 逻辑Y
            
            data->state = LV_INDEV_STATE_PRESSED;
            
            ESP_LOGI(TAG, "Touch: raw(%u,%u) -> lvgl(%u,%u)", 
                     x_raw, y_raw, data->point.x, data->point.y);
        }
    }
}

lv_indev_t* touch_lvgl_init(void)
{
    ESP_LOGI(TAG, "Initializing LVGL touch input...");
    
    // LVGL 9.x: 直接创建输入设备实例
    lv_indev_t *touch_indev = lv_indev_create();
    
    if (!touch_indev) {
        ESP_LOGE(TAG, "Failed to create LVGL touch input device");
        return NULL;
    }
    
    // 配置为指针类型(触摸屏)
    lv_indev_set_type(touch_indev, LV_INDEV_TYPE_POINTER);
    
    // 设置读取回调函数
    lv_indev_set_read_cb(touch_indev, touch_read_cb);
    
    // 关键修复: 将触摸输入设备关联到默认显示设备
    lv_display_t *disp = lv_display_get_default();
    if (disp) {
        lv_indev_set_display(touch_indev, disp);
        ESP_LOGI(TAG, "Touch input device linked to display");
    } else {
        ESP_LOGW(TAG, "No default display found, touch may not work");
    }
    
    ESP_LOGI(TAG, "LVGL touch input initialized successfully");
    
    return touch_indev;
}

esp_err_t lvgl_init(esp_lcd_panel_io_handle_t lcd_io, 
                    esp_lcd_panel_handle_t lcd_panel,
                    uint16_t hres, 
                    uint16_t vres, 
                    uint16_t buffer_lines)
{
    ESP_LOGI(TAG, "Initializing LVGL core and display...");
    
    // LVGL 初始化 - 优化配置以提高响应速度
    const lvgl_port_cfg_t lvgl_cfg = {
        .task_priority = 5,       // 降低优先级到5，避免抢占WiFi和TCP/IP任务（它们优先级18-24）
        .task_stack = 10240,      // 增加栈空间到10KB，防止复杂UI溢出
        .task_affinity = 1,       // 绑定到APP CPU (Core 1)，与WiFi任务隔离
        .task_max_sleep_ms = 50,  // 减小最大休眠时间，提高空闲时的检查频率
        .timer_period_ms = 5      // 保持5ms定时器周期
    };
    
    esp_err_t ret = lvgl_port_init(&lvgl_cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize LVGL port: %s", esp_err_to_name(ret));
        return ret;
    }
    
    // 方案A：直接使用物理分辨率，让lv_display_set_rotation自动处理交换
    // 物理分辨率：240(宽) × 320(高)
    // lv_display_set_rotation(90°)会自动将其转为逻辑分辨率：320(宽) × 240(高)
    
    // 配置显示驱动 - 传入物理分辨率
    const lvgl_port_display_cfg_t disp_config = {
        .io_handle = lcd_io,
        .panel_handle = lcd_panel,
        .buffer_size = hres * buffer_lines * 2,  // 使用物理高度320计算缓冲区
        .double_buffer = true,
        .hres = vres,     // 物理宽度：240
        .vres = hres,     // 物理高度：320
        .monochrome = false,
        .color_format = LV_COLOR_FORMAT_RGB565,
        // 关键修复：.rotation必须与底层LCD驱动配置完全一致
        // 底层配置: swap_xy=true, mirror_x=false, mirror_y=false
        .rotation = {
            .swap_xy = true,    // 与esp_lcd_panel_swap_xy(true)一致
            .mirror_x = false,  // 与esp_lcd_panel_mirror(false, false)的mirror_x一致
            .mirror_y = true,  // 与esp_lcd_panel_mirror(false, false)的mirror_y一致
        },
        .flags = {
            .buff_dma = true,
			.buff_spiram = true,      // 使用 PSRAM 存放缓冲区
            .swap_bytes = true,
        }
    };
    
    lv_display_t* disp = lvgl_port_add_disp(&disp_config);
    if (!disp) {
        ESP_LOGE(TAG, "Failed to add display");
        return ESP_FAIL;
    }
    
    // 注意：不需要再调用lv_display_set_rotation()，因为.disp_config.rotation已经设置了正确的配置
    // lv_display_set_rotation()通常用于运行时动态旋转，而初始化时的固定旋转应在配置结构中指定

    // 调试日志：输出LVGL实际分辨率和旋转状态
    lv_coord_t hres_lvgl = lv_display_get_horizontal_resolution(disp);
    lv_coord_t vres_lvgl = lv_display_get_vertical_resolution(disp);
    lv_display_rotation_t rotation = lv_display_get_rotation(disp);
    ESP_LOGI(TAG, "LVGL logical resolution: %dx%d, rotation=%d", 
             hres_lvgl, vres_lvgl, rotation);
    
    // 关键: 等待LVGL任务完全启动和刷新
    vTaskDelay(pdMS_TO_TICKS(100));
    
    ESP_LOGI(TAG, "LVGL display initialized successfully");
    
    return ESP_OK;
}