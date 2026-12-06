idf_component_register(SRCS "wifi.c"
                    INCLUDE_DIRS "include"
		REQUIRES 
			esp_netif 
			esp_wifi 
			esp_event 
			nvs_flash
			esp_timer

	    )
