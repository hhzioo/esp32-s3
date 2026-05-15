#ifndef WIFI_H
#define WIFI_H

#include "esp_err.h"
#include "esp_event.h"
#include "esp_wifi.h"
#include "nvs_flash.h"

// WiFi连接超时时间（毫秒）
#define WIFI_CONNECT_TIMEOUT_MS 5000

/**
 * @brief WiFi信息结构
 */
typedef struct {
    char ssid[32];        // WiFi名称
    char password[64];    // WiFi密码
    bool is_connected;    // 连接状态
} wifi_info_t;

/**
 * @brief 初始化WiFi模块
 * @return esp_err_t ESP_OK表示成功
 */
esp_err_t wifi_manager_init(void);

/**
 * @brief 扫描附近的WiFi网络
 * @param ap_count 输出参数：找到的AP数量
 * @return wifi_ap_record_t* AP信息数组（需调用者free）
 */
wifi_ap_record_t* wifi_scan_networks(uint16_t* ap_count);

/**
 * @brief 连接到指定WiFi
 * @param ssid WiFi名称
 * @param password WiFi密码
 * @return esp_err_t ESP_OK表示成功
 */
esp_err_t wifi_connect(const char* ssid, const char* password);

/**
 * @brief 断开WiFi连接
 */
void wifi_disconnect(void);

/**
 * @brief 获取当前连接状态
 * @return true已连接，false未连接
 */
bool wifi_is_connected(void);

/**
 * @brief 获取当前连接的SSID
 * @return SSID字符串
 */
const char* wifi_get_ssid(void);

#endif // WIFI_MANAGER_H