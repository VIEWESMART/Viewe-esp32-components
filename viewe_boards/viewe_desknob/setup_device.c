// SPDX-License-Identifier: Apache-2.0

#include "esp_board_manager_includes.h"

#if __has_include("esp_lcd_gc9b72.h")
#include "esp_lcd_gc9b72.h"

__attribute__((weak)) esp_err_t lcd_panel_factory_entry_t(esp_lcd_panel_io_handle_t io,
                                                          const esp_lcd_panel_dev_config_t *config,
                                                          esp_lcd_panel_handle_t *panel)
{
    gc9b72_vendor_config_t vendor = {
        .flags.use_qspi_interface = 1,
    };
    esp_lcd_panel_dev_config_t cfg = *config;
    cfg.vendor_config = &vendor;
    return esp_lcd_new_panel_gc9b72(io, &cfg, panel);
}
#endif

#if __has_include("esp_lcd_touch_cst826.h")
#include "esp_lcd_touch_cst826.h"

__attribute__((weak)) esp_err_t lcd_touch_factory_entry_t(esp_lcd_panel_io_handle_t io,
                                                          const esp_lcd_touch_config_t *config,
                                                          esp_lcd_touch_handle_t *touch)
{
    return esp_lcd_touch_new_i2c_cst826(io, config, touch);
}
#endif
