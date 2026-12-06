#include <stdio.h>
#include <string.h>
#include "spi.h"
#include "wifi.h"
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
static spi_device_handle_t spi_handle;
static QueueHandle_t gpio_evt_queue = NULL;
static u8 *dma_tx_buf = NULL;
static u8 *dma_rx_buf = NULL;
typedef struct __attribute__((packed)) {
	u32 seq;
	i32 raw;
	float val;
} adc_udp_pkt_t;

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

static i32 sign24(u32 v) {
	if (v & 0x800000u) v |= 0xFF000000u;
	return (i32)v;
}
static void lh001_read(i32 *a, i32 *b) {
	u8 tx[7] = {0x12, 0, 0, 0, 0, 0, 0};
	u8 rx[7] = {0};
	spi_transaction_t t ={
		.length = 56,
		.rxlength = 56,
		.tx_buffer = tx,
		.rx_buffer = rx,
	};
	gpio_set_level(CS, 0);
	spi_device_polling_transmit(spi_handle, &t);
	gpio_set_level(CS, 1);
	*a = sign24(((u32)rx[1] << 16) | ((u32)rx[2] << 8) | rx[3]);
	*b = sign24(((u32)rx[4] << 16) | ((u32)rx[5] << 8) | rx[6]);
}
static void lh001_set_channel(u8 ch) {
	gpio_set_level(CS, 0);
	spi_byte(0x4B);                 // WREG ADCCHCON
	spi_byte(0x00);                 // 1 register
	spi_byte((ch << 4) | 0x08);     // NSEL=AINx, PSEL=RLDIN
	gpio_set_level(CS, 1);
}

static void IRAM_ATTR gpio_isr_handler(void *arg)
{
    u32 gpio_num = (u32)arg;
    xQueueSendFromISR(gpio_evt_queue, &gpio_num, NULL);
}

void gpio_print_task(void *arg)
{
	u32 io_num;
	u32 seq = 0;
	adc_udp_pkt_t pkt;
	u8 settle = 0;
	u8 ch = 0;
	xQueueReset(gpio_evt_queue);
	while (1) {
		if (xQueueReceive(gpio_evt_queue, &io_num, portMAX_DELAY)) {
			i32 raw[2];
			float val;
			settle++;
			if(settle < 3) continue;
			settle = 0;
			lh001_read(&raw[0], &raw[1]);
			pkt.seq = ++seq;
			pkt.raw = raw[0];
			val = raw[0];
			val *= 0x1p-23;
			pkt.val = val;
			if(ch == 0)
			printf("%ld\n", (long)raw[0]);
			//printf("%d,%ld\n", ch,(long)raw[0]);
			ch = (ch + 1) & 0x07;
			lh001_set_channel(ch);
			//printf("%ld,%ld\n", (long)raw[0], (long)raw[1]);
	//		////wifi_udp_send(&pkt, sizeof(pkt));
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
	    .quadwp_io_num = -1,
	    .quadhd_io_num = -1,
	    .max_transfer_sz = 256,
	};
	//spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);
	spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_DISABLED);
	spi_device_interface_config_t devcfg = {
	    .clock_speed_hz = 4000000,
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
	spi_byte(0x06);
	vTaskDelay(10);
	static const u8 cmd[] = {
	0x11,                                           
	0x5E, 0x00, 0x86,
	0x56, 0x00, 0x01,

        0x41, 0x00, 0x05,                               
        0x47, 0x00, 0x05,                               
        0x4A, 0x05, 0x12, 0x08, 0x03, 0x08, 0x00, 0x07, 
        0x54, 0x04, 0x00, 0x00, 0x01, 0x05, 0x01,       
        0x10,                                           
	};
	for (size_t i = 0; i < sizeof(cmd); i++) {
		if ( i == 7 ) vTaskDelay(5);
		spi_byte(cmd[i]);
	}
	gpio_set_level(START, 1);
}
