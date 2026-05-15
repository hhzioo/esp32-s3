#include "sntp_client.h"
#include <string.h>
#include <time.h>
#include <sys/time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_netif_sntp.h"

static const char *TAG = "SNTP";

#define SNTP_SERVER "ntp.aliyun.com"

static void time_sync_notification_cb(struct timeval *tv)
{
    ESP_LOGI(TAG, "Time synchronized");
}

esp_err_t sntp_client_init(void)
{
    ESP_LOGI(TAG, "Initializing SNTP...");

    // 配置时区（中国标准时间 UTC+8）
    setenv("TZ", "CST-8", 1);
    tzset();

    // 使用 esp_netif_sntp API 初始化 SNTP
    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG(SNTP_SERVER);
    config.sync_cb = time_sync_notification_cb;
    
    esp_err_t ret = esp_netif_sntp_init(&config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize SNTP: %s", esp_err_to_name(ret));
        return ret;
    }

    // 等待时间同步（最多3秒）
    ret = esp_netif_sntp_sync_wait(pdMS_TO_TICKS(3000));
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Time sync timeout or failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "Time synchronized successfully");
    return ESP_OK;
}

bool sntp_get_time_string(char* time_str, size_t max_len)
{
    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);

    // 检查时间是否有效（年份至少是2016年）
    if (timeinfo.tm_year < (2016 - 1900)) {
        return false;
    }

    // 格式化时间：2024-01-15 14:30:25
    int len = strftime(time_str, max_len, "%Y-%m-%d %H:%M:%S", &timeinfo);
    return len > 0;
}