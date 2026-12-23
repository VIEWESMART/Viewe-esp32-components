// SPDX-License-Identifier: Apache-2.0

#include "sdkconfig.h"

#if CONFIG_ESP_BOARD_DEV_CUSTOM_SUPPORT && __has_include("gen_board_device_custom.h") && __has_include("driver/i2c_master.h")
#include <stdlib.h>
#include "driver/i2c_master.h"
#include "esp_board_manager_includes.h"
#include "esp_log.h"
#include "gen_board_device_custom.h"

// Never release the bus while an I2C driver endpoint is still attached.
static esp_err_t release_i2c(const char *bus_name, i2c_master_dev_handle_t dev, void **failed_handle)
{
    if (dev) {
        esp_err_t err = i2c_master_bus_rm_device(dev);
        if (err != ESP_OK) {
            // BMGR marks a failed init with a non-NULL handle as incomplete cleanup.
            if (failed_handle) {
                *failed_handle = dev;
            }
            return err;
        }
    }
    return esp_board_periph_unref_handle(bus_name);
}

#if __has_include("qmi8658.h")
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#undef M_PI
#include "qmi8658.h"

static esp_err_t configure_imu(qmi8658_dev_t *imu)
{
    // Both engines must be stopped before changing the range or sample rate.
    esp_err_t err = qmi8658_enable_sensors(imu, QMI8658_DISABLE_ALL);
    if (err == ESP_OK) {
        err = qmi8658_set_accel_range(imu, QMI8658_ACCEL_RANGE_2G);
    }
    if (err == ESP_OK) {
        err = qmi8658_set_accel_odr(imu, QMI8658_ACCEL_ODR_250HZ);
    }
    if (err == ESP_OK) {
        err = qmi8658_set_gyro_odr(imu, QMI8658_GYRO_ODR_250HZ);
    }
    if (err == ESP_OK) {
        err = qmi8658_enable_sensors(imu, QMI8658_ENABLE_ACCEL | QMI8658_ENABLE_GYRO);
    }
    if (err == ESP_OK) {
        qmi8658_set_accel_unit_mps2(imu, true);
        vTaskDelay(pdMS_TO_TICKS(20));
        // Discard the first, potentially saturated frame as in bsp_imu.c.
        float x, y, z;
        err = qmi8658_read_accel(imu, &x, &y, &z);
    }
    return err;
}

static int imu_init(void *config, int size, void **handle)
{
    const dev_custom_imu_qmi8658a_config_t *cfg = config;
    if (!cfg || size != sizeof(*cfg) || !handle || cfg->peripheral_count != 2 ||
        cfg->i2c_addr != QMI8658_ADDRESS_HIGH) {
        return ESP_ERR_INVALID_ARG;
    }
    *handle = NULL;
    i2c_master_bus_handle_t bus = NULL;
    esp_err_t err = esp_board_periph_ref_handle(cfg->peripheral_names[0], (void **)&bus);
    if (err != ESP_OK) {
        return err;
    }
    periph_gpio_handle_t *int1 = NULL;
    qmi8658_dev_t *imu = NULL;
    err = esp_board_periph_ref_handle(cfg->peripheral_names[1], (void **)&int1);
    if (err != ESP_OK) {
        goto cleanup;
    }
    if (int1->gpio_num != cfg->int1_gpio_num) {
        err = ESP_ERR_INVALID_ARG;
        goto cleanup;
    }
    imu = calloc(1, sizeof(*imu));
    if (!imu) {
        err = ESP_ERR_NO_MEM;
        goto cleanup;
    }
    // qmi8658_init checks WHO_AM_I but leaves dev_handle attached on failure.
    err = qmi8658_init(imu, bus, QMI8658_ADDRESS_HIGH);
    if (err == ESP_OK) {
        err = configure_imu(imu);
        if (err == ESP_OK) {
            *handle = imu;
            return ESP_OK;
        }
        if (qmi8658_enable_sensors(imu, QMI8658_DISABLE_ALL) != ESP_OK) {
            ESP_LOGE("QMI8658", "Failed to stop sensors during rollback");
        }
    }

cleanup:
    if (int1) {
        esp_err_t gpio_err = esp_board_periph_unref_handle(cfg->peripheral_names[1]);
        if (gpio_err != ESP_OK) {
            err = gpio_err;
        }
    }
    esp_err_t cleanup_err = release_i2c(cfg->peripheral_names[0], imu ? imu->dev_handle : NULL, handle);
    free(imu);
    return cleanup_err != ESP_OK ? cleanup_err : err;
}

static int imu_deinit(void *handle)
{
    dev_custom_imu_qmi8658a_config_t *cfg = NULL;
    esp_err_t err = esp_board_device_get_config_by_handle(handle, (void **)&cfg);
    if (err != ESP_OK) {
        return err;
    }
    qmi8658_dev_t *imu = handle;
    err = qmi8658_enable_sensors(imu, QMI8658_DISABLE_ALL);
    esp_err_t bus_err = release_i2c(cfg->peripheral_names[0], imu->dev_handle, NULL);
    esp_err_t gpio_err = esp_board_periph_unref_handle(cfg->peripheral_names[1]);
    free(imu);
    if (bus_err != ESP_OK) {
        return bus_err;
    }
    return gpio_err != ESP_OK ? gpio_err : err;
}

