#include "pulse.h"
#include "signal_processing.h"
#include "signal_quality.h"
#include "esp_log.h"
#include "esp_timer.h"
#include <math.h>
#include <string.h>

static const char *TAG = "sigproc";

/* ------------------------------------------------------------------
 * Rolling buffers
 * ------------------------------------------------------------------ */
#define PPG_WIN_SIZE   256     /* ~5 s at 50 Hz */
#define MOT_WIN_SIZE    64     /* ~1.3 s at 50 Hz */

static uint32_t s_red[PPG_WIN_SIZE];
static uint32_t s_ir [PPG_WIN_SIZE];
static int      s_ppg_idx   = 0;
static int      s_ppg_count = 0;

static float    s_motion[MOT_WIN_SIZE];
static int      s_mot_idx   = 0;
static int      s_mot_count = 0;

/* ------------------------------------------------------------------
 * Latest computed values
 * ------------------------------------------------------------------ */
static float    s_hr_bpm        = 0.0f;
static float    s_temp_c        = 0.0f;
static float    s_motion_rms    = 0.0f;
static uint8_t  s_quality_score = 0;
static uint16_t s_quality_flags = 0;

/* ------------------------------------------------------------------
 * Window lifecycle
 * ------------------------------------------------------------------ */
esp_err_t signal_processing_init(void)
{
    memset(s_red,    0, sizeof(s_red));
    memset(s_ir,     0, sizeof(s_ir));
    memset(s_motion, 0, sizeof(s_motion));
    s_temp_c = s_hr_bpm = 0;
    s_ppg_idx = s_ppg_count = 0;
    s_mot_idx = s_mot_count = 0;
    ESP_LOGI(TAG, "Signal processing init");
    return ESP_OK;
}

/* ------------------------------------------------------------------ */

void signal_processing_push_ppg(const max30101_sample_t *s)
{
    if (!s) return;
    s_red[s_ppg_idx] = s->red;
    s_ir [s_ppg_idx] = s->ir;
    s_ppg_idx = (s_ppg_idx + 1) % PPG_WIN_SIZE;
    if (s_ppg_count < PPG_WIN_SIZE) s_ppg_count++;
}

void signal_processing_push_motion(const lis2dw12_sample_t *s)
{
    if (!s) return;
    /* Magnitude of acceleration minus gravity (~1 g at rest) */
    float mag = sqrtf(s->ax * s->ax + s->ay * s->ay + s->az * s->az) - 1.0f;
    s_motion[s_mot_idx] = mag;
    s_mot_idx = (s_mot_idx + 1) % MOT_WIN_SIZE;
    if (s_mot_count < MOT_WIN_SIZE) s_mot_count++;
}

void signal_processing_push_temp(float t)
{
    s_temp_c = t;
}

/* ------------------------------------------------------------------
 * Motion RMS ??? magnitude RMS of the last MOT_WIN_SIZE samples
 * ------------------------------------------------------------------ */
static float compute_motion_rms(void)
{
    if (s_mot_count == 0) return 0.0f;
    float sum = 0.0f;
    for (int i = 0; i < s_mot_count; i++) {
        sum += s_motion[i] * s_motion[i];
    }
    return sqrtf(sum / (float)s_mot_count);
}

void signal_processing_tick(void)
{
    s_motion_rms = compute_motion_rms();

    int latest = (s_ppg_idx + PPG_WIN_SIZE - 1) % PPG_WIN_SIZE;
    quality_report_t q = signal_quality_evaluate_ppg(
        s_red[latest], s_ir[latest], s_motion_rms, 0.0f);
    s_hr_bpm = s_ppg_count == PPG_WIN_SIZE && s_mot_count == MOT_WIN_SIZE &&
               q.flags == QUALITY_OK ? gw_pulse(s_ir, s_ppg_idx) : 0;
    s_quality_flags = s_hr_bpm > 0 ? QUALITY_OK :
        (q.flags == QUALITY_OK ? QUALITY_LOW_AMPLITUDE : q.flags);
    s_quality_score = s_hr_bpm > 0 ? q.score : 0;
}

/* ------------------------------------------------------------------
 * Fill in the telemetry packet
 * ------------------------------------------------------------------ */
esp_err_t signal_processing_get_telemetry(telemetry_packet_t *out)
{
    if (!out) return ESP_ERR_INVALID_ARG;

    memset(out, 0, sizeof(*out));

    out->protocol_version = 0x01;
    data_manager_get_device_id(out->device_id);
    out->sequence         = data_manager_next_sequence();
    out->timestamp_ms     = (uint64_t)(esp_timer_get_time() / 1000);

    out->flags            = s_quality_flags;
    out->hr_bpm_x10       = (uint16_t)(s_hr_bpm * 10.0f);
    /* No validated oxygen calibration for this optical stack. */
    out->spo2_x10 = 0;
    out->temp_c_x100 = (s_temp_c > 0 && s_temp_c <= 60)
        ? (uint16_t)(s_temp_c * 100.0f) : 0;
    out->motion_rms_x1000 = (uint16_t)(s_motion_rms * 1000.0f);
    out->quality_score    = s_quality_score;
    _Static_assert(sizeof(*out) == 34, "Unexpected v1 telemetry size");
    out->crc16 = gw_crc16((const uint8_t *)out, offsetof(telemetry_packet_t, crc16));

    return ESP_OK;
}