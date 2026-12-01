#ifndef WAV_H
#define WAV_H

#include <stdint.h>
#include <stdio.h>
#include "esp_err.h"

typedef struct {
    char riff[4];
    uint32_t file_size;
    char wave[4];
    char fmt[4];
    uint32_t fmt_size;
    uint16_t audio_format;
    uint16_t num_channels;
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t block_align;
    uint16_t bits_per_sample;
    char data[4];
    uint32_t data_size;
} wav_header_t;

/* 创建 WAV 文件头 */
void wav_create_header(
    wav_header_t *header,
    uint32_t data_size
);

/* 写 WAV 文件头
 * @return ESP_OK 表示写成功
 */
esp_err_t wav_write_header(
    FILE *file,
    uint32_t data_size
);

/* 更新 WAV 文件头（回到文件开头重写）
 * @return ESP_OK 表示写成功
 */
esp_err_t wav_update_header(
    FILE *file,
    uint32_t data_size
);

#endif
