#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_spiffs.h"
#include "audio_i2s.h"
#include "recorder.h"
#include "player.h"
#include "led.h"

static const char *TAG = "MAIN";

#define RECORD_FILE     "/spiffs/record.wav"
#define RECORD_SECONDS  5

/* SPIFFS 初始化（温和失败处理，避免分区异常时无限重启） */
static esp_err_t spiffs_init(void)
{
    esp_vfs_spiffs_conf_t conf = {
        .base_path = "/spiffs",
        .partition_label = NULL,
        .max_files = 5,
        .format_if_mount_failed = true,
    };

    esp_err_t ret = esp_vfs_spiffs_register(&conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPIFFS register failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* 打印分区使用情况 */
    size_t total = 0, used = 0;
    if (esp_spiffs_info(NULL, &total, &used) == ESP_OK) {
        ESP_LOGI(TAG, "SPIFFS: total %u KB, used %u KB",
                 (unsigned)(total / 1024), (unsigned)(used / 1024));
    }

    ESP_LOGI(TAG, "SPIFFS initialized");
    return ESP_OK;
}

void app_main(void)
{
    ESP_LOGI(TAG, "ESP32-S3 Audio Project");

    led_init();
    led_off();

    /* 1. 初始化 SPIFFS */
    if (spiffs_init() != ESP_OK) {
        ESP_LOGE(TAG, "FATAL: SPIFFS not available, stop.");
        return;
    }

    /* 2. 初始化 I2S */
    if (audio_i2s_init() != ESP_OK) {
        ESP_LOGE(TAG, "FATAL: I2S init failed, stop.");
        return;
    }

    ESP_LOGI(TAG, "System ready");

    /* 3. 录音 5 秒（LED 常亮指示） */
    led_on();
    esp_err_t ret = recorder_start(RECORD_FILE, RECORD_SECONDS);
    led_off();

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Recording failed: %s", esp_err_to_name(ret));
        return;
    }

    /* 等待 2 秒 */
    vTaskDelay(pdMS_TO_TICKS(2000));

    /* 4. 播放录音（LED 常亮指示） */
    led_on();
    ret = player_start(RECORD_FILE);
    led_off();

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Playback failed: %s", esp_err_to_name(ret));
        return;
    }

    ESP_LOGI(TAG, "Audio demo finished");

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
