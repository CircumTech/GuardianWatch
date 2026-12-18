#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "esp_err.h"
#include "data_manager.h"

typedef enum {
    BLE_EVT_CONNECTED, BLE_EVT_DISCONNECTED, BLE_EVT_AUTH_OK, BLE_EVT_AUTH_FAIL
} ble_event_t;

typedef void (*ble_event_cb_t)(ble_event_t event, void *data);
esp_err_t ble_manager_init(ble_event_cb_t cb);
esp_err_t ble_manager_start_advertising(void);
esp_err_t ble_manager_stop_advertising(void);
esp_err_t ble_manager_disconnect(void);
esp_err_t ble_manager_enable_trusted_services(void);
esp_err_t ble_manager_notify_telemetry(const telemetry_packet_t *p);
esp_err_t ble_manager_notify_ppg(const uint8_t *data, size_t len);
esp_err_t ble_manager_notify_ecg(const uint8_t *data, size_t len);
esp_err_t ble_manager_notify_battery(uint8_t percent);
bool ble_manager_is_authed(void);
bool ble_manager_is_connected(void);
