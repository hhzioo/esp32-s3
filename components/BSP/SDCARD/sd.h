#ifndef SD_H
#define SD_H

#include "esp_err.h"
#include "esp_vfs_fat.h"               //ESP-IDF的FAT文件系统接口
#include "sdmmc_cmd.h"                //SD/MMC 卡命令接口
#include "driver/sdspi_host.h"        //spi模式的SD主机驱动
#include "driver/spi_common.h"

// SD卡引脚定义
#define SD_CS_PIN    9
#define SD_SCK_PIN   14
#define SD_MISO_PIN  17
#define SD_MOSI_PIN  10

// SD卡挂载点
#define SD_MOUNT_POINT "/sdcard"

/**
 * @brief 初始化SD卡
 * @return esp_err_t ESP_OK表示成功
 */
esp_err_t sdcard_init(void);

/**
 * @brief 反初始化SD卡
 */
void sdcard_deinit(void);

/**
 * @brief 获取SD卡根目录文件列表
 * @param path 目录路径
 * @return 文件列表字符串（需用free释放）
 */
char* sdcard_list_files(const char* path);

#endif