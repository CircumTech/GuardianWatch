/* Guardian Watch v1. One encrypted GATT service per peripheral. */
#include "esp_random.h"
#include "ble_manager.h"
#include "security_manager.h"
#include "data_manager.h"
#include "power_manager.h"

#include "esp_log.h"
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_gatt_common_api.h"
#include "esp_gatt_defs.h"
#include "esp_timer.h"

#include <string.h>

static const char *TAG = "ble";

/* ------------------------------------------------------------------
 * UUIDs
 *
 * Custom 128-bit UUIDs share base 0000xxxx-0000-1000-8000-00805F9B34FB.
 * The "xxxx" is encoded little-endian in the first two bytes.
 * ------------------------------------------------------------------ */

static uint8_t s_svc_device_uuid[16] = {0x90, 0x5c, 0xb2, 0x79, 0x00, 0x68, 0xb7, 0xa4, 0x63, 0x41, 0xc6, 0xc6, 0x59, 0x8d, 0x0a, 0x3d};
static uint8_t s_chr_dev_id_uuid[16] = {0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x9c, 0x01, 0x4a, 0x11, 0x11, 0x10, 0x0c, 0x4a, 0x8e};
static uint8_t s_chr_chall_uuid[16] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x9c, 0x01, 0x4a, 0x11, 0x11, 0x10, 0x0c, 0x4a, 0x8e};
static uint8_t s_chr_resp_uuid[16] = {0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x9c, 0x01, 0x4a, 0x11, 0x11, 0x10, 0x0c, 0x4a, 0x8e};
static uint8_t s_chr_vitals_uuid[16] = {0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x9c, 0x01, 0x4a, 0x11, 0x11, 0x10, 0x0c, 0x4a, 0x8e};
static uint8_t s_chr_batt_lvl_uuid[16] = {0x88, 0xbc, 0x31, 0x2a, 0x96, 0x9b, 0x61, 0xb0, 0x3f, 0x47, 0x62, 0x50, 0xd5, 0xee, 0x59, 0xf4};
static const uint8_t s_desc_cccd_uuid[2] = {0x02,0x29};

enum {
    IDX_SVC_DEVICE = 0,
    IDX_CHAR_DEV_ID,
    IDX_CHAR_DEV_ID_VAL,
    IDX_CHAR_CHALL,
    IDX_CHAR_CHALL_VAL,
    IDX_CHAR_RESP,
    IDX_CHAR_RESP_VAL,
    IDX_CHAR_VITALS,
    IDX_CHAR_VITALS_VAL,
    IDX_CHAR_VITALS_CFG,

    IDX_CHAR_BATT_LVL,
    IDX_CHAR_BATT_LVL_VAL,
    IDX_CHAR_BATT_LVL_CFG,

    IDX_NB,
};

/* Static storage for read attributes */
static uint8_t s_dev_id_value[8] = {0};
static uint8_t s_resp_value[32]  = {0};
static uint8_t s_request[48];
static uint8_t s_batt_value[1]   = {100};

/* ------------------------------------------------------------------
 * GATT attribute table
 * ------------------------------------------------------------------ */
