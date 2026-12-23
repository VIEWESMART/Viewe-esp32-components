// SPDX-License-Identifier: Apache-2.0

#include "esp_board_manager_includes.h"

#if __has_include("esp_lcd_touch_gt911.h")
#include "esp_lcd_touch_gt911.h"

__attribute__((weak)) esp_err_t lcd_touch_factory_entry_t(esp_lcd_panel_io_handle_t io,
                                                          const esp_lcd_touch_config_t *config,
                                                          esp_lcd_touch_handle_t *touch)
{
    return esp_lcd_touch_new_i2c_gt911(io, config, touch);
}
#endif

#if CONFIG_ESP_BOARD_DEV_POWER_CTRL_SUB_CUSTOM_SUPPORT && __has_include("driver/gpio.h")
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static int sdcard_power_init(const dev_power_ctrl_config_t *cfg, void **context)
{
    // BMGR holds the GPIO reference for the lifetime of the controller.
    const dev_power_ctrl_custom_sub_config_t *power = &cfg->sub_cfg.custom;
    if (power->periph_count != 1) {
        return ESP_ERR_INVALID_ARG;
    }
    return esp_board_periph_get_handle(power->periph_names[0], context);
}

static int set_sdcard_power(void *context, const char *device_name, bool power_on)
{
    const periph_gpio_handle_t *pin = context;
    esp_err_t err = gpio_set_level(pin->gpio_num, power_on ? 0 : 1);
    if (err == ESP_OK && power_on) {
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    return err;
}

static const dev_power_ctrl_custom_ops_t sdcard_power_ops = {
    .init = sdcard_power_init,
    .set_power = set_sdcard_power,
};
DEVICE_EXTRA_FUNC_REGISTER(sdcard_power, &sdcard_power_ops);
#endif

#if CONFIG_ESP_BOARD_DEV_CUSTOM_SUPPORT && __has_include("gen_board_device_custom.h")
#if __has_include("esp_twai_onchip.h") && CONFIG_SOC_TWAI_SUPPORTED && __has_include("esp_twai.h")
#include "esp_twai.h"
#include "esp_twai_onchip.h"
#include "gen_board_device_custom.h"

static int can_bus_init(void *config, int size, void **handle)
{
    const dev_custom_can_bus_config_t *cfg = config;
    if (!cfg || size != sizeof(*cfg) || !handle || cfg->bitrate <= 0) {
        return ESP_ERR_INVALID_ARG;
    }
    *handle = NULL;
    const twai_onchip_node_config_t node_cfg = {
        .io_cfg = {
            .tx = cfg->tx_gpio_num,
            .rx = cfg->rx_gpio_num,
            .quanta_clk_out = GPIO_NUM_NC,
            .bus_off_indicator = GPIO_NUM_NC,
        },
        .bit_timing.bitrate = cfg->bitrate,
        .fail_retry_cnt = 3,
        .tx_queue_depth = 8,
    };
    twai_node_handle_t node = NULL;
    esp_err_t err = twai_new_node_onchip(&node_cfg, &node);
    if (err != ESP_OK) {
        return err;
    }
    err = twai_node_enable(node);
    if (err != ESP_OK) {
        esp_err_t cleanup = twai_node_delete(node);
        if (cleanup != ESP_OK) {
            *handle = node; // Tell BMGR rollback was incomplete.
            return cleanup;
        }
        return err;
    }
    *handle = node;
    return ESP_OK;
}

static int can_bus_deinit(void *handle)
{
    esp_err_t err = twai_node_disable(handle);
    return err == ESP_OK ? twai_node_delete(handle) : err;
}

CUSTOM_DEVICE_IMPLEMENT(can_bus, can_bus_init, can_bus_deinit);
#endif
#endif
