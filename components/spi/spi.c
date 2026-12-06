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
#define LH001_FRAM_BYTE 12 //2*6
static spi_device_handle_t spi_handle;
static QueueHandle_t gpio_evt_queue = NULL;
static u8 *dma_tx_buf = NULL;
static u8 *dma_rx_buf = NULL;
typedef struct __attribute__((packed)) {
	u32 seq;
	i32 raw;
	float val;
} adc_udp_pkt_t;

static void spi_1byte(){
	spi_transaction_ext_t t = {
	    .base = {
	        .flags = SPI_TRANS_VARIABLE_CMD,
	        .length = 0, // 数据阶段设为 0 bit
		.cmd = 0,        // 要发送的 1 bit 数据（0 或 1）
	    },
	    .command_bits = 1, // 命令阶段发 1 bit
	};
	spi_device_transmit(spi_handle, (spi_transaction_t *)&t);
}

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

static void spi_49bit(u8 rx[7]){
	u8 tx[7] = {0};
	spi_transaction_t t ={
		.length = 48,
		.rxlength = 48, 
		.tx_buffer = tx,
		.rx_buffer = rx,
	};
	spi_device_polling_transmit(spi_handle, &t);
}

static i32 lh001_read(){//i32 chip[2]){
	i32 v = spi_byte(0) << 24;
	v = v>>8 | spi_byte(0) << 8;
	v |= spi_byte(0);
	spi_1byte();
	spi_byte(0);
	spi_byte(0);
	spi_byte(0);
	return v;
	//spi_byte(0);
	//spi_byte(0);
	//spi_byte(0);
	//u8 rx[7] = {0};
	//spi_49bit(rx);
	//for (u8 bit = 0; bit < 24; bit++){
	//	u8 b = (rx[bit >> 3] >> (7 - (bit & 0x07))) & 0x01;
	//	chip[0] = (chip[0] << 1) | b;
	//}
	//for (u8 bit = 24; bit < 48; bit++){
	//	u8 b = (rx[bit >> 3] >> (7 - (bit & 0x07))) & 0x01;
	//	chip[1] = (chip[1] << 1) | b;
	//}
	//chip[0] = chip[0] & 0x800000? chip[0] - 0x10000000 : chip[0];
	//chip[1] = chip[1] & 0x800000? chip[1] - 0x10000000 : chip[1];
}
static volatile uint32_t drdy_count = 0;
static void IRAM_ATTR gpio_isr_handler(void *arg)
{
    u32 gpio_num = (u32)arg;
    drdy_count++;
    xQueueSendFromISR(gpio_evt_queue, &gpio_num, NULL);
}

void gpio_isr_task(void *arg){
    uint32_t last_count = 0;
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        uint32_t now = drdy_count;
        printf("DRDY count: %lu, delta: %lu, GPIO level: %d\n",
               (unsigned long)now,
               (unsigned long)(now - last_count),
               gpio_get_level(DRDY));
        last_count = now;
    }
}

void gpio_print_task(void *arg)
{
	u32 io_num;
	u32 seq = 0;
	adc_udp_pkt_t pkt;
	while (1) {
		if (xQueueReceive(gpio_evt_queue, &io_num, portMAX_DELAY)) {
			printf("hello");
			i32 raw;
			float val;
			raw = lh001_read();
			pkt.seq = ++seq;
			pkt.raw = raw;
			//	for (int i = 0; i < 2; i++){
			//	val[i] = raw[i];
			//	val[i] *= 0x1p-23;
			//	pkt.val[i] = val[i];
			//	}
			val = raw;
			val *= 0x1p-23;
			pkt.val = val;
			//wifi_udp_send(&pkt, sizeof(pkt));
			printf("%ld\n", raw);
			printf("wor");
		}
		printf("ld");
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
	static const u8 cmd[] = {
        0x11,                                           
        0x41, 0x00, 0x00,                               
        0x47, 0x00, 0x05,                               
        0x4A, 0x05, 0x12, 0x08, 0x03, 0x08, 0x00, 0x07, 
	0x5E, 0x00, 0x86,
        0x54, 0x04, 0x00, 0x00, 0x01, 0x01, 0x01,       
        0x10,                                           
	};
	for (size_t i = 0; i < sizeof(cmd); i++) {
	    spi_byte(cmd[i]);
	}
	gpio_set_level(START, 1);
}
