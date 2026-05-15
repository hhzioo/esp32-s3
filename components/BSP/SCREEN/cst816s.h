#ifndef CST816S_H
#define CST816S_H

#include "driver/i2c.h"
#include "driver/gpio.h"
#include <stdint.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"  
#include "freertos/task.h"

// ==================== I2C 配置 ====================
#define CST816S_I2C_NUM         I2C_NUM_0
#define CST816S_I2C_FREQ        400000  // 400kHz
#define CST816S_ADDRESS         0x38

// ==================== 引脚定义 ====================
#define CST816S_PIN_SDA         3
#define CST816S_PIN_SCL         18
#define CST816S_PIN_RST         8
#define CST816S_PIN_IRQ         46

// ==================== 手势枚举 ====================
typedef enum {
    GESTURE_NONE = 0x00,
    GESTURE_SWIPE_UP = 0x01,
    GESTURE_SWIPE_DOWN = 0x02,
    GESTURE_SWIPE_LEFT = 0x03,
    GESTURE_SWIPE_RIGHT = 0x04,
    GESTURE_SINGLE_CLICK = 0x05,
    GESTURE_DOUBLE_CLICK = 0x0B,
    GESTURE_LONG_PRESS = 0x0C
} cst816s_gesture_t;

// ==================== 触摸数据结构 ====================
typedef struct {
    uint8_t gestureID;      // 手势ID
    uint8_t points;         // 触摸点数
    uint8_t event;          // 事件 (0=按下, 1=抬起, 2=接触)
    uint16_t x;             // X坐标，范围是 0-239（触摸芯片X轴物理分辨率）
    uint16_t y;             // Y坐标，范围是 0-319（触摸芯片Y轴物理分辨率）
    bool available;         // 是否有新数据
} cst816s_data_t;

// ==================== 函数声明 ====================
esp_err_t cst816s_init(void);
esp_err_t cst816s_read_touch(cst816s_data_t *data);
bool cst816s_available(void);
const char* cst816s_gesture_name(uint8_t gesture);
esp_err_t cst816s_enable_double_click(void);
esp_err_t cst816s_disable_auto_sleep(void);
esp_err_t cst816s_enable_auto_sleep(void);
esp_err_t cst816s_set_auto_sleep_time(uint8_t seconds);

#endif // CST816S_H