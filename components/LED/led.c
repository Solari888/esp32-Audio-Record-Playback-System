#include "led.h"
#include "driver/gpio.h"
#include "esp_log.h"

static const char *TAG = "LED";

void led_init(void)
{
    gpio_config_t cfg = {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = 1ULL << GPIO_NUM_38,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .pull_up_en = GPIO_PULLUP_DISABLE,
    };

    esp_err_t err = gpio_config(&cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "gpio_config() error: %s", esp_err_to_name(err));
        return;
    }

    /* 初始熄灭 */
    gpio_set_level(GPIO_NUM_38, 0);
}

void led_on(void)
{
    gpio_set_level(GPIO_NUM_38, 1);
}

void led_off(void)
{
    gpio_set_level(GPIO_NUM_38, 0);
}

void gpio_toggle(gpio_num_t gpio_num)
{
    gpio_set_level(gpio_num, !gpio_get_level(gpio_num));
}
