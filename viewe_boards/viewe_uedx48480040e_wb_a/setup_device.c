// SPDX-License-Identifier: Apache-2.0

#include "esp_board_manager_includes.h"

#if __has_include("esp_lcd_gc9503.h")
#include "esp_lcd_gc9503.h"
#include "esp_lcd_panel_io_interface.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// GC9503 can fail before or after releasing GPIO47. Track the synchronous
// command IO release so neither failure path leaks or deletes it twice.
typedef struct {
    esp_lcd_panel_io_t base;
    esp_lcd_panel_io_handle_t io;
} init_io_t;

static esp_err_t send_command(esp_lcd_panel_io_t *base, int cmd, const void *data, size_t size)
{
    return esp_lcd_panel_io_tx_param(((init_io_t *)base)->io, cmd, data, size);
}

static esp_err_t release_io(esp_lcd_panel_io_t *base)
{
    init_io_t *init = (init_io_t *)base;
    esp_err_t err = esp_lcd_panel_io_del(init->io);
    if (err == ESP_OK) {
        init->io = NULL;
    }
    return err;
}

__attribute__((weak)) esp_err_t lcd_panel_factory_entry_t(esp_lcd_panel_io_handle_t io,
                                                          const esp_lcd_panel_dev_config_t *config,
                                                          esp_lcd_panel_handle_t *panel)
{
    dev_display_lcd_config_t *lcd = NULL;
    esp_err_t err = esp_board_device_get_config("display_lcd", (void **)&lcd);
    if (err != ESP_OK || !lcd) {
        // BMGR skips IO cleanup when auto_del_panel_io is set.
        esp_lcd_panel_io_del(io);
        return err != ESP_OK ? err : ESP_ERR_INVALID_STATE;
    }
    gc9503_vendor_config_t vendor = {
        .rgb_config = &lcd->sub_cfg.rgb_3wire_spi.rgb_panel_config,
        .flags.auto_del_panel_io = lcd->sub_cfg.rgb_3wire_spi.auto_del_panel_io,
    };
    esp_lcd_panel_dev_config_t cfg = *config;
    cfg.vendor_config = &vendor;
    if (!vendor.flags.auto_del_panel_io) {
        return esp_lcd_new_panel_gc9503(io, &cfg, panel);
    }
    init_io_t init = {
        .base = {.tx_param = send_command, .del = release_io},
        .io = io,
    };
    err = esp_lcd_new_panel_gc9503(&init.base, &cfg, panel);
    if (err == ESP_OK) {
        // Allow the BSP's settling time before FT5x06 probing or SD use.
        vTaskDelay(pdMS_TO_TICKS(150));
    } else if (init.io) {
        esp_lcd_panel_io_del(init.io);
    }
    return err;
}
#endif

#if __has_include("esp_lcd_touch_ft5x06.h")
#include "esp_lcd_touch_ft5x06.h"

__attribute__((weak)) esp_err_t lcd_touch_factory_entry_t(esp_lcd_panel_io_handle_t io,
                                                          const esp_lcd_touch_config_t *config,
                                                          esp_lcd_touch_handle_t *touch)
{
    return esp_lcd_touch_new_i2c_ft5x06(io, config, touch);
}
#endif
