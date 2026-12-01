#include "player.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "esp_log.h"
#include "audio_i2s.h"
#include "wav.h"

static const char *TAG = "PLAYER";

#define PLAY_BUFFER_SIZE  512

/* 静态缓冲区：避免把 1KB 放到主任务栈上 */
static int16_t s_play_buffer[PLAY_BUFFER_SIZE];

esp_err_t player_start(const char *filename)
{
    if (filename == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    ESP_LOGI(TAG, "Start playing...");
    ESP_LOGI(TAG, "File: %s", filename);

    /* 打开 WAV 文件
     * rb：
     * read binary
     */
    FILE *file = fopen(filename, "rb");

    if (file == NULL) {
        ESP_LOGE(TAG, "Failed to open WAV file: %s", filename);
        return ESP_FAIL;
    }

    /* WAV文件头 */
    wav_header_t header;

    /* 读取WAV头 */
    size_t header_read = fread(
            &header,
            sizeof(wav_header_t),
            1,
            file
        );

    if (header_read != 1) {
        ESP_LOGE(TAG, "Failed to read WAV header");
        fclose(file);
        return ESP_FAIL;
    }

    /* 简单检查 WAV 文件格式 */
    if (memcmp(header.riff, "RIFF", 4) != 0 ||
        memcmp(header.wave, "WAVE", 4) != 0) {
        ESP_LOGE(TAG, "Invalid WAV file");
        fclose(file);
        return ESP_FAIL;
    }

    /* 防御：data_size 不允许超过文件实际大小，
     * 防止外部 WAV 头数据虚报导致读越界。 */
    fseek(file, 0, SEEK_END);
    long file_len = ftell(file);
    fseek(file, (long)sizeof(wav_header_t), SEEK_SET);

    if (file_len > (long)sizeof(wav_header_t) &&
        header.data_size > (uint32_t)(file_len - (long)sizeof(wav_header_t))) {
        ESP_LOGW(TAG, "data_size %lu exceeds file, clamp to %ld",
                 (unsigned long)header.data_size,
                 file_len - (long)sizeof(wav_header_t));
        header.data_size = (uint32_t)(file_len - (long)sizeof(wav_header_t));
    }

    ESP_LOGI(TAG, "Sample rate: %lu", (unsigned long)header.sample_rate);
    ESP_LOGI(TAG, "Channels: %d", header.num_channels);
    ESP_LOGI(TAG, "Bits: %d", header.bits_per_sample);
    ESP_LOGI(TAG, "Audio size: %lu bytes", (unsigned long)header.data_size);

    /* 检查音频格式
     *
     * 我们目前只支持：PCM，16kHz，16bit，单声道
     */
    if (header.audio_format != 1) {
        ESP_LOGE(TAG, "Not PCM audio");
        fclose(file);
        return ESP_ERR_NOT_SUPPORTED;
    }

    if (header.num_channels != AUDIO_CHANNELS) {
        ESP_LOGE(TAG, "Channels mismatch (expect %d, got %d)",
                 AUDIO_CHANNELS, header.num_channels);
        fclose(file);
        return ESP_ERR_NOT_SUPPORTED;
    }

    if (header.sample_rate != SAMPLE_RATE) {
        ESP_LOGE(TAG, "Sample rate mismatch");
        fclose(file);
        return ESP_ERR_NOT_SUPPORTED;
    }

    if (header.bits_per_sample != AUDIO_BITS) {
        ESP_LOGE(TAG, "Bits per sample mismatch");
        fclose(file);
        return ESP_ERR_NOT_SUPPORTED;
    }

    /*
     * WAV头读取完成后，文件指针已经指向PCM数据。
     */
    uint32_t remaining = header.data_size;

    /* 开始播放 */
    while (remaining > 0) {
        size_t samples_to_read = PLAY_BUFFER_SIZE;

        /* 防止读取超过剩余数据 */
        uint32_t remaining_samples = remaining / sizeof(int16_t);

        if (remaining_samples < samples_to_read) {
            samples_to_read = remaining_samples;
        }

        if (samples_to_read == 0) {
            break;
        }

        /* 读取 PCM 数据（可能短读，按实际读到的处理） */
        size_t samples_read = fread(
				s_play_buffer,
				sizeof(int16_t),
				samples_to_read,
				file
			);

        if (samples_read == 0) {
            break;
        }

        /* 将 PCM 数据发送到 MAX98357 */
        size_t samples_written = 0;

        esp_err_t ret = audio_i2s_write(
                s_play_buffer,
                samples_read,
                &samples_written
            );

        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "I2S write failed: %s", esp_err_to_name(ret));
            fclose(file);
            return ret;
        }

        /* 更新剩余数据量 */
        remaining -= samples_read * sizeof(int16_t);
    }

    fclose(file);

    ESP_LOGI(TAG, "Playback finished!");

    return ESP_OK;
}
