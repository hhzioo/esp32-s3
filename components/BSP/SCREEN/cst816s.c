#include "cst816s.h"
#include "esp_log.h"

static const char *TAG = "CST816S";

// 全局触摸数据
static cst816s_data_t touch_data = {0};
static bool data_available = false;

/**
 * @brief I2C 读取寄存器
 */
static esp_err_t i2c_read_register(uint8_t reg_addr, uint8_t *data, size_t len)
{
	//此函数用于创建一个新的 IIC 命令链，并返回其句柄。在发送或接收 IIC 数据时，需要先建立一个命令链，然后添加相应的命令。
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    
    // 发送寄存器地址
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (CST816S_ADDRESS << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg_addr, true);
    
    // 读取数据
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (CST816S_ADDRESS << 1) | I2C_MASTER_READ, true);
    //i2c_master_read() 函数会对所有 len 个字节使用同一个 ACK/NACK 策略，因此在读取多个字节时需要分两步：先读取 len-1 个字节并发送 ACK，最后一个字节发送 NACK。
	if (len > 1) {
        i2c_master_read(cmd, data, len - 1, I2C_MASTER_ACK);
    }
    i2c_master_read_byte(cmd, &data[len - 1], I2C_MASTER_NACK);
    i2c_master_stop(cmd);
    
    esp_err_t ret = i2c_master_cmd_begin(CST816S_I2C_NUM, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    
    return ret;
}

/**
 * @brief I2C 写入寄存器
 */
static esp_err_t i2c_write_register(uint8_t reg_addr, uint8_t data)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (CST816S_ADDRESS << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg_addr, true);
    i2c_master_write_byte(cmd, data, true);
    i2c_master_stop(cmd);
    
    esp_err_t ret = i2c_master_cmd_begin(CST816S_I2C_NUM, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    
    return ret;
}

esp_err_t cst816s_init(void)
{
    ESP_LOGI(TAG, "Initializing CST816S...");
    
    // 1. 配置 I2C
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = CST816S_PIN_SDA,
        .scl_io_num = CST816S_PIN_SCL,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = CST816S_I2C_FREQ,
    };
    
    esp_err_t ret = i2c_param_config(CST816S_I2C_NUM, &conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C param config failed: %d", ret);
        return ret;
    }
    
    ret = i2c_driver_install(CST816S_I2C_NUM, conf.mode, 0, 0, 0);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C driver install failed: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "I2C initialized");
    
    // 2. 配置 RST 引脚
    gpio_config_t rst_conf = {
        .pin_bit_mask = (1ULL << CST816S_PIN_RST),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&rst_conf);
    
    // 3. 配置 IRQ 引脚
    gpio_config_t irq_conf = {
        .pin_bit_mask = (1ULL << CST816S_PIN_IRQ),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,  // 暂时不启用中断
    };
    gpio_config(&irq_conf);
    
    // 4. 硬件复位
    ESP_LOGI(TAG, "Resetting CST816S...");
    gpio_set_level(CST816S_PIN_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(50));
    gpio_set_level(CST816S_PIN_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(5));
    gpio_set_level(CST816S_PIN_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(50));
    
    // 5. 读取版本信息
    uint8_t version = 0;
    ret = i2c_read_register(0x15, &version, 1);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "CST816S version: 0x%02X", version);
    } else {
        ESP_LOGW(TAG, "Failed to read version: %d", ret);
    }
    
    // 6. 禁用自动休眠(可选)
    cst816s_disable_auto_sleep();
    
    ESP_LOGI(TAG, "CST816S initialized successfully");
    return ESP_OK;
}

esp_err_t cst816s_read_touch(cst816s_data_t *data)
{
    if (data == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    
    uint8_t raw_data[6] = {0};
    
    // 从寄存器 0x01 开始读取 6 个字节
    esp_err_t ret = i2c_read_register(0x01, raw_data, 6);
    if (ret != ESP_OK) {
        return ret;
    }
    
    // 解析数据
    data->gestureID = raw_data[0];      // 手势ID
    data->points = raw_data[1];         // 触摸点数
    
    // 事件类型: raw_data[2] 的高2位
    data->event = (raw_data[2] >> 6) & 0x03;
    
    // X坐标: raw_data[2]的低4位 + raw_data[3]
    data->x = ((raw_data[2] & 0x0F) << 8) | raw_data[3];
    
    // Y坐标: raw_data[4]的低4位 + raw_data[5]
    data->y = ((raw_data[4] & 0x0F) << 8) | raw_data[5];
    
    data->available = true;
    
    // 更新全局数据
    touch_data = *data;
    data_available = true;
    
    return ESP_OK;
}

//检查是否有新数据
bool cst816s_available(void)
{
    // 读取 IRQ 引脚状态
    int irq_level = gpio_get_level(CST816S_PIN_IRQ);
    
    // IRQ 低电平表示有触摸事件
    if (irq_level == 0) {
        return true;
    }
    
    return false;
}

const char* cst816s_gesture_name(uint8_t gesture)
{
    switch (gesture) {
        case GESTURE_NONE:          return "None";
        case GESTURE_SWIPE_UP:      return "Swipe Up";
        case GESTURE_SWIPE_DOWN:    return "Swipe Down";
        case GESTURE_SWIPE_LEFT:    return "Swipe Left";
        case GESTURE_SWIPE_RIGHT:   return "Swipe Right";
        case GESTURE_SINGLE_CLICK:  return "Single Click";
        case GESTURE_DOUBLE_CLICK:  return "Double Click";
        case GESTURE_LONG_PRESS:    return "Long Press";
        default:                    return "Unknown";
    }
}

esp_err_t cst816s_enable_double_click(void)
{
    // 寄存器 0xEC: 启用双击
    return i2c_write_register(0xEC, 0x01);
}

esp_err_t cst816s_disable_auto_sleep(void)
{
    // 寄存器 0xFE: 禁用自动休眠
    // 写入非零值(0xFE)禁用休眠
    return i2c_write_register(0xFE, 0xFE);
}

esp_err_t cst816s_enable_auto_sleep(void)
{
    // 寄存器 0xFE: 启用自动休眠
    // 写入 0x00 启用休眠
    return i2c_write_register(0xFE, 0x00);
}

esp_err_t cst816s_set_auto_sleep_time(uint8_t seconds)
{
    if (seconds < 1) {
        seconds = 1;
    } else if (seconds > 255) {
        seconds = 255;
    }
    
    // 寄存器 0xF9: 设置自动休眠时间(秒)
    return i2c_write_register(0xF9, seconds);
}