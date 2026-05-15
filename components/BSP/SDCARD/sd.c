#include "sd.h"
#include "esp_log.h"
#include <dirent.h>       //目录操作（opendir, readdir 等）
#include <string.h>
#include <stdlib.h>

static const char* TAG = "SDCARD";

static sdmmc_card_t* card = NULL;

esp_err_t sdcard_init(void)
{
    ESP_LOGI(TAG, "Initializing SD card...");

    // 配置SPI总线
    spi_bus_config_t bus_cfg = {
        .mosi_io_num = SD_MOSI_PIN,
        .miso_io_num = SD_MISO_PIN,
        .sclk_io_num = SD_SCK_PIN,
        .quadwp_io_num = -1,        //不使用写保护
        .quadhd_io_num = -1,        //在多个 SPI 设备间快速切换，无需等待当前传输完成
        .max_transfer_sz = 4000,
    };
//SD 卡的读写通常以 512 字节（一个扇区）为单位。如果不用 DMA，CPU 需要逐个字节地去搬运数据
//使用 SPI_DMA_CH_AUTO 后，硬件控制器会自动在内存和 SPI 寄存器之间搬运数据
    esp_err_t ret = spi_bus_initialize(SPI2_HOST, &bus_cfg, SPI_DMA_CH_AUTO);//使用 SPI2 外设（ESP32 有 SPI2 和 SPI3 两个硬件 SPI）
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "Failed to initialize bus.");
        return ret;
    }

    // 设备槽位配置，配置SD卡使用SPI模式
    sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot_config.gpio_cs = SD_CS_PIN;
    slot_config.host_id = SPI2_HOST;

    // 配置主机信息
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();

    // 配置 FAT 文件系统挂载参数，ESP-IDF 使用了 VFS (Virtual File System) 机制，将不同的存储介质（Flash, SD卡, USB）统一映射为类似 Linux 的路径。
    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = false,    //如果挂载失败，是否格式化SD卡。设置为true会在挂载失败时格式化SD卡，但会清除所有数据。建议在开发阶段使用，生产环境慎用。
        .max_files = 5,					   //最多同时打开5个文件
        .allocation_unit_size = 16 * 1024 //决定了文件分配的最小单位。设得大一点（如 16KB 或 32KB）可以提高大容量文件的读写速度，但会浪费少量空间（碎片化）。
    };

	//挂载 SD 卡文件系统
    ret = esp_vfs_fat_sdspi_mount(SD_MOUNT_POINT, &host, &slot_config, &mount_config, &card);
    if (ret != ESP_OK) {
        if (ret == ESP_FAIL) {
            ESP_LOGE(TAG, "Failed to mount filesystem. If you want the card to be formatted, set format_if_mount_failed = true.");
        } else {
            ESP_LOGE(TAG, "Failed to initialize the card (%s). Make sure SD card lines have pull-up resistors in place.", esp_err_to_name(ret));
        }
        return ret;
    }

    // 打印SD卡信息
    sdmmc_card_print_info(stdout, card);
    ESP_LOGI(TAG, "SD card mounted successfully at %s", SD_MOUNT_POINT);

    return ESP_OK;
}

void sdcard_deinit(void)
{
    if (card) {
        esp_vfs_fat_sdcard_unmount(SD_MOUNT_POINT, card);
        ESP_LOGI(TAG, "SD card unmounted");
        card = NULL;
    }
    
    spi_bus_free(SPI2_HOST);
}

char* sdcard_list_files(const char* path)
{
    DIR* dir = opendir(path);
    if (!dir) {
        ESP_LOGE(TAG, "Failed to open directory: %s", path);
        return NULL;
    }

    // 分配足够大的缓冲区
    char* file_list = (char*)malloc(4096);
    if (!file_list) {
        closedir(dir);
        return NULL;
    }
    file_list[0] = '\0';

    struct dirent* entry;  // 目录条目结构，包含文件名、类型等信息，readdir(dir): 读取下一个条目，到达末尾时返回 NULL
    while ((entry = readdir(dir)) != NULL) {
        // 跳过隐藏文件和目录
        if (entry->d_name[0] == '.') {
            continue;
        }

        // 只列出.mp3文件
        const char* ext = strrchr(entry->d_name, '.'); //从右向左查找最后一个 .，获取扩展名指针
        if (ext && strcmp(ext, ".mp3") == 0) {         //比较扩展名是否为 .mp3
            strcat(file_list, entry->d_name);          //将文件名拼接到 file_list，并在末尾添加换行符 \n 分隔
            strcat(file_list, "\n");
        }
    }

    closedir(dir);
    return file_list;
}