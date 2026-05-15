#include "sntp.h"
#include "esp_log.h"
#include "esp_sntp.h"
#include <time.h>
#include <sys/time.h>

static const char* TAG = "SNTP";

static void time_sync_notification_cb(struct timeval *tv)
{
    ESP_LOGI(TAG, "Time synchronized: %s", ctime(&tv->tv_sec));
}

/*
esp_err_t sntp_client_init(void)
{
    ESP_LOGI(TAG, "Initializing SNTP...");

    // 配置时区（中国标准时间 UTC+8）
    setenv("TZ", "CST-8", 1);
    tzset();

    // 初始化SNTP
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
    sntp_setservername(0, "pool.ntp.org");
    sntp_setservername(1, "cn.pool.ntp.org");  // 国内服务器
    sntp_set_time_sync_notification_cb(time_sync_notification_cb);
    sntp_init();

    // 等待时间同步（最多10秒）
    int retry = 0;
    const int retry_count = 10;
    while (sntp_get_sync_status() == SNTP_SYNC_STATUS_RESET && ++retry < retry_count) {
        ESP_LOGI(TAG, "Waiting for time sync... (%d/%d)", retry, retry_count);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }

    if (retry >= retry_count) {
        ESP_LOGW(TAG, "Time sync timeout");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Time synchronized");
    return ESP_OK;
}

bool sntp_get_time_string(char* time_str, size_t max_len)
{
    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);

    // 格式化时间：2024-01-15 14:30:25
    int len = strftime(time_str, max_len, "%Y-%m-%d %H:%M:%S", &timeinfo);
    return len > 0;
}
*/