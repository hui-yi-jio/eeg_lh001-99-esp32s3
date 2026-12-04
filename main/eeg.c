#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "spi.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#define START 9
#define DRDY  10
#define PMISO 11
#define SCLK  12
#define PMOSI 13
#define CS    14
void app_main(void)
{
	gpio_config_t out_conf = {
		.pin_bit_mask = (1ULL << START | 1ULL << CS),
		.mode = GPIO_MODE_OUTPUT,
		.pull_up_en = GPIO_PULLUP_DISABLE,
		.pull_down_en = GPIO_PULLDOWN_DISABLE,
		.intr_type = GPIO_INTR_DISABLE,
	};
	gpio_config(&out_conf);
	gpio_config_t in_conf = {
		.pin_bit_mask = (1ULL << START | 1ULL << CS),
		.mode = GPIO_MODE_OUTPUT,
		.pull_up_en = GPIO_PULLUP_DISABLE,
		.pull_down_en = GPIO_PULLDOWN_DISABLE,
		.intr_type = GPIO_INTR_DISABLE,
	};
	gpio_config(&in_conf);
	spi_bus_config_t buscfg = {
	    .mosi_io_num = PMOSI,
	    .miso_io_num = PMISO,
	    .sclk_io_num = SCLK,
	    .quadwp_io_num = -1,
	    .quadhd_io_num = -1,
	    .max_transfer_sz = 4096, // 单次最大传输字节数
	};
	spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);
}
