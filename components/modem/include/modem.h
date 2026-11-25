#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"
#include "driver/uart.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uart_port_t uart_num;
    int tx_gpio;            /* ESP32 TX -> modem RXD */
    int rx_gpio;            /* ESP32 RX <- modem TXD */
    int baud;
    int rst_gpio;           /* -1 = không nối */
    bool rst_active_low;
    int dtr_gpio;           /* -1 = không nối; giữ mức thấp = modem thức */
    int ri_gpio;            /* -1 = không nối */
    const char *gnss_enable_cmd;   /* ví dụ "AT+CGNSSPWR=1" (A7670C), NULL/"" = bỏ qua */
} modem_config_t;

/**
 * Cài đặt UART, reset modem, chờ "AT" -> "OK", đặt chế độ SMS dạng text,
 * chờ đăng ký mạng, và gửi gnss_enable_cmd.
 */
esp_err_t modem_init(const modem_config_t *cfg);

/**
 * Gửi một lệnh AT và chờ `expect` (hoặc "ERROR").
 * @param resp  bộ đệm tùy chọn nhận phản hồi thô
 */
esp_err_t modem_at(const char *cmd, const char *expect, int timeout_ms, char *resp, size_t resp_len);

/** Gửi SMS dạng text. An toàn đa luồng. Nội dung là GSM 7-bit: chỉ dùng ASCII và <= 160 ký tự. */
esp_err_t modem_send_sms(const char *number, const char *text);

/** Chất lượng tín hiệu 0..31 (99 = không rõ), lấy từ AT+CSQ. */
int modem_get_rssi(void);

bool modem_is_registered(void);

#ifdef __cplusplus
}
#endif