static const esp_gatts_attr_db_t s_gatt_db[IDX_NB] = {

    /* ---------- Device Service ---------- */
    [IDX_SVC_DEVICE] = {
        {ESP_GATT_AUTO_RSP},
        {ESP_UUID_LEN_16, (uint8_t *)&(uint16_t){ESP_GATT_UUID_PRI_SERVICE},
         ESP_GATT_PERM_READ, sizeof(s_svc_device_uuid), sizeof(s_svc_device_uuid),
         (uint8_t *)s_svc_device_uuid}
    },
    [IDX_CHAR_DEV_ID] = {
        {ESP_GATT_AUTO_RSP},
        {ESP_UUID_LEN_16, (uint8_t *)&(uint16_t){ESP_GATT_UUID_CHAR_DECLARE},
         ESP_GATT_PERM_READ, sizeof(uint8_t), sizeof(uint8_t),
         (uint8_t *)&(uint8_t){ESP_GATT_CHAR_PROP_BIT_READ}}
    },
    [IDX_CHAR_DEV_ID_VAL] = {
        {ESP_GATT_AUTO_RSP},
        {ESP_UUID_LEN_128, (uint8_t *)s_chr_dev_id_uuid,
         ESP_GATT_PERM_READ_ENCRYPTED, sizeof(s_dev_id_value), sizeof(s_dev_id_value),
         s_dev_id_value}
    },
    [IDX_CHAR_CHALL] = {
        {ESP_GATT_AUTO_RSP},
        {ESP_UUID_LEN_16, (uint8_t *)&(uint16_t){ESP_GATT_UUID_CHAR_DECLARE},
         ESP_GATT_PERM_READ, sizeof(uint8_t), sizeof(uint8_t),
         (uint8_t *)&(uint8_t){ESP_GATT_CHAR_PROP_BIT_WRITE}}
    },
    [IDX_CHAR_CHALL_VAL] = {
        {ESP_GATT_AUTO_RSP},
        {ESP_UUID_LEN_128, (uint8_t *)s_chr_chall_uuid,
         ESP_GATT_PERM_WRITE_ENCRYPTED, 48, 0, s_request}
    },
    [IDX_CHAR_RESP] = {
        {ESP_GATT_AUTO_RSP},
        {ESP_UUID_LEN_16, (uint8_t *)&(uint16_t){ESP_GATT_UUID_CHAR_DECLARE},
         ESP_GATT_PERM_READ, sizeof(uint8_t), sizeof(uint8_t),
         (uint8_t *)&(uint8_t){ESP_GATT_CHAR_PROP_BIT_READ}}
    },
    [IDX_CHAR_RESP_VAL] = {
        {ESP_GATT_AUTO_RSP},
        {ESP_UUID_LEN_128, (uint8_t *)s_chr_resp_uuid,
         ESP_GATT_PERM_READ_ENCRYPTED, sizeof(s_resp_value), 0, s_resp_value}
    },
    [IDX_CHAR_VITALS] = {
        {ESP_GATT_AUTO_RSP},
        {ESP_UUID_LEN_16, (uint8_t *)&(uint16_t){ESP_GATT_UUID_CHAR_DECLARE},
         ESP_GATT_PERM_READ, sizeof(uint8_t), sizeof(uint8_t),
         (uint8_t *)&(uint8_t){ESP_GATT_CHAR_PROP_BIT_NOTIFY}}
    },
    [IDX_CHAR_VITALS_VAL] = {
        {ESP_GATT_AUTO_RSP},
        {ESP_UUID_LEN_128, (uint8_t *)s_chr_vitals_uuid,
         ESP_GATT_PERM_READ, sizeof(telemetry_packet_t), 0, NULL}
    },
    [IDX_CHAR_VITALS_CFG] = {
        {ESP_GATT_AUTO_RSP},
        {ESP_UUID_LEN_16, (uint8_t *)s_desc_cccd_uuid,
         ESP_GATT_PERM_READ_ENCRYPTED | ESP_GATT_PERM_WRITE_ENCRYPTED, 2, 2,
         (uint8_t *)&(uint16_t){0}}
    },

    [IDX_CHAR_BATT_LVL] = {
        {ESP_GATT_AUTO_RSP},
        {ESP_UUID_LEN_16, (uint8_t *)&(uint16_t){ESP_GATT_UUID_CHAR_DECLARE},
         ESP_GATT_PERM_READ, sizeof(uint8_t), sizeof(uint8_t),
         (uint8_t *)&(uint8_t){ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_NOTIFY}}
    },
    [IDX_CHAR_BATT_LVL_VAL] = {
        {ESP_GATT_AUTO_RSP},
        {ESP_UUID_LEN_128, (uint8_t *)s_chr_batt_lvl_uuid,
         ESP_GATT_PERM_READ_ENCRYPTED, 1, 1, s_batt_value}
    },
    [IDX_CHAR_BATT_LVL_CFG] = {
        {ESP_GATT_AUTO_RSP},
        {ESP_UUID_LEN_16, (uint8_t *)s_desc_cccd_uuid,
         ESP_GATT_PERM_READ_ENCRYPTED | ESP_GATT_PERM_WRITE_ENCRYPTED, 2, 2,
         (uint8_t *)&(uint16_t){0}}
    },

};

/* ------------------------------------------------------------------
 * Module state
 * ------------------------------------------------------------------ */
