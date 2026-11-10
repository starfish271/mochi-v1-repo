/*
 * ble.c - Bluetooth Low Energy, so the parent app can talk to Mochi.
 *
 * Mochi uses the "Nordic UART Service" layout, which nRF Connect and most BLE
 * tools understand: the phone writes lines of text to RX and Mochi answers
 * through notifications on TX. The lines are the JSON messages in sync.h.
 *
 * Pairing: the first time a phone writes, iOS asks for a code, and Mochi shows a
 * new random 6-digit code on its screen. So only someone holding the Mochi can
 * pair. Paired phones are remembered (in flash), a few at a time.
 *
 * Bluetooth runs in its own task. Incoming bytes go through a stream buffer to
 * an LVGL timer, which handles them in the LVGL task, where the pet and the
 * screen live.
 */
#include "ble.h"
#include "esp_log.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/stream_buffer.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "lvgl.h"
#include "ui/ui.h"
#include <string.h>

static const char *TAG = "ble";

void ble_store_config_init(void);      /* NimBLE keeps paired phones in flash; it has no header for this */

#define RX_BUFFER       8192
#define POLL_MS         20
#define NOTIFY_RETRIES  100

/* 6E400001-B5A3-F393-E0A9-E50E24DCCA9E and friends, written backwards (little-endian) */
static const ble_uuid128_t NUS_SERVICE = BLE_UUID128_INIT(0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0, 0x93, 0xf3, 0xa3, 0xb5, 0x01, 0x00, 0x40, 0x6e);
static const ble_uuid128_t NUS_RX      = BLE_UUID128_INIT(0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0, 0x93, 0xf3, 0xa3, 0xb5, 0x02, 0x00, 0x40, 0x6e);
static const ble_uuid128_t NUS_TX      = BLE_UUID128_INIT(0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0, 0x93, 0xf3, 0xa3, 0xb5, 0x03, 0x00, 0x40, 0x6e);

static uint16_t s_tx_handle, s_conn = BLE_HS_CONN_HANDLE_NONE;
static uint8_t s_addr_type;
static StreamBufferHandle_t s_rx;
static char s_name[SYNC_NAME_LEN] = "Mochi";

/* Set in the Bluetooth task, acted on in the LVGL task */
static volatile uint32_t s_show_code;       /* code + 1, or 0 */
static volatile bool s_hide_code, s_reset_sync;

static void advertise(void);

/* ---------- the service ---------- */

static int on_rx(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn; (void)attr; (void)arg;
    if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR) return BLE_ATT_ERR_UNLIKELY;
    uint8_t buf[512];
    uint16_t len = 0;
    if (ble_hs_mbuf_to_flat(ctxt->om, buf, sizeof(buf), &len) != 0) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    xStreamBufferSend(s_rx, buf, len, 0);
    return 0;
}

static int on_tx(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn; (void)attr; (void)ctxt; (void)arg;
    return BLE_ATT_ERR_READ_NOT_PERMITTED;      /* notify only */
}

static const struct ble_gatt_svc_def SERVICES[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &NUS_SERVICE.u,
        .characteristics = (struct ble_gatt_chr_def[]) {
            {   /* the phone writes here; needs a paired (encrypted, code-checked) link */
                .uuid = &NUS_RX.u,
                .access_cb = on_rx,
                .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP |
                         BLE_GATT_CHR_F_WRITE_ENC | BLE_GATT_CHR_F_WRITE_AUTHEN,
            },
            {
                .uuid = &NUS_TX.u,
                .access_cb = on_tx,
                .val_handle = &s_tx_handle,
                .flags = BLE_GATT_CHR_F_NOTIFY,
            },
            { 0 },
        },
    },
    { 0 },
};

/* Replies go out as notifications, a few hundred bytes at a time. */
static void send_reply(const char *data, size_t len)
{
    if (s_conn == BLE_HS_CONN_HANDLE_NONE) return;
    size_t chunk = ble_att_mtu(s_conn) - 3;
    if (chunk < 20) chunk = 20;
    for (size_t off = 0; off < len; ) {
        size_t n = len - off < chunk ? len - off : chunk;
        int rc = BLE_HS_ENOMEM;
        for (int tries = 0; tries < NOTIFY_RETRIES; tries++) {
            struct os_mbuf *om = ble_hs_mbuf_from_flat(data + off, n);
            rc = om ? ble_gatts_notify_custom(s_conn, s_tx_handle, om) : BLE_HS_ENOMEM;
            if (rc != BLE_HS_ENOMEM) break;
            vTaskDelay(pdMS_TO_TICKS(5));            /* the radio is still sending earlier pieces */
        }
        if (rc != 0) { ESP_LOGW(TAG, "reply cut short (%d)", rc); return; }
        off += n;
    }
}

/* LVGL task: handle what arrived, and show or hide the pairing code. */
static void poll_cb(lv_timer_t *t)
{
    (void)t;
    if (s_reset_sync) { s_reset_sync = false; sync_reset(); }
    uint32_t code = s_show_code;
    if (code) { s_show_code = 0; ui_show_pair_code(code - 1); }
    if (s_hide_code) { s_hide_code = false; ui_hide_pair_code(); }
    char buf[256];
    size_t n;
    while ((n = xStreamBufferReceive(s_rx, buf, sizeof(buf), 0)) > 0) sync_receive(buf, n, send_reply);
}

