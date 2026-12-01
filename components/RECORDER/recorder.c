#include "recorder.h"
#include <stdio.h>
#include <stdint.h>
#include "esp_log.h"
#include "audio_i2s.h"
#include "wav.h"

static const char *TAG = "RECORDER";

/* 一次读取512个采样点 */
#define RECORD_BUFFER_SIZE  512

/* 静态缓冲区：避免每次都把 1KB 放到主任务栈上 */
static int16_t s_record_buffer[RECORD_BUFFER_SIZE];

esp_err_t recorder_start(const char *filename, uint32_t seconds)
{
    if (filename == NULL || seconds == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    ESP_LOGI(TAG, "Start recording...");
    ESP_LOGI(TAG, "File: %s", filename);
    ESP_LOGI(TAG, "Time: %lu seconds", (unsigned long)seconds);

    /*打开文件
     * wb：
     * write binary
     */
    FILE *file = fopen(filename, "wb");

    if (file == NULL) {
        ESP_LOGE(TAG, "Failed to open file: %s", filename);
        return ESP_FAIL;
    }

    /* 先写一个空的 WAV 文件头，因为现在还不知道最终录音有多少 PCM 数据。录音结束之后再更新。*/
    if (wav_write_header(file, 0) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to write WAV header");
        fclose(file);
        return ESP_FAIL;
    }

    /* 总采样数
     * 例如： 16000Hz × 5秒 = 80000个采样点
     */
    uint32_t total_samples = SAMPLE_RATE * seconds;
    uint32_t recorded_samples = 0;
    uint32_t last_progress_sec = 0;

    /*开始循环录音*/
    while (recorded_samples < total_samples) {
        /* 本次最多只读剩余需要的采样数，避免最后一帧读超导致音频变长 */
        size_t to_read = total_samples - recorded_samples;
        if (to_read > RECORD_BUFFER_SIZE) {
            to_read = RECORD_BUFFER_SIZE;
        }

        size_t samples_read = 0;

        /* 从 INMP441 读取 PCM 数据 */
        esp_err_t ret = audio_i2s_read(
                s_record_buffer,
                to_read,
                &samples_read
            );

        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "I2S read failed: %s", esp_err_to_name(ret));
            fclose(file);
            return ret;
        }

        if (samples_read == 0) {
            ESP_LOGW(TAG, "No audio data read, abort recording");
            fclose(file);
            return ESP_FAIL;
        }

        /* 将 PCM 数据写入 WAV 文件 */
        size_t written = fwrite(
                s_record_buffer,
                sizeof(int16_t),
                samples_read,
                file
            );

        if (written != samples_read) {
            ESP_LOGE(TAG, "File write failed (%u/%u)",
                     (unsigned)written, (unsigned)samples_read);
            fclose(file);
            return ESP_FAIL;
        }

        recorded_samples += samples_read;

        /* 每录满一整秒打印一次进度，避免刷屏。
         * 原来用 recorded_samples % SAMPLE_RATE == 0 判断，
         * 因为每次读 512 个点，16000 无法被 512 整除，
         * 这个条件几乎永远不会成立，监视器里看不到进度。 */
        uint32_t progress_sec = recorded_samples / SAMPLE_RATE;
        if (progress_sec > last_progress_sec) {
            last_progress_sec = progress_sec;
            ESP_LOGI(
                TAG,
                "Recording: %lu / %lu samples (%lu%%)",
                (unsigned long)recorded_samples,
                (unsigned long)total_samples,
                (unsigned long)((uint64_t)recorded_samples * 100 / total_samples)
            );
        }
    }

    /* 计算 PCM 数据大小，每个采样点16bit = 2字节*/
    uint32_t data_size = recorded_samples * sizeof(int16_t);

    /* 更新 WAV 文件头，此时我们已经知道真正的音频数据大小了。*/
    if (wav_update_header(file, data_size) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to update WAV header");
        fclose(file);
        return ESP_FAIL;
    }

    /* 关闭文件 */
    fclose(file);

    ESP_LOGI(TAG, "Recording finished!");

    ESP_LOGI(
        TAG,
        "Audio data: %lu bytes (%lu samples)",
        (unsigned long)data_size,
        (unsigned long)recorded_samples
    );

    return ESP_OK;
}