static uint16_t       s_handles[IDX_NB] = {0};
static esp_gatt_if_t  s_gatts_if = 0;
static uint16_t       s_conn_id  = 0;
static bool           s_connected = false;
static bool           s_authed    = false;
static ble_event_cb_t s_cb        = NULL;

static bool s_notify_vitals  = false;
static bool s_challenge_open;
static bool s_notify_batt    = false;

static uint8_t s_nonce[16] = {0};

/* Advertising payload */
static esp_ble_adv_params_t adv_params = {
    .adv_int_min       = 0x100,
    .adv_int_max       = 0x100,
    .adv_type          = ADV_TYPE_IND,
    .own_addr_type     = BLE_ADDR_TYPE_PUBLIC,
    .channel_map       = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

/* ------------------------------------------------------------------
 * Helpers
 * ------------------------------------------------------------------ */

static void load_device_id(void)
{
    data_manager_get_device_id(s_dev_id_value);
}

static void gap_event_handler(esp_gap_ble_cb_event_t event,
                              esp_ble_gap_cb_param_t *param)
{
    switch (event) {
    case ESP_GAP_BLE_ADV_DATA_SET_COMPLETE_EVT:
        esp_ble_gap_start_advertising(&adv_params);
        break;

    case ESP_GAP_BLE_ADV_START_COMPLETE_EVT:
        if (param->adv_start_cmpl.status != ESP_BT_STATUS_SUCCESS) {
            ESP_LOGE(TAG, "Adv start failed: 0x%02X", param->adv_start_cmpl.status);
        } else {
            ESP_LOGI(TAG, "Advertising started");
        }
        break;

    case ESP_GAP_BLE_ADV_STOP_COMPLETE_EVT:
        ESP_LOGI(TAG, "Advertising stopped");
        break;

    case ESP_GAP_BLE_UPDATE_CONN_PARAMS_EVT:
        ESP_LOGI(TAG, "Conn params updated: int=%d latency=%d timeout=%d",
                 param->update_conn_params.conn_int,
                 param->update_conn_params.latency,
                 param->update_conn_params.timeout);
        break;

    case ESP_GAP_BLE_SEC_REQ_EVT:
        esp_ble_gap_security_rsp(param->ble_security.ble_req.bd_addr, true);
        break;

    case ESP_GAP_BLE_AUTH_CMPL_EVT:
        if (param->ble_security.auth_cmpl.success) {
            ESP_LOGI(TAG, "BLE encrypted");
        } else {
            ESP_LOGW(TAG, "SMP auth failed: 0x%02X",
                     param->ble_security.auth_cmpl.fail_reason);
        }
        break;

    default:
        break;
    }
}

/* ------------------------------------------------------------------
 * Mutual proofs. The two direction bytes prevent proof reflection.
 * ------------------------------------------------------------------ */
static bool verify_client(const uint8_t *value)
{
    uint8_t msg[41] = {1}, expected[32];
    memcpy(msg + 1, s_dev_id_value, 8);
    memcpy(msg + 9, s_nonce, 16);
    memcpy(msg + 25, value, 16);
    size_t n = 0;
    if (security_compute_response(msg, sizeof(msg), expected, &n) != ESP_OK || n != 32)
        return false;
    volatile uint8_t diff = 0;
    for (int i = 0; i < 32; ++i) diff |= expected[i] ^ value[16+i];
    if (diff) return false;
    msg[0] = 2;
    if (security_compute_response(msg, sizeof(msg), s_resp_value, &n) != ESP_OK || n != 32)
        return false;
    return esp_ble_gatts_set_attr_value(s_handles[IDX_CHAR_RESP_VAL], 32, s_resp_value) == ESP_OK;
}

static void handle_write(esp_ble_gatts_cb_param_t *param)
{
    if (!s_connected || param->write.conn_id != s_conn_id ||
        param->write.is_prep || param->write.offset) return;
    uint16_t h = param->write.handle;
    if (h == s_handles[IDX_CHAR_CHALL_VAL] && s_challenge_open) {
        s_challenge_open = false;
        s_authed = param->write.len == 48 && verify_client(param->write.value);
        if (s_cb) s_cb(s_authed ? BLE_EVT_AUTH_OK : BLE_EVT_AUTH_FAIL, NULL);
        return;
    }
    if (!s_authed || param->write.len != 2) return;
    bool enable = param->write.value[0] == 1 && param->write.value[1] == 0;
    if (h == s_handles[IDX_CHAR_VITALS_CFG]) s_notify_vitals = enable;
    if (h == s_handles[IDX_CHAR_BATT_LVL_CFG]) s_notify_batt = enable;
}

static void gatts_event_handler(esp_gatts_cb_event_t event,
                                esp_gatt_if_t iface,
                                esp_ble_gatts_cb_param_t *param)
{
    switch (event) {

    case ESP_GATTS_REG_EVT:
        ESP_LOGI(TAG, "GATTS registered (app_id=%d, if=%d)",
                 param->reg.app_id, iface);
        s_gatts_if = iface;
        esp_ble_gap_set_device_name("Guardian Watch");
        esp_ble_gatts_create_attr_tab(s_gatt_db, iface, IDX_NB, 0);
        break;

    case ESP_GATTS_CREATE_ATTR_TAB_EVT:
        if (param->add_attr_tab.status != ESP_GATT_OK) {
            ESP_LOGE(TAG, "Attr table create failed: 0x%02X",
                     param->add_attr_tab.status);
            break;
        }
        if (param->add_attr_tab.num_handle != IDX_NB) {
            ESP_LOGE(TAG, "Attr table count mismatch: %d != %d",
                     param->add_attr_tab.num_handle, IDX_NB);
            break;
        }
        memcpy(s_handles, param->add_attr_tab.handles, sizeof(s_handles));
        ESP_LOGI(TAG, "Attr table created (%d handles)", IDX_NB);

        esp_ble_gatts_start_service(s_handles[IDX_SVC_DEVICE]);

        load_device_id();
        esp_ble_gatts_set_attr_value(s_handles[IDX_CHAR_DEV_ID_VAL],
                                     sizeof(s_dev_id_value), s_dev_id_value);

        {
            esp_ble_adv_data_t adv_data = {
                .set_scan_rsp = false,
                .include_name = false,
                .flag = ESP_BLE_ADV_FLAG_GEN_DISC | ESP_BLE_ADV_FLAG_BREDR_NOT_SPT,
                .service_uuid_len = 16,
                .p_service_uuid = s_svc_device_uuid,
            };
            esp_ble_gap_config_adv_data(&adv_data);
        }
        break;

    case ESP_GATTS_CONNECT_EVT:
        if (s_connected) {
            esp_ble_gatts_close(iface, param->connect.conn_id);
            break;
        }
        s_conn_id = param->connect.conn_id;
        s_connected = true;
        s_authed = false;
        s_notify_vitals = s_notify_batt = false;
        esp_fill_random(s_nonce, sizeof(s_nonce));
        s_challenge_open = security_is_provisioned() &&
            esp_ble_gatts_set_attr_value(s_handles[IDX_CHAR_RESP_VAL], 16, s_nonce) == ESP_OK;
        if (!s_challenge_open) {
            esp_ble_gatts_close(iface, s_conn_id);
            break;
        }
        ESP_LOGI(TAG, "Client connected (conn_id=%d)", s_conn_id);

        esp_ble_set_encryption(param->connect.remote_bda,
                               ESP_BLE_SEC_ENCRYPT);

        if (s_cb) s_cb(BLE_EVT_CONNECTED, NULL);
        break;

    case ESP_GATTS_DISCONNECT_EVT:
        if (param->disconnect.conn_id != s_conn_id) break;
        s_challenge_open = false;
        s_connected = false;
        s_authed = false;
        ESP_LOGI(TAG, "Client disconnected (reason=0x%02X)",
                 param->disconnect.reason);
        if (s_cb) s_cb(BLE_EVT_DISCONNECTED, NULL);
        ble_manager_start_advertising();
        break;

    case ESP_GATTS_WRITE_EVT:
        handle_write(param);
        break;

    case ESP_GATTS_MTU_EVT:
        ESP_LOGI(TAG, "MTU exchanged: %d", param->mtu.mtu);
        break;

    case ESP_GATTS_CONF_EVT:
        if (param->conf.status != ESP_GATT_OK) {
            ESP_LOGW(TAG, "Confirm error 0x%02X", param->conf.status);
        }
        break;

    case ESP_GATTS_START_EVT:
        ESP_LOGI(TAG, "Service started (handle=%d)",
                 param->start.service_handle);
        break;

    default:
        break;
    }
}

/* ------------------------------------------------------------------
 * Public API
 * ------------------------------------------------------------------ */

esp_err_t ble_manager_init(ble_event_cb_t cb)
{
    s_cb = cb;



    esp_bt_controller_config_t cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_bt_controller_init(&cfg));
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_BLE));

    ESP_ERROR_CHECK(esp_bluedroid_init());
    ESP_ERROR_CHECK(esp_bluedroid_enable());

    ESP_ERROR_CHECK(esp_ble_gatts_register_callback(gatts_event_handler));
    ESP_ERROR_CHECK(esp_ble_gap_register_callback(gap_event_handler));
    ESP_ERROR_CHECK(esp_ble_gatts_app_register(0));

    esp_ble_gatt_set_local_mtu(247);

    /* Security parameters */
    esp_ble_io_cap_t iocap = ESP_IO_CAP_NONE;
    esp_ble_gap_set_security_param(ESP_BLE_SM_IOCAP_MODE,
                                   &iocap, sizeof(uint8_t));

    uint8_t key_size = 16;
    esp_ble_gap_set_security_param(ESP_BLE_SM_MAX_KEY_SIZE,
                                   &key_size, sizeof(uint8_t));

    uint8_t auth_req = ESP_LE_AUTH_REQ_SC_BOND;
    esp_ble_gap_set_security_param(ESP_BLE_SM_AUTHEN_REQ_MODE,
                                   &auth_req, sizeof(uint8_t));

    uint8_t init_key = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
    uint8_t rsp_key  = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
    esp_ble_gap_set_security_param(ESP_BLE_SM_SET_INIT_KEY,
                                   &init_key, sizeof(uint8_t));
    esp_ble_gap_set_security_param(ESP_BLE_SM_SET_RSP_KEY,
                                   &rsp_key, sizeof(uint8_t));

    ESP_LOGI(TAG, "BLE manager initialized");
    return ESP_OK;
}

