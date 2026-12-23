// SPDX-License-Identifier: Apache-2.0

#include "esp_board_manager_includes.h"

#if __has_include("esp_lcd_co5300.h")
#include "esp_lcd_co5300.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// From bsp/bsp_knob_15_md50et/bsp_knob_15_md50et.c
static const co5300_lcd_init_cmd_t s_lcd_init_cmds[] = {
    {0xFE, (uint8_t[]){0x00}, 0, 0},
    {0xC4, (uint8_t[]){0x80}, 1, 0},
    {0x3A, (uint8_t[]){0x55}, 1, 0},
    {0x35, (uint8_t[]){0x00}, 0, 10},
    {0x53, (uint8_t[]){0x20}, 1, 10},
    {0x51, (uint8_t[]){0xFF}, 1, 10},
    {0x63, (uint8_t[]){0xFF}, 1, 10},
    {0x2A, (uint8_t[]){0x00, 0x00, 0x01, 0xD7}, 4, 0}, /* 0 .. 471 <-> 472 宽 */
    {0x2B, (uint8_t[]){0x00, 0x00, 0x01, 0xD1}, 4, 0},
    {0x11, (uint8_t[]){0x00}, 0, 60},
    {0x29, (uint8_t[]){0x00}, 0, 0},
};

__attribute__((weak)) esp_err_t lcd_panel_factory_entry_t(esp_lcd_panel_io_handle_t io,
                                                          const esp_lcd_panel_dev_config_t *config,
                                                          esp_lcd_panel_handle_t *panel)
{
    // Match backlight_init() after BMGR asserts GPIO17, before panel reset.
    vTaskDelay(pdMS_TO_TICKS(20));
    co5300_vendor_config_t vendor = {
        .init_cmds = s_lcd_init_cmds,
        .init_cmds_size = sizeof(s_lcd_init_cmds) / sizeof(s_lcd_init_cmds[0]),
        .flags.use_qspi_interface = 1,
    };
    esp_lcd_panel_dev_config_t cfg = *config;
    cfg.vendor_config = &vendor;
    return esp_lcd_new_panel_co5300(io, &cfg, panel);
}
#endif

#if __has_include("esp_lcd_touch_cst820.h")
#include "esp_lcd_touch_cst820.h"

__attribute__((weak)) esp_err_t lcd_touch_factory_entry_t(esp_lcd_panel_io_handle_t io,
                                                          const esp_lcd_touch_config_t *config,
                                                          esp_lcd_touch_handle_t *touch)
{
    return esp_lcd_touch_new_i2c_cst820(io, config, touch);
}
#endif
