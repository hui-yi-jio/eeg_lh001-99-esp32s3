#include <stdio.h>
#include <string.h>
#include "spi.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#define START 9
#define DRDY  10
#define PMISO 11
#define SCLK  12
#define PMOSI 13
#define CS    14
#define LH001_FRAM_BYTE 12 //2*6
static spi_device_handle_t spi_handle;
static QueueHandle_t drdy_sem = NULL;
static u8 *dma_tx_buf = NULL;
static u8 *dma_rx_buf = NULL;

static void IRAM_ATTR drdy_isr_handler(void *arg){
	BaseType_t high_task_wakeup= pdFALSE;
	xSemaphoreGiveFromISR(drdy_sem, &high_task_wakeup);
	portYIELD_FROM_ISR(high_task_wakeup);
}

void gpio_ctrl_init(){
	gpio_config_t out_conf = {
		.pin_bit_mask = (1ULL << START),
		.mode = GPIO_MODE_OUTPUT,
		.pull_up_en = GPIO_PULLUP_DISABLE,
		.pull_down_en = GPIO_PULLDOWN_DISABLE,
		.intr_type = GPIO_INTR_DISABLE,
	};
	gpio_config(&out_conf);
	gpio_set_level(START, 0);
	drdy_sem = xSemaphoreCreateBinary();
	gpio_config_t in_conf = {
		.pin_bit_mask = (1ULL << DRDY),
		.mode = GPIO_MODE_INPUT,
		.pull_up_en = GPIO_PULLUP_ENABLE,
		.pull_down_en = GPIO_PULLDOWN_DISABLE,
		.intr_type = GPIO_INTR_NEGEDGE,
	};
	gpio_config(&in_conf);
	gpio_install_isr_service(0);
	gpio_isr_handler_add(DRDY, drdy_isr_handler, NULL);
}

void spi_dma_init() {
    spi_bus_config_t buscfg = {
        .miso_io_num = PMISO,
        .mosi_io_num = PMOSI,
        .sclk_io_num = SCLK,
        .max_transfer_sz = 256,
    };
    spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);
    spi_device_interface_config_t devcfg = {
	.clock_speed_hz = 2000000,
	.mode = 1,
	.spics_io_num = CS,
	.queue_size = 4,
	.cs_ena_pretrans = 2,
	.cs_ena_posttrans = 2,
    };
    spi_bus_add_device(SPI2_HOST, &devcfg, &spi_handle);
    dma_tx_buf = spi_bus_dma_memory_alloc(SPI2_HOST, LH001_FRAM_BYTE, 0);
    dma_rx_buf = spi_bus_dma_memory_alloc(SPI2_HOST, LH001_FRAM_BYTE, 0);
    memset(dma_rx_buf, 0x00, LH001_FRAM_BYTE);
    memset(dma_tx_buf, 0x00, LH001_FRAM_BYTE);
}

static void spi_tx_data(u8 data){
	spi_transaction_t t ={
		.length = 8,
		.tx_data = {data},
		.flags = SPI_TRANS_USE_TXDATA,
	};
	spi_device_polling_transmit(spi_handle, &t);
}


static u8 spi_rx_data(u8 data){
	spi_transaction_t t ={
		.length = 8,
		.tx_data = {data},
		.flags = SPI_TRANS_USE_RXDATA,
	};
	spi_device_polling_transmit(spi_handle, &t);
	return t.rx_data[0];
}

void lh001_init(){
	gpio_set_level(START, 0);
	spi_tx_data(0x11);

	spi_tx_data(0x41);
	spi_tx_data(0);
	spi_tx_data(0);

	spi_tx_data(0x47);
	spi_tx_data(0);
	spi_tx_data(5);

	spi_tx_data(0x4A);
	spi_tx_data(5);
	spi_tx_data(0x12);
	spi_tx_data(0xFD);
	spi_tx_data(3);
	spi_tx_data(8);
	spi_tx_data(0);
	spi_tx_data(7);

	spi_tx_data(0x54);
	spi_tx_data(1);
	spi_tx_data(0);
	spi_tx_data(0);

	spi_tx_data(0x10);
	gpio_set_level(START, 1);
}

static int32_t parse_24bit_signed(const u8 *p) {
	int32_t val = ((int32_t)p[0] << 16) | ((int32_t)p[1] << 8) | (int32_t)p[2];
	if (val & 0x00800000) {
		val |= ~0x00FFFFFF;
	}
	return val;
}

static void convert_8ch_to_float(const u8 *frame, float *out_ch, float vref, float gain) {
	const float scale = vref / (gain * 8388608.0f); // 2^23 = 8388608
	for (u8 ch = 0; ch < 8; ch++) {
		int32_t raw = parse_24bit_signed(&frame[3 + ch * 3]);
		out_ch[ch] = (float)raw * scale;
	}
}

void lh001_read_task(void *arg) {
	float ch_val[8] = {0};
	char line_buf[160];
	spi_transaction_t trans = {
		.length = 216,//(3 + 8 * 3) * 8
		.rxlength = 216,
		.tx_buffer = dma_tx_buf,
		.rx_buffer = dma_rx_buf,
	};
	spi_transaction_t *ret_trans = NULL;

	while (1) {
		if (xSemaphoreTake(drdy_sem, pdMS_TO_TICKS(100)) == pdTRUE) {
			memset(dma_tx_buf, 0x00, LH001_FRAM_BYTE);
			memset(dma_rx_buf, 0x00, LH001_FRAM_BYTE);

			gpio_set_level(CS, 0);
			if (spi_device_queue_trans(spi_handle, &trans, portMAX_DELAY) == ESP_OK) {
				if (spi_device_get_trans_result(spi_handle, &ret_trans, portMAX_DELAY) == ESP_OK) {
					gpio_set_level(CS, 1);

					convert_8ch_to_float(dma_rx_buf, ch_val, 2.5f, 1.0f);

					int len = snprintf(
						line_buf,
						sizeof(line_buf),
						"%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",
						ch_val[0], ch_val[1], ch_val[2], ch_val[3],
						ch_val[4], ch_val[5], ch_val[6], ch_val[7]
					);
				} else {
					gpio_set_level(CS, 1);
				}
			} else {
				gpio_set_level(CS, 1);
			}
		}
	}
}