esp_err_t ble_manager_start_advertising(void)
{
    if (s_connected) return ESP_ERR_INVALID_STATE;
    return esp_ble_gap_start_advertising(&adv_params);
}

esp_err_t ble_manager_stop_advertising(void)
{
    return esp_ble_gap_stop_advertising();
}

esp_err_t ble_manager_disconnect(void)
{
    if (!s_connected) return ESP_OK;
    return esp_ble_gatts_close(s_gatts_if, s_conn_id);
}

esp_err_t ble_manager_enable_trusted_services(void)
{
    ESP_LOGI(TAG, "Trusted services enabled (authed=%d)", s_authed);
    return ESP_OK;
}

esp_err_t ble_manager_notify_telemetry(const telemetry_packet_t *p)
{
    if (!s_connected || !s_authed) return ESP_ERR_INVALID_STATE;
    if (!s_notify_vitals)          return ESP_ERR_INVALID_STATE;
    return esp_ble_gatts_send_indicate(s_gatts_if, s_conn_id,
                                       s_handles[IDX_CHAR_VITALS_VAL],
                                       sizeof(*p), (uint8_t *)p, false);
}

/* Raw streams are disabled for this board profile. */
esp_err_t ble_manager_notify_ppg(const uint8_t *data, size_t len)
{
    return ESP_ERR_NOT_SUPPORTED;
}
esp_err_t ble_manager_notify_ecg(const uint8_t *data, size_t len)
{
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t ble_manager_notify_battery(uint8_t percent)
{
    if (!s_connected || !s_authed) return ESP_ERR_INVALID_STATE;
    if (!s_notify_batt) return ESP_ERR_INVALID_STATE;
    s_batt_value[0] = percent;
    return esp_ble_gatts_send_indicate(s_gatts_if, s_conn_id,
                                       s_handles[IDX_CHAR_BATT_LVL_VAL],
                                       1, s_batt_value, false);
}

bool ble_manager_is_authed(void)    { return s_authed; }
bool ble_manager_is_connected(void) { return s_connected; }