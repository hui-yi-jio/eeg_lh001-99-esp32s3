#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "spi.h"
#include "wifi.h"
void app_main(void)
{
//	uart_set_baudrate(UART_NUM_0, 921600);
	gpio_init();
	spi_dma_init(); 
	lh001_init();
	wifi_init();
	xTaskCreatePinnedToCore(gpio_print_task, "lh001_task", 8192, NULL, 10, NULL, 1);
	//xTaskCreatePinnedToCore(gpio_isr_task, "gpio_isr_task", 2048, NULL, 6, NULL, 0);
	while(1) vTaskDelay(1000);
}
