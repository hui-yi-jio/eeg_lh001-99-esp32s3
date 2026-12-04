idf_component_register(SRCS "eeg.c"
		INCLUDE_DIRS "."
		REQUIRES 
			spi
			esp_driver_spi 
			esp_driver_gpio
	    )
	    #idf_build_set_property(COMPILE_OPTIONS "-Wno-error=cpp" APPEND)

