// SPDX-License-Identifier: Apache-2.0

#include "esp_board_manager_includes.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"

// With INT disconnected the GT911 driver's 10 ms wait is too short.
// Follow bsp_touch_new() before BMGR probes the I2C addresses.
static int set_touch_reset(void *context, const char *device_name, bool power_on)
{
    periph_gpio_handle_t *rst = NULL;
    esp_err_t err = esp_board_periph_get_handle("gpio_touch_reset", (void **)&rst);
    if (err != ESP_OK || !rst) {
        return err != ESP_OK ? err : ESP_ERR_INVALID_STATE;
    }
    err = gpio_set_level(rst->gpio_num, 0);
    if (err != ESP_OK || !power_on) {
        return err;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
    err = gpio_set_level(rst->gpio_num, 1);
    if (err == ESP_OK) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    return err;
}

static const dev_power_ctrl_custom_ops_t touch_reset_ops = {
    .set_power = set_touch_reset,
};
DEVICE_EXTRA_FUNC_REGISTER(touch_reset, &touch_reset_ops);

#if __has_include("esp_lcd_touch_gt911.h")
#include "esp_lcd_touch_gt911.h"

__attribute__((weak)) esp_err_t lcd_touch_factory_entry_t(esp_lcd_panel_io_handle_t io,
                                                          const esp_lcd_touch_config_t *config,
                                                          esp_lcd_touch_handle_t *touch)
{
    return esp_lcd_touch_new_i2c_gt911(io, config, touch);
}
#endif
