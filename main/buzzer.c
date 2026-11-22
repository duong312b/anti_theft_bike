/*
 * Còi báo (LS1 qua R1 1k trên GPIO23).
 *
 * Một task riêng nhận lệnh qua queue nên các hàm buzzer_*() không bao giờ chặn:
 *   - buzzer_beep():  N tiếng bíp ngắn (phản hồi khởi động / bật chống trộm)
 *   - buzzer_siren(): hú còi ngắt quãng trong N giây (0 = tới khi buzzer_stop())
 *   - buzzer_stop():  tắt ngay
 * Lệnh mới luôn ngắt lệnh đang chạy.
 *
 * Còi chủ động (active): bật/tắt GPIO. Còi thụ động (passive): LEDC PWM, còi hú quét tần số.
 */
#include "app.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_check.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#if CONFIG_ATB_BUZZER_PASSIVE
#include "driver/ledc.h"
#endif

static const char *TAG = "buzzer";

#if CONFIG_ATB_BUZZER_GPIO >= 0

#define SIREN_ON_MS   250
#define SIREN_OFF_MS  150

#ifdef CONFIG_ATB_BUZZER_ACTIVE_LOW
#define LVL_ON 0
#else
#define LVL_ON 1
#endif

#if CONFIG_ATB_BUZZER_PASSIVE
#define LEDC_MODE   LEDC_LOW_SPEED_MODE
#define LEDC_TIMER  LEDC_TIMER_0
#define LEDC_CH     LEDC_CHANNEL_0
#define DUTY_RES    LEDC_TIMER_10_BIT
#define DUTY_HALF   (1 << 9)
#define BUZZER_KIND "passive"
#else
#define BUZZER_KIND "active"
#endif

typedef enum { CMD_STOP, CMD_BEEP, CMD_SIREN } cmd_type_t;

typedef struct {
    cmd_type_t type;
    int count;      /* BEEP: số tiếng bíp */
    int on_ms;      /* BEEP: độ dài mỗi tiếng */
    int seconds;    /* SIREN: thời lượng, 0 = vô hạn */
} buzzer_cmd_t;

static QueueHandle_t s_q;

static void out(bool on, uint32_t freq_hz)
{
#if CONFIG_ATB_BUZZER_PASSIVE
    if (on) {
        ledc_set_freq(LEDC_MODE, LEDC_TIMER, freq_hz);
    }
    uint32_t duty = on ? DUTY_HALF : 0;
#ifdef CONFIG_ATB_BUZZER_ACTIVE_LOW
    duty = on ? DUTY_HALF : (1 << 10);   /* idle = luôn mức cao */
#endif
    ledc_set_duty(LEDC_MODE, LEDC_CH, duty);
    ledc_update_duty(LEDC_MODE, LEDC_CH);
#else
    (void)freq_hz;
    gpio_set_level(CONFIG_ATB_BUZZER_GPIO, on ? LVL_ON : !LVL_ON);
#endif
}

/* Giữ trạng thái còi trong `ms`; trả về true nếu có lệnh mới chen vào (lệnh được giữ trong *next). */
static bool hold(bool on, uint32_t freq_hz, int ms, buzzer_cmd_t *next)
{
    out(on, freq_hz);
    return xQueueReceive(s_q, next, pdMS_TO_TICKS(ms)) == pdTRUE;
}

static void buzzer_task(void *arg)
{
    buzzer_cmd_t cmd;
    bool pending = false;
#if CONFIG_ATB_BUZZER_PASSIVE
    const uint32_t base = CONFIG_ATB_BUZZER_FREQ_HZ;
#else
    const uint32_t base = 0;
#endif

    while (1) {
        if (!pending) {
            xQueueReceive(s_q, &cmd, portMAX_DELAY);
        }
        pending = false;

        switch (cmd.type) {
        case CMD_STOP:
            out(false, 0);
            break;

        case CMD_BEEP:
            for (int i = 0; i < cmd.count && !pending; i++) {
                pending = hold(true, base, cmd.on_ms, &cmd)
                          || hold(false, 0, cmd.on_ms, &cmd);
            }
            out(false, 0);
            break;

        case CMD_SIREN: {
            TickType_t start = xTaskGetTickCount();
            TickType_t dur = pdMS_TO_TICKS(cmd.seconds * 1000);
            bool hi = false;
            while (!pending && (cmd.seconds == 0 || xTaskGetTickCount() - start < dur)) {
                /* còi thụ động: luân phiên hai tông cao/thấp; còi chủ động: ngắt quãng */
                uint32_t f = hi ? base * 5 / 4 : base * 3 / 4;
                hi = !hi;
                pending = hold(true, f, SIREN_ON_MS, &cmd)
                          || hold(false, 0, SIREN_OFF_MS, &cmd);
            }
            out(false, 0);
            break;
        }
        }
    }
}

static void send(const buzzer_cmd_t *c)
{
    if (s_q) {
        xQueueOverwrite(s_q, c);
    }
}

esp_err_t buzzer_start(void)
{
#if CONFIG_ATB_BUZZER_PASSIVE
    ledc_timer_config_t t = {
        .speed_mode = LEDC_MODE,
        .timer_num = LEDC_TIMER,
        .duty_resolution = DUTY_RES,
        .freq_hz = CONFIG_ATB_BUZZER_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&t), TAG, "ledc timer");
    ledc_channel_config_t ch = {
        .gpio_num = CONFIG_ATB_BUZZER_GPIO,
        .speed_mode = LEDC_MODE,
        .channel = LEDC_CH,
        .timer_sel = LEDC_TIMER,
        .duty = 0,
    };
    ESP_RETURN_ON_ERROR(ledc_channel_config(&ch), TAG, "ledc channel");
#else
    gpio_config_t io = { .pin_bit_mask = 1ULL << CONFIG_ATB_BUZZER_GPIO, .mode = GPIO_MODE_OUTPUT };
    ESP_RETURN_ON_ERROR(gpio_config(&io), TAG, "gpio");
#endif
    out(false, 0);

    s_q = xQueueCreate(1, sizeof(buzzer_cmd_t));
    ESP_RETURN_ON_FALSE(s_q, ESP_ERR_NO_MEM, TAG, "queue");
    BaseType_t ok = xTaskCreate(buzzer_task, "buzzer", 2048, NULL, 4, NULL);
    ESP_RETURN_ON_FALSE(ok == pdPASS, ESP_ERR_NO_MEM, TAG, "task");
    ESP_LOGI(TAG, "%s buzzer on GPIO%d", BUZZER_KIND, CONFIG_ATB_BUZZER_GPIO);
    return ESP_OK;
}

void buzzer_beep(int count, int on_ms)
{
    buzzer_cmd_t c = { .type = CMD_BEEP, .count = count, .on_ms = on_ms };
    send(&c);
}

void buzzer_siren(int seconds)
{
    buzzer_cmd_t c = { .type = CMD_SIREN, .seconds = seconds };
    send(&c);
}

void buzzer_stop(void)
{
    buzzer_cmd_t c = { .type = CMD_STOP };
    send(&c);
}

#else /* không có còi */

esp_err_t buzzer_start(void) { ESP_LOGI(TAG, "disabled"); return ESP_OK; }
void buzzer_beep(int count, int on_ms) { (void)count; (void)on_ms; }
void buzzer_siren(int seconds) { (void)seconds; }
void buzzer_stop(void) {}

#endif
