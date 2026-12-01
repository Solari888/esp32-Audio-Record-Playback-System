#ifndef LED_H
#define LED_H

#include "driver/gpio.h"

/* 初始化 LED（GPIO38），默认约定高电平点亮。
 * 若硬件是低电平点亮（LED 阳极接 3V3），互换 led_on/led_off 的电平即可。 */
void led_init(void);

/* 点亮 LED */
void led_on(void);

/* 熄灭 LED */
void led_off(void);

/* 翻转任意 GPIO 电平（通用工具） */
void gpio_toggle(gpio_num_t gpio_num);

#endif
