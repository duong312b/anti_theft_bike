#pragma once

#include <stdint.h>
#include "esp_err.h"
#include "driver/i2c_master.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MPU6050_ADDR_AD0_LOW   0x68
#define MPU6050_ADDR_AD0_HIGH  0x69

typedef struct mpu6050_dev_t *mpu6050_handle_t;

typedef struct {
    float ax, ay, az;   /* g      (dải +-2 g)       */
    float gx, gy, gz;   /* độ/s   (dải +-250 dps)   */
    float temp_c;
} mpu6050_data_t;

/** Thêm MPU6050 vào bus I2C có sẵn, đánh thức nó, và đặt 100 Hz, +-2 g, +-250 dps, DLPF 44 Hz. */
esp_err_t mpu6050_create(i2c_master_bus_handle_t bus, uint8_t addr, mpu6050_handle_t *out);

esp_err_t mpu6050_read(mpu6050_handle_t dev, mpu6050_data_t *out);

/**
 * Bật ngắt phát hiện chuyển động phần cứng (chân INT lên mức cao, chốt cho tới khi đọc INT_STATUS).
 * @param thr     thanh ghi MOT_THR (1 LSB ~ 2 mg)
 * @param dur_ms  thanh ghi MOT_DUR (1 LSB = 1 ms)
 */
esp_err_t mpu6050_enable_motion_int(mpu6050_handle_t dev, uint8_t thr, uint8_t dur_ms);

/** Đọc (và xóa) INT_STATUS. */
esp_err_t mpu6050_read_int_status(mpu6050_handle_t dev, uint8_t *status);

#ifdef __cplusplus
}
#endif
