#ifndef RECORDER_H
#define RECORDER_H

#include <stdint.h>
#include "esp_err.h"

/* @brief 开始录音
 * @param filename 录音文件保存路径
 * @param seconds  录音时间，单位：秒
 * @return ESP_OK 表示成功
 */
esp_err_t recorder_start(const char *filename, uint32_t seconds);

#endif