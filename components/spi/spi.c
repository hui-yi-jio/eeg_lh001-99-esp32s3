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
static QueueHandle_t gpio_evt_queue = NULL;
static u8 *dma_tx_buf = NULL;
static u8 *dma_rx_buf = NULL;


static u8 spi_byte(u8 tx){
	u8 rx = 0;
	spi_transaction_t t ={
		.length = 8,
		.tx_buffer = &tx,
		.rx_buffer = &rx,
	};
	spi_device_polling_transmit(spi_handle, &t);
	return rx;
}

static i32 lh001_read(){
	int32_t v = spi_byte(0) << 24;
	v = v>>8 | spi_byte(0) << 8;
	v |= spi_byte(0);
	return v;
}

static void IRAM_ATTR gpio_isr_handler(void *arg)
{
    uint32_t gpio_num = (uint32_t)arg;
    xQueueSendFromISR(gpio_evt_queue, &gpio_num, NULL);
}

void gpio_print_task(void *arg)
{
    uint32_t io_num;
    uint32_t seq = 0;
    while (1) {
        if (xQueueReceive(gpio_evt_queue, &io_num, portMAX_DELAY)) {
        uint32_t n;
        int32_t raw;
        float val;
        raw = lh001_read();
	val = raw;
	val *= 0x1p-23;
        n = ++seq;
        //printf("seq=%lu raw=%ld val=%.8f\n", (unsigned long)n, (long)raw, val);
	printf("%ld\n", raw);
        }
    }
}
void gpio_init(){
	gpio_config_t out_conf = {
		.pin_bit_mask = (1ULL << START | 1ULL << CS),
		.mode = GPIO_MODE_OUTPUT,
		.pull_up_en = GPIO_PULLUP_DISABLE,
		.pull_down_en = GPIO_PULLDOWN_DISABLE,
		.intr_type = GPIO_INTR_DISABLE,
	};
	gpio_config(&out_conf);
	gpio_set_level(START, 0);
	gpio_set_level(CS, 1);
	gpio_config_t in_conf = {
		.pin_bit_mask = (1ULL << DRDY),
		.mode = GPIO_MODE_INPUT,
		.pull_up_en = GPIO_PULLUP_ENABLE,
		.pull_down_en = GPIO_PULLDOWN_DISABLE,
		.intr_type = GPIO_INTR_NEGEDGE,
	};
	gpio_config(&in_conf);
	gpio_evt_queue = xQueueCreate(10, sizeof(uint32_t));
	gpio_install_isr_service(0);
	gpio_isr_handler_add(DRDY, gpio_isr_handler, (void*)DRDY);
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
	.clock_speed_hz = 20000000,
	.mode = 1,
	.spics_io_num = -1,
	.queue_size = 1,
    };
    spi_bus_add_device(SPI2_HOST, &devcfg, &spi_handle);
    //dma_tx_buf = spi_bus_dma_memory_alloc(SPI2_HOST, LH001_FRAM_BYTE, 0);
    //dma_rx_buf = spi_bus_dma_memory_alloc(SPI2_HOST, LH001_FRAM_BYTE, 0);
    //memset(dma_rx_buf, 0x00, LH001_FRAM_BYTE);
    //memset(dma_tx_buf, 0x00, LH001_FRAM_BYTE);
}

void lh001_init(){
	gpio_set_level(CS, 0);
	static const uint8_t cmd[] = {
        0x11,                                           
        0x41, 0x00, 0x00,                               
        0x47, 0x00, 0x05,                               
        0x4A, 0x05, 0x12, 0x08, 0x03, 0x00, 0x00, 0x07, 
        0x54, 0x04, 0x00, 0x00, 0x06, 0x04, 0x01,       
        0x10,                                           
    };
    for (size_t i = 0; i < sizeof(cmd); i++) {
        spi_byte(cmd[i]);
    }
    gpio_set_level(START, 1);
}

