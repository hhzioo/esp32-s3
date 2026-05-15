#ifndef SNTP_CLIENT_H
#define SNTP_CLIENT_H

#include "esp_err.h"
#include <stdbool.h>
#include <stddef.h>

/**
 * @brief 初始化SNTP时间同步
 * @return esp_err_t ESP_OK表示成功
 */
esp_err_t sntp_client_init(void);

/**
 * @brief 获取当前时间字符串
 * @param time_str 输出缓冲区（至少64字节）
 * @param max_len 缓冲区最大长度
 * @return true成功，false失败
 */
bool sntp_get_time_string(char* time_str, size_t max_len);

#endif