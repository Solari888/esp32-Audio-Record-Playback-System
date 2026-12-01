#include "audio_i2s.h"
#include "driver/i2s_std.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include <stdint.h>

static const char *TAG = "AUDIO_I2S";

// GPIO 定义
#define I2S_BCLK_GPIO       15
#define I2S_WS_GPIO         16

/* INMP441 数据线 */
#define INMP441_DATA_GPIO   17

/* MAX98357 数据线 */
#define MAX98357_DATA_GPIO  18

/* 32bit <-> 16bit 转换缓冲区大小（采样点）。
 *
 * 注意：这里用静态缓冲区，而不是在函数栈上开 int32_t temp_buffer[512]。
 * 512 个 int32_t = 2KB，再加上调用者自己的缓冲区（录音还有 1KB），
 * 很容易把 app_main 默认 3584 字节的栈撑爆，导致串口监视器里出现
 * "A stack overflow in task main has been detected" 之类的崩溃。
 * 本工程里录音/播放是顺序调用，静态缓冲区是安全的。
 */
#define I2S_IO_CHUNK        512
static int32_t s_io_buffer[I2S_IO_CHUNK];

/* RX：INMP441 */
static i2s_chan_handle_t rx_handle = NULL;

/* TX：MAX98357 */
static i2s_chan_handle_t tx_handle = NULL;

/* 释放 I2S 资源（初始化失败时回滚用） */
static void audio_i2s_deinit(void)
{
    if (tx_handle != NULL) {
        i2s_del_channel(tx_handle);
        tx_handle = NULL;
    }
    if (rx_handle != NULL) {
        i2s_del_channel(rx_handle);
        rx_handle = NULL;
    }
}

//I2S 初始化
esp_err_t audio_i2s_init(void)
{
    esp_err_t ret;

    /*创建 I2S RX/TX 通道*/
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);

    /* 关键修复：
     * 默认 auto_clear = false。TX 通道一旦 enable，即使我们没往里面写数据，
     * DMA 也会不停重发缓冲区里的旧数据/垃圾数据，MAX98357 就会从开机到结束
     * 一直输出很响的杂音（录音那几秒和播放结束后尤其明显）。
     * 打开 auto_clear 后，没有数据要发时 I2S 自动发送 0 → 静音。 */
    chan_cfg.auto_clear = true;

    /* 创建 RX/TX（注意参数顺序：先 TX 后 RX） */
    ret = i2s_new_channel(&chan_cfg, &tx_handle, &rx_handle);

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2S channel create failed: %s", esp_err_to_name(ret));
        tx_handle = NULL;
        rx_handle = NULL;
        return ret;
    }

    /* RX：INMP441*/
    i2s_std_config_t rx_cfg = {
        .clk_cfg =
            I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),

        .slot_cfg =
            I2S_STD_MSB_SLOT_DEFAULT_CONFIG(
                I2S_DATA_BIT_WIDTH_32BIT,
                I2S_SLOT_MODE_MONO
            ),

        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = I2S_BCLK_GPIO,
            .ws = I2S_WS_GPIO,
            .dout = I2S_GPIO_UNUSED,
            .din = INMP441_DATA_GPIO,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };

    /*TX：MAX98357*/
    i2s_std_config_t tx_cfg = {
        .clk_cfg =
            I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),

        .slot_cfg =
            I2S_STD_MSB_SLOT_DEFAULT_CONFIG(
                I2S_DATA_BIT_WIDTH_32BIT,
                I2S_SLOT_MODE_MONO
            ),

        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = I2S_BCLK_GPIO,
            .ws = I2S_WS_GPIO,
            .dout = MAX98357_DATA_GPIO,
            .din = I2S_GPIO_UNUSED,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };

    /*初始化 RX*/
    ret = i2s_channel_init_std_mode(rx_handle, &rx_cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "RX init failed: %s", esp_err_to_name(ret));
        goto fail;
    }

    /*初始化 TX*/
    ret = i2s_channel_init_std_mode(tx_handle, &tx_cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "TX init failed: %s", esp_err_to_name(ret));
        goto fail;
    }

    /*启动 RX*/
    ret = i2s_channel_enable(rx_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "RX enable failed: %s", esp_err_to_name(ret));
        goto fail;
    }

    /*启动 TX*/
    ret = i2s_channel_enable(tx_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "TX enable failed: %s", esp_err_to_name(ret));
        goto fail;
    }

    ESP_LOGI(TAG, "I2S initialized");

    return ESP_OK;

fail:
    /* 初始化失败，回收已经申请的资源，避免残留句柄 */
    audio_i2s_deinit();
    return ret;
}

/*从 INMP441 读取*/
esp_err_t audio_i2s_read(int16_t *buffer, size_t samples, size_t *samples_read)
{
    if (buffer == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (samples_read != NULL) {
        *samples_read = 0;
    }
    if (rx_handle == NULL || samples == 0) {
        return ESP_ERR_INVALID_STATE;
    }

    size_t total_samples = 0;

    while (total_samples < samples) {
        size_t need = samples - total_samples;

        if (need > I2S_IO_CHUNK) {
            need = I2S_IO_CHUNK;
        }

        size_t bytes_read = 0;

        esp_err_t ret = i2s_channel_read(
			rx_handle,
			s_io_buffer,
			need * sizeof(int32_t),
			&bytes_read,
			portMAX_DELAY
		);

        if (ret != ESP_OK) {
            return ret;
        }

        size_t count = bytes_read / sizeof(int32_t);

        /* 没有读到任何数据时直接退出，避免死循环把看门狗喂爆 */
        if (count == 0) {
            break;
        }

        /* 32bit → 16bit
         *
         * INMP441 24bit 数据左对齐在 32bit 容器高位，
         * 右移 16 位取高 16bit，满幅对应 0x7FFF。
         */
        for (size_t i = 0; i < count; i++) {
            buffer[total_samples + i] =
                (int16_t)(s_io_buffer[i] >> 16);
        }

        total_samples += count;
    }

    if (samples_read != NULL) {
        *samples_read = total_samples;
    }

    return ESP_OK;
}

/*向 MAX98357 播放*/
esp_err_t audio_i2s_write(const int16_t *buffer, size_t samples, size_t *samples_written)
{
    if (buffer == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (samples_written != NULL) {
        *samples_written = 0;
    }
    if (tx_handle == NULL || samples == 0) {
        return ESP_ERR_INVALID_STATE;
    }

    size_t total = 0;

    while (total < samples) {
        size_t count = samples - total;

        if (count > I2S_IO_CHUNK) {
            count = I2S_IO_CHUNK;
        }

        /* MAX98357 这里使用 32bit I2S。
         *
         * 16bit PCM 左移 16 位放到 32bit 帧高位。
         */
        for (size_t i = 0; i < count; i++) {
            s_io_buffer[i] = ((int32_t)buffer[total + i]) << 16;
        }

        size_t bytes_written = 0;

        esp_err_t ret = i2s_channel_write(
                tx_handle,
                s_io_buffer,
                count * sizeof(int32_t),
                &bytes_written,
                portMAX_DELAY
            );

        if (ret != ESP_OK) {
            return ret;
        }

        size_t written = bytes_written / sizeof(int32_t);

        /* 没有写进任何数据时退出，避免死循环 */
        if (written == 0) {
            break;
        }

        total += written;
    }

    if (samples_written != NULL) {
        *samples_written = total;
    }

    return ESP_OK;
}
