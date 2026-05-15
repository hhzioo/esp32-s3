#include "st7789.h"
#include "esp_log.h"
#include "esp_lcd_panel_vendor.h"

static const char *TAG = "ST7789";
static esp_lcd_panel_handle_t panel_handle = NULL;

void st7789_init(esp_lcd_panel_io_handle_t *out_io, esp_lcd_panel_handle_t *out_panel)
{
    ESP_LOGI(TAG, "Initializing SPI bus...");
    
    // 1. 初始化SPI总线
    spi_bus_config_t buscfg = {
        .sclk_io_num = ST7789_PIN_SCK,
        .mosi_io_num = ST7789_PIN_MOSI,
        .miso_io_num = -1,
        .quadwp_io_num = -1,    //spi写保护引脚不使用，用了后只能读不能写
        .quadhd_io_num = -1,	//spi保持引脚不使用，用了后只能写不能读
        .max_transfer_sz = ST7789_WIDTH * 40 * sizeof(uint16_t)  //最大传输尺寸，足够一次更新全屏数据，避免分多次传输导致的闪烁问题
    };
    ESP_ERROR_CHECK(spi_bus_initialize(ST7789_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO));
    
	esp_lcd_panel_io_handle_t io_handle = NULL;
	esp_lcd_panel_io_spi_config_t io_config = {
	    .dc_gpio_num = ST7789_PIN_DC,
	    .cs_gpio_num = ST7789_PIN_CS,
	    .pclk_hz = ST7789_SPI_FREQ,
	    .lcd_cmd_bits = 8,
	    .lcd_param_bits = 8,
		.spi_mode = 2,
	    .flags = {
	        .dc_low_on_data = 0,
	        .octal_mode = 0,
	        .lsb_first = 0,
	    },
	    .trans_queue_depth = 2,  // 显式设置队列深度为2,最小化内存占用esp_lcd_new_panel_io_spi() 内部会:调用 spi_bus_add_device() 添加 SPI 设备创建一个事务队列(Transaction Queue)用于管理 SPI 传输队列深度决定了可以同时排队等待的 SPI 事务数量
	};

	// 创建面板IO句柄，这个函数会自动创建一个SPI设备并添加到SPI总线中，所以不需要我们手动调用spi_bus_add_device()了
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)ST7789_SPI_HOST, &io_config, &io_handle));
    
    // 3. 安装ST7789驱动
    ESP_LOGI(TAG, "Installing ST7789 driver...");
    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = ST7789_PIN_RST,
        .rgb_endian = LCD_RGB_ENDIAN_RGB,
        .bits_per_pixel = 16,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io_handle, &panel_config, &panel_handle));
    
    // 4. 面板配置
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_handle));					//硬件复位
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_handle));					//初始化面板		
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel_handle, false));	//不反色
	ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(panel_handle, true));      
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel_handle, false, true)); 
    esp_lcd_panel_disp_on_off(panel_handle, true);  // 显式开启显示
    // 5. 背光引脚初始化
    gpio_config_t bk_gpio_config = {
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = 1ULL << ST7789_PIN_BL
    };
    ESP_ERROR_CHECK(gpio_config(&bk_gpio_config));
    gpio_set_level(ST7789_PIN_BL, 1);  // 打开背光
    
    ESP_LOGI(TAG, "ST7789 initialized successfully");
    *out_io = io_handle;
    *out_panel = panel_handle;
}


void st7789_set_backlight(uint8_t brightness)
{
    // 简单开关控制，如需PWM调光需要修改
    gpio_set_level(ST7789_PIN_BL, brightness > 0 ? 1 : 0);
}