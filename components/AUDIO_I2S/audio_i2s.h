#ifndef AUDIO_I2S_H
#define AUDIO_I2S_H

#include <stddef.h>
#include "esp_err.h"

/* 音频参数 */
#define SAMPLE_RATE     16000
#define AUDIO_BITS      16
#define AUDIO_CHANNELS  1

/* 初始化 I2S */
esp_err_t audio_i2s_init(void);

/* 从 INMP441 读取音频 */
esp_err_t audio_i2s_read(int16_t *buffer,size_t samples,size_t *samples_read);

/* 向 MAX98357 播放音频 */
esp_err_t audio_i2s_write(const int16_t *buffer,size_t samples,size_t *samples_written);

#endif