CUSTOM_DEVICE_IMPLEMENT(imu_qmi8658a, imu_init, imu_deinit);
#endif

#define AXP_TIMEOUT_MS 200

static esp_err_t axp_read(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t *value)
{
    return i2c_master_transmit_receive(dev, &reg, 1, value, 1, AXP_TIMEOUT_MS);
}

static esp_err_t axp_write(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t value)
{
    const uint8_t data[] = {reg, value};
    return i2c_master_transmit(dev, data, sizeof(data), AXP_TIMEOUT_MS);
}

static esp_err_t configure_axp(i2c_master_dev_handle_t dev, const dev_custom_pmic_axp2101_config_t *cfg)
{
    // SmartRing Plus V2 stock cell. Set charge limits before enabling charging.
    const struct {
        uint8_t reg;
        uint8_t mask;
        uint8_t value;
    } settings[] = {
        {0x94, 0x1f, (cfg->aldo3_mv - 500) / 100},        // ALDO3, 100 mV steps
        {0x90, 0x04, 0x04},                               // Enable ALDO3
        {0x68, 0x01, 0x01},                               // Battery detection
        {0x30, 0x01, 0x01},                               // Battery voltage ADC
        {0x64, 0x07, 0x03},                               // 4.2 V
        {0x61, 0x0f, 0x03},                               // Precharge 75 mA
        {0x62, 0x1f, 8 + (cfg->charge_ma - 200) / 100},   // 300 mA
        {0x63, 0x1f, 0x11},                               // Terminate at 25 mA
        {0x18, 0x0a, 0x0a},                               // Charger and fuel gauge
    };
    enum { COUNT = sizeof(settings) / sizeof(settings[0]) };
    uint8_t saved[COUNT];
    for (int i = 0; i < COUNT; ++i) {
        esp_err_t err = axp_read(dev, settings[i].reg, &saved[i]);
        if (err != ESP_OK) {
            return err;
        }
    }
    for (int i = 0; i < COUNT; ++i) {
        uint8_t value = (saved[i] & ~settings[i].mask) | settings[i].value;
        if (value == saved[i]) {
            continue;
        }
        esp_err_t err = axp_write(dev, settings[i].reg, value);
        if (err != ESP_OK) {
            // A failed transfer may still have reached the PMIC.
            for (int j = i; j >= 0; --j) {
                if ((saved[j] & settings[j].mask) != settings[j].value &&
                    axp_write(dev, settings[j].reg, saved[j]) != ESP_OK) {
                    ESP_LOGE("AXP2101", "Failed to restore register 0x%02x", settings[j].reg);
                }
            }
            return err;
        }
    }
    return ESP_OK;
}

static int pmic_init(void *config, int size, void **handle)
{
    const dev_custom_pmic_axp2101_config_t *cfg = config;
    if (!cfg || size != sizeof(*cfg) || !handle || cfg->peripheral_count != 1 ||
        cfg->i2c_addr != 0x34 || cfg->chip_id_reg != 0x03 || cfg->chip_id != 0x4a ||
        cfg->aldo3_mv != 3300 || cfg->charge_ma != 300) {
        return ESP_ERR_INVALID_ARG;
    }
    *handle = NULL;
    i2c_master_bus_handle_t bus = NULL;
    esp_err_t err = esp_board_periph_ref_handle(cfg->peripheral_name, (void **)&bus);
    if (err != ESP_OK) {
        return err;
    }
    const i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = cfg->i2c_addr,
        .scl_speed_hz = 400000,
    };
    i2c_master_dev_handle_t dev = NULL;
    // V1 has no PMIC. Preserve actual bus errors (e.g. a timeout).
    err = i2c_master_probe(bus, cfg->i2c_addr, AXP_TIMEOUT_MS);
    if (err == ESP_OK) {
        err = i2c_master_bus_add_device(bus, &dev_cfg, &dev);
    }
    if (err == ESP_OK) {
        uint8_t id;
        err = axp_read(dev, cfg->chip_id_reg, &id);
        if (err == ESP_OK && id != cfg->chip_id) {
            err = ESP_ERR_NOT_FOUND;
        }
    }
    if (err == ESP_OK) {
        err = configure_axp(dev, cfg);
    }
    if (err != ESP_OK) {
        esp_err_t cleanup = release_i2c(cfg->peripheral_name, dev, handle);
        return cleanup != ESP_OK ? cleanup : err;
    }
    *handle = dev;
    return ESP_OK;
}

static int pmic_deinit(void *handle)
{
    dev_custom_pmic_axp2101_config_t *cfg = NULL;
    esp_err_t err = esp_board_device_get_config_by_handle(handle, (void **)&cfg);
    if (err != ESP_OK) {
        return err;
    }
    // Leave the shared peripheral rail powered for other consumers.
    return release_i2c(cfg->peripheral_name, handle, NULL);
}

CUSTOM_DEVICE_IMPLEMENT(pmic_axp2101, pmic_init, pmic_deinit);
#endif
