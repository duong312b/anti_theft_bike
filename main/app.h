#pragma once

#include <stdbool.h>
#include "esp_err.h"
#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

/* ---- Cổng UART / I2C (UART0 giữ làm console USB) ---- */
#define APP_I2C_PORT     I2C_NUM_0
#define APP_MODEM_UART   UART_NUM_1
#define APP_GNSS_UART    UART_NUM_2

/* ---- Bit sự kiện ---- */
#define APP_EVT_THEFT    BIT0   /* task motion đã xác nhận chuyển động bất thường */

typedef enum {
    APP_DISARMED,
    APP_ARMING,      /* chờ ARM_DELAY trước khi bắt đầu giám sát */
    APP_ARMED,       /* đang giám sát */
    APP_ALARM,       /* phát hiện trộm, đang gửi SMS */
} app_state_t;

app_state_t app_get_state(void);
const char *app_state_str(app_state_t s);

/* motion.c */
esp_err_t motion_start(i2c_master_bus_handle_t bus, EventGroupHandle_t evt);
void motion_arm(void);      /* lấy tư thế hiện tại làm tham chiếu và bắt đầu phát hiện */
void motion_disarm(void);

/* display.c */
esp_err_t display_start(i2c_master_bus_handle_t bus);

/* buzzer.c (không chặn; lệnh mới ngắt lệnh đang chạy) */
esp_err_t buzzer_start(void);
void buzzer_beep(int count, int on_ms);
void buzzer_siren(int seconds);   /* 0 = kêu tới khi buzzer_stop() */
void buzzer_stop(void);
