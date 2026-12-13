#include <stdio.h>
#include <string.h>
#include "esp_event.h"
#include "nvs_flash.h"
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "esp_log.h"
#include "esp_wifi.h" 

typedef void (*wifi_data_callback_t)(char *data, int len);

static const char *TAG = "WiFi";
static wifi_data_callback_t user_callback = NULL;
static TaskHandle_t tcp_client_task_handle = NULL;

// TCP 客户端任务：稳定连接与接收（IP+port）
static void tcp_client_task(void *pvParameters)
{
    char rx_buffer[256];
    int sock = -1;

    while (1)
    {
        if (sock < 0)
        {
            sock = socket(AF_INET, SOCK_STREAM, 0);
            if (sock < 0)
            {
                ESP_LOGE(TAG, "socket 创建失败");
                vTaskDelay(pdMS_TO_TICKS(1000));
                continue;
            }

            struct sockaddr_in server_addr;
            server_addr.sin_family = AF_INET;
            server_addr.sin_port = htons(8888);
            inet_pton(AF_INET, "192.168.4.1", &server_addr.sin_addr);

            int ret = connect(sock, (struct sockaddr *)&server_addr, sizeof(server_addr));
            if (ret != 0)
            {
                ESP_LOGW(TAG, "连接服务器失败，重试...");
                close(sock);
                sock = -1;
                vTaskDelay(pdMS_TO_TICKS(1000));
                continue;
            }
            ESP_LOGI(TAG, "✅ 成功连接 ESP32 服务器！");
        }

        // 设置接收超时，避免永久阻塞
        struct timeval timeout;
        timeout.tv_sec = 3;
        timeout.tv_usec = 0;
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

        int len = recv(sock, rx_buffer, sizeof(rx_buffer) - 1, 0);
        if (len <= 0)
        {
            ESP_LOGW(TAG, "连接断开，重连...");
            close(sock);
            sock = -1;
            vTaskDelay(pdMS_TO_TICKS(500));
            continue;
        }

        rx_buffer[len] = '\0';
        ESP_LOGI(TAG, "📥 收到数据：%s", rx_buffer);

        if (user_callback != NULL)
        {
            user_callback(rx_buffer, len);
        }
    }

    vTaskDelete(NULL);
}

// 注册回调函数
void espwifi_register_callback(wifi_data_callback_t callback)
{
    user_callback = callback;
    ESP_LOGI(TAG, "WiFi callback registered");
}

// WiFi事件处理
static void event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    if (event_id == WIFI_EVENT_STA_START)
    {
        esp_wifi_connect();
    }
    else if (event_id == IP_EVENT_STA_GOT_IP)
    {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        char ip[25];
        uint32_t pxip = event->ip_info.ip.addr;
        sprintf(ip, "%d.%d.%d.%d", (uint8_t)(pxip), (uint8_t)(pxip >> 8), 
                (uint8_t)(pxip >> 16), (uint8_t)(pxip >> 24));
        printf("This ESP32 IP: %s\n", ip);
        
        if (tcp_client_task_handle == NULL)
        {
            xTaskCreate(tcp_client_task, "tcp_client", 4096, NULL, 5, &tcp_client_task_handle);
            printf("TCP Client task start\n");
        }
    }
    else if(event_id == WIFI_EVENT_STA_DISCONNECTED)
    {
        printf("WiFi disconnected\n");
        esp_wifi_connect();
    }
}

// WiFi初始化
void espwifi_Init(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) 
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t Instance_WIFI_IP;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, 
                                                         &event_handler, NULL, &Instance_WIFI_IP));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, 
                                                         &event_handler, NULL, &Instance_WIFI_IP));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = "sc",
            .password = "66666666",
        },
    };

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "WiFi Init OK");
}