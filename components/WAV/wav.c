#include "wav.h"
#include <string.h>

void wav_create_header(wav_header_t *header, uint32_t data_size)
{
    memcpy(header->riff, "RIFF", 4);
    header->file_size = 36 + data_size;
    memcpy(header->wave, "WAVE", 4);
    memcpy(header->fmt, "fmt ", 4);
    header->fmt_size = 16;

    /* PCM */
    header->audio_format = 1;

    /* 单声道 */
    header->num_channels = 1;

    /* 16kHz */
    header->sample_rate = 16000;

    /* 16bit */
    header->bits_per_sample = 16;
    header->byte_rate = 16000 * 1 * 16 / 8;
    header->block_align = 1 * 16 / 8;
    memcpy(header->data, "data", 4);
    header->data_size = data_size;
}

esp_err_t wav_write_header(FILE *file, uint32_t data_size)
{
    wav_header_t header;

    if (file == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    wav_create_header(&header, data_size);

    if (fwrite(&header, sizeof(header), 1, file) != 1) {
        return ESP_FAIL;
    }

    return ESP_OK;
}

esp_err_t wav_update_header(FILE *file, uint32_t data_size)
{
    wav_header_t header;

    if (file == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    wav_create_header(&header, data_size);

    /* 回到文件开头 */
    if (fseek(file, 0, SEEK_SET) != 0) {
        return ESP_FAIL;
    }

    if (fwrite(&header, sizeof(header), 1, file) != 1) {
        return ESP_FAIL;
    }

    /*回到文件末尾*/
    if (fseek(file, 0, SEEK_END) != 0) {
        return ESP_FAIL;
    }

    return ESP_OK;
}
