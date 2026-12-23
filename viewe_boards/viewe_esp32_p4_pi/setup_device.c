// SPDX-License-Identifier: Apache-2.0

#include "esp_board_manager_includes.h"

#if __has_include("esp_lcd_ek79007.h")
#include "esp_lcd_ek79007.h"

__attribute__((weak)) esp_err_t lcd_dsi_panel_factory_entry_t(esp_lcd_dsi_bus_handle_t bus,
                                                              dev_display_lcd_config_t *lcd,
                                                              dev_display_lcd_handles_t *handles)
{
    ek79007_vendor_config_t vendor = {
        .mipi_config.dsi_bus = bus,
        .mipi_config.dpi_config = &lcd->sub_cfg.dsi.dpi_config,
    };
    esp_lcd_panel_dev_config_t cfg = {
        .reset_gpio_num = lcd->sub_cfg.dsi.reset_gpio_num,
        .flags.reset_active_high = lcd->sub_cfg.dsi.reset_active_high,
        .rgb_ele_order = lcd->rgb_ele_order,
        .bits_per_pixel = lcd->bits_per_pixel,
        .data_endian = lcd->data_endian,
        .vendor_config = &vendor,
    };
    return esp_lcd_new_panel_ek79007(handles->io_handle, &cfg, &handles->panel_handle);
}
#endif

#if __has_include("esp_lcd_touch_gt911.h")
#include "esp_lcd_touch_gt911.h"

__attribute__((weak)) esp_err_t lcd_touch_factory_entry_t(esp_lcd_panel_io_handle_t io,
                                                          const esp_lcd_touch_config_t *config,
                                                          esp_lcd_touch_handle_t *touch)
{
    return esp_lcd_touch_new_i2c_gt911(io, config, touch);
}
#endif
