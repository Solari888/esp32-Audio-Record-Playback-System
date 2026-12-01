#ifndef PLAYER_H
#define PLAYER_H

#include "esp_err.h"

/* @brief 播放 WAV 音频文件
 * @param filename WAV文件路径
 * @return ESP_OK 表示成功
 */
esp_err_t player_start(const char *filename);

#endif