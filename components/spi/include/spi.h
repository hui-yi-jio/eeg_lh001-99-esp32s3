typedef __UINT8_TYPE__ u8;
typedef __UINT32_TYPE__ u32;
typedef __INT32_TYPE__ i32;
void gpio_init();
void spi_dma_init(); 
void lh001_init();
void gpio_print_task(void *arg);
void gpio_isr_task(void *arg);
