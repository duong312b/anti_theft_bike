#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "driver/uart.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool     valid;        /* true nếu trạng thái RMC == 'A' */
    double   lat;          /* độ thập phân, + = Bắc */
    double   lon;          /* độ thập phân, + = Đông */
    float    speed_kmh;
    uint8_t  satellites;   /* lấy từ GGA */
    char     utc_time[7];  /* "hhmmss" */
    char     utc_date[7];  /* "ddmmyy" */
    int64_t  updated_us;   /* thời điểm esp_timer của lần định vị hợp lệ gần nhất, 0 = chưa từng */
} gnss_fix_t;

typedef struct {
    uart_port_t uart_num;
    int tx_gpio;           /* ESP32 TX -> module GNSS_RX (-1 = không dùng) */
    int rx_gpio;           /* ESP32 RX <- module GNSS_TX */
    int baud;
} gnss_config_t;

/** Cài đặt UART và khởi chạy task phân tích $GxRMC / $GxGGA. */
esp_err_t gnss_start(const gnss_config_t *cfg);

/**
 * Sao chép kết quả định vị mới nhất (an toàn đa luồng).
 * Khi mất tín hiệu, valid=false nhưng lat/lon vẫn giữ vị trí cuối cùng đã biết;
 * updated_us cho biết dữ liệu cũ bao lâu (0 = chưa từng định vị được).
 */
void gnss_get_fix(gnss_fix_t *out);

#ifdef __cplusplus
}
#endif
