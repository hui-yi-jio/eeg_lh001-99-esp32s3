#include <stdio.h>
#include "wifi.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "esp_wifi_default.h"
#include "nvs_flash.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"

static int s_udp;
static struct sockaddr_in s_dst;
void wifi_init()
{
    wifi_init_config_t wcfg = WIFI_INIT_CONFIG_DEFAULT();
    wifi_config_t ap = {
        .ap = {
            .ssid = "a8848",
            .password = "aaaaaaaa",
            .ssid_len = 5,
            .channel = 13,
            .max_connection = 4,
            .authmode = WIFI_AUTH_WPA2_PSK,
        },
    };

    nvs_flash_init();
    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_ap();
    esp_wifi_init(&wcfg);
    esp_wifi_set_mode(WIFI_MODE_AP);
    esp_wifi_set_config(WIFI_IF_AP, &ap);
    esp_wifi_start();

    /* UDP */
    s_udp = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    s_dst.sin_family = AF_INET;
    s_dst.sin_port = htons(10454);
    s_dst.sin_addr.s_addr = inet_addr("192.168.4.2");
}

void wifi_udp_send(const void *data, size_t len)
{
    if (s_udp >= 0 && data != NULL && len > 0) {
        sendto(s_udp, data, len, 0, (struct sockaddr *)&s_dst, sizeof(s_dst));
    }
}
