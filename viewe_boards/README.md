# VIEWE boards for ESP Board Manager

These definitions use ESP Board Manager (BMGR) `~1.0.0-beta1`. Use ESP-IDF **5.5 or later** for ESP32-S3 and ESP32-P4, and **6.1 or later** for ESP32-S31. Each directory corresponds to one [VIEWE BSP](https://github.com/VIEWESMART/Viewe-esp32-components/tree/main/bsp). BMGR owns the peripherals and device handles. Use the BSP and BMGR in separate applications to avoid initializing the same hardware twice.

| Board name for `-b` | Target | Display and touch | Other hardware |
| --- | --- | --- | --- |
| [viewe_knob_15_md50et](viewe_knob_15_md50et/) | esp32s3 | CO5300 QSPI 472×466, CST820 | Encoder, push button, LCD power |
| [viewe_uedx48480040e_wb_a](viewe_uedx48480040e_wb_a/) | esp32s3 | GC9503 RGB + 3-wire SPI 480×480, FT5x06 | PWM backlight, SDSPI |
| [viewe_uedx80480043_wb_a](viewe_uedx80480043_wb_a/) | esp32s3 | ST7262 RGB565 800×480, GT911 | PWM backlight, SDSPI, BOOT, SPIFFS |
| [viewe_esp32_p4_pi](viewe_esp32_p4_pi/) | esp32p4 | EK79007 MIPI DSI 1024×600, GT911 | ES8311, PWM backlight, SDMMC, SPIFFS |
| [viewe_smartring_plus](viewe_smartring_plus/) | esp32s3 | ST77916 QSPI 360×360 (B), CST816S | ES8311, PWM backlight, SDMMC, soft power-off, battery ADC, QMI8658A, AXP2101 (V2) |
| [viewe_ues31s043h800v480c_u](viewe_ues31s043h800v480c_u/) | esp32s31 | RGB888 800×480, GT911 | ES8389, PWM backlight, SDMMC, buzzer, WS2812, BOOT, four ADC keys, UART1, RS485, CAN |
| [viewe_desknob](viewe_desknob/) | esp32s31 | GC9B72 QSPI 360×360, CST826 | ES8311, PWM backlight, SDMMC, CCW/CW buttons, 12 WS2812s, battery ADC, SPIFFS |

## Select a board

In an activated ESP-IDF project, add the following to `main/idf_component.yml` for a local checkout of this pack.

```yaml
dependencies:
  espressif/esp_board_manager: "~1.0.0-beta1"
```

Run these commands from the application root. Change the path, target and board name together.

```sh
python3 -m pip install esp-bmgr-assist
BOARDS=/path/to/Viewe-esp32-components/viewe_boards
idf.py set-target esp32s3
idf.py bmgr -c "$BOARDS" -b viewe_knob_15_md50et
idf.py build
```

For IDF releases that mark S31 as a preview target, use `idf.py --preview set-target esp32s31`. After publication to the Component Registry, add `viewesmart/viewe_boards: "^0.1.0"` to `main/idf_component.yml`; once dependencies are resolved, BMGR discovers these boards automatically and you can run `idf.py bmgr -b <board>` without `-c`. BMGR generates `components/gen_bmgr_codes` in the application and adds the selected board's drivers. Re-run board selection after changing the definitions.

```c
#include "esp_board_manager.h"

void app_main(void)
{
    ESP_ERROR_CHECK(esp_board_manager_init());
}
```

All boards expose `display_lcd` and `lcd_touch`. The application supplies its own graphics stack. Storage uses `init_skip: true` and never formats on mount failure. With a card inserted, call `esp_board_manager_init_device_by_name("fs_sdcard")` to mount `/sdcard`. To use `fs_spiffs`, provide a formatted `data, spiffs` partition named `storage` and initialize that device to mount `/spiffs`.

## Alternate panels

After setting the matching target, select one of these variants and run `idf.py build`. Omit `-a` to return to the default panel. Both variants update the GT911 touch limits.

```sh
# ESP32-P4-Pi, 800×1280 ILI9881C DSI
idf.py bmgr -c "$BOARDS" -b viewe_esp32_p4_pi -a panel_800_1280_ili9881c

# ESP32-S3, UEDX48270043 480×272 RGB on the UEDX80480043 PCB
idf.py bmgr -c "$BOARDS" -b viewe_uedx80480043_wb_a -a panel_480_272
```

## Optional devices

Initialize each device with `esp_board_manager_init_device_by_name(name)`, then use `esp_board_manager_get_device_handle(name, &handle)`. BMGR owns the returned handle.

| Board | Device | Handle and behavior |
| --- | --- | --- |
| SmartRing Plus | `pmic_axp2101` | `i2c_master_dev_handle_t`. V2 enables ALDO3 at 3.3 V and sets charging to 300 mA for the stock battery. Initialize before using the V2 peripheral rail. V1 returns `ESP_ERR_NOT_FOUND`. |
| SmartRing Plus | `imu_qmi8658a` | `qmi8658_dev_t *`. Accelerometer (±2 g) and gyroscope at 250 Hz, INT1 on GPIO42. |
| UES31 | `can_bus` | `twai_node_handle_t`. CAN at 500 kbit/s, TX GPIO53, RX GPIO54. |

## Hardware notes

- On the AMOLED knob, `lcd_power` drives GPIO17 high before panel reset. Use the full 472×466 address window without a gap.
- The GC9503 uses GPIO47 for commands before releasing it for SD chip select. The BMGR pin warning is expected. Keep the display dependency on `fs_sdcard` and unmount SD before cycling the panel.
- On UEDX8048, `touch_reset` holds GPIO38 low for 10 ms and waits 100 ms after release before BMGR probes the GT911. The driver skips its own reset because INT is unconnected.
- P4-Pi uses the BSP's default EK79007 option with two 600 Mbps lanes, PHY LDO3 and SD slot 0 on LDO4. Audio uses I2S0 with the BSP pinout. The original BSP defaults to I2S1.
- SmartRing Plus uses the B panel sequence and 384× MCLK. Pass `mclk_multiple = 384` when opening the codec. The touch controller, codec, IMU and V2 PMIC share I2C0 (SDA 8, SCL 9). GPIO1 is the V1 battery input. Keep GPIO47 low except for a deliberate power-off pulse of about 3.5 s.
- UES31 uses a 24-bit RGB888 bus at 22 MHz with the two low bits of each color disconnected. ES8389 derives its clock from BCLK while I2S routes MCLK to GPIO48. When mounting `fs_sdcard`, `sdcard_power` drives GPIO57 low and waits 200 ms automatically. Power-off drives GPIO57 high. SW3–SW6 share ADC1 channel 0 on GPIO42. UART1 and UART2 use BMGR's default 115200 8N1. The RS485 transceiver controls direction in hardware.
- DeskNob uses I2C0 for ES8311 and I2C1 for CST826. GPIO51 measures the divided supply rail, which USB power can raise. The two rotation inputs are active-low buttons.
- SmartRing Plus and DeskNob expose the LCD TE signal on GPIO38 and GPIO19 respectively. The application controls synchronization.