/* ---------- connections and pairing ---------- */

static int on_gap(struct ble_gap_event *ev, void *arg)
{
    (void)arg;
    switch (ev->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (ev->connect.status == 0) {
            s_conn = ev->connect.conn_handle;
            s_reset_sync = true;
            ESP_LOGI(TAG, "phone connected");
        } else {
            advertise();
        }
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        s_conn = BLE_HS_CONN_HANDLE_NONE;
        s_hide_code = true;
        s_reset_sync = true;
        ESP_LOGI(TAG, "phone disconnected");
        advertise();
        break;
    case BLE_GAP_EVENT_ADV_COMPLETE:
        advertise();
        break;
    case BLE_GAP_EVENT_PASSKEY_ACTION:
        if (ev->passkey.params.action == BLE_SM_IOACT_DISP) {
            struct ble_sm_io pk = { .action = BLE_SM_IOACT_DISP, .passkey = esp_random() % 1000000 };
            ble_sm_inject_io(ev->passkey.conn_handle, &pk);
            s_show_code = pk.passkey + 1;
            ESP_LOGI(TAG, "pairing: showing the code on screen");
        }
        break;
    case BLE_GAP_EVENT_ENC_CHANGE:
        s_hide_code = true;
        if (ev->enc_change.status == 0) ESP_LOGI(TAG, "paired");
        else ESP_LOGW(TAG, "pairing failed (%d)", ev->enc_change.status);
        break;
    case BLE_GAP_EVENT_REPEAT_PAIRING: {
        /* A phone we knew forgot us (or was reset): forget it too, and pair again. */
        struct ble_gap_conn_desc desc;
        if (ble_gap_conn_find(ev->repeat_pairing.conn_handle, &desc) == 0) ble_store_util_delete_peer(&desc.peer_id_addr);
        return BLE_GAP_REPEAT_PAIRING_RETRY;
    }
    default:
        break;
    }
    return 0;
}

static void advertise(void)
{
    if (s_conn != BLE_HS_CONN_HANDLE_NONE) return;
    struct ble_hs_adv_fields f = { 0 }, rsp = { 0 };
    f.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    f.uuids128 = (ble_uuid128_t *)&NUS_SERVICE;        /* the app looks for this */
    f.num_uuids128 = 1;
    f.uuids128_is_complete = 1;
    ble_gap_adv_set_fields(&f);
    rsp.name = (uint8_t *)s_name;                       /* the pet's name, in the scan reply */
    rsp.name_len = (uint8_t)strlen(s_name);
    rsp.name_is_complete = 1;
    ble_gap_adv_rsp_set_fields(&rsp);
    struct ble_gap_adv_params p = { .conn_mode = BLE_GAP_CONN_MODE_UND, .disc_mode = BLE_GAP_DISC_MODE_GEN };
    int rc = ble_gap_adv_start(s_addr_type, NULL, BLE_HS_FOREVER, &p, on_gap, NULL);
    if (rc != 0 && rc != BLE_HS_EALREADY) ESP_LOGW(TAG, "can't advertise (%d)", rc);
}

static void on_sync(void)
{
    ble_hs_util_ensure_addr(0);
    ble_hs_id_infer_auto(0, &s_addr_type);
    advertise();
    ESP_LOGI(TAG, "advertising as \"%s\"", s_name);
}

static void on_reset(int reason) { ESP_LOGW(TAG, "Bluetooth reset (%d)", reason); }

static void host_task(void *param)
{
    (void)param;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

void ble_set_name(const char *name)
{
    snprintf(s_name, sizeof(s_name), "%s", name);
    ble_svc_gap_device_name_set(s_name);
    if (s_conn == BLE_HS_CONN_HANDLE_NONE && ble_gap_adv_active()) {
        ble_gap_adv_stop();
        advertise();
    }
}

void ble_start(const char *name)
{
    snprintf(s_name, sizeof(s_name), "%s", name);
    s_rx = xStreamBufferCreate(RX_BUFFER, 1);
    if (nimble_port_init() != ESP_OK) { ESP_LOGE(TAG, "Bluetooth didn't start"); return; }

    ble_hs_cfg.reset_cb = on_reset;
    ble_hs_cfg.sync_cb = on_sync;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
    ble_hs_cfg.sm_io_cap = BLE_HS_IO_DISPLAY_ONLY;      /* Mochi shows the code; the phone types it */
    ble_hs_cfg.sm_bonding = 1;
    ble_hs_cfg.sm_mitm = 1;
    ble_hs_cfg.sm_sc = 1;
    ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;

    ble_svc_gap_init();
    ble_svc_gatt_init();
    ble_gatts_count_cfg(SERVICES);
    ble_gatts_add_svcs(SERVICES);
    ble_svc_gap_device_name_set(s_name);
    ble_store_config_init();

    lv_timer_create(poll_cb, POLL_MS, NULL);
    nimble_port_freertos_init(host_task);
}
