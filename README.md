# Thiết bị chống trộm xe máy (ESP32 + ESP-IDF)

Thiết bị ESP32 được giấu trong xe máy. Khi xe ở trạng thái bật chống trộm và MPU6050 phát hiện chuyển động bất thường (bị dắt, nhấc lên, nghiêng hoặc bị chạy đi), thiết bị đọc vị trí GPS từ module SIMCom A7670C và gửi SMS kèm link Google Maps tới số điện thoại đã cấu hình. Sau đó thiết bị tiếp tục gửi SMS theo dõi thêm một thời gian. Màn hình LCD 16x2 I2C hiển thị tọa độ và trạng thái hệ thống.

```
            +-----------+     I2C      +-----------+
            |  MPU6050  |<------------>|           |
            +-----------+              |           |      UART1 (AT)      +----------------+
                                       |   ESP32   |<-------------------->| A7670C 4G/GPS  |----> SMS tới điện thoại
            +-----------+     I2C      |           |      UART2 (NMEA)    |  + thẻ SIM     |
            | LCD 16x2  |<------------>|           |<---------------------|                |
            | (PCF8574) |              |           |                      +----------------+
            +-----------+              +-----------+
                                         | GPIO23
                                       [R1 1k]--> Còi LS1
```

## Tính năng

- **Phát hiện chuyển động hai giai đoạn**:
  1. Ngắt motion phần cứng của MPU6050 đánh thức ESP32 khi có bất kỳ va chạm nào.
  2. Sau đó ESP32 lấy mẫu ở 100 Hz trong 2 s. Chỉ xác nhận bị trộm nếu chuyển động tiếp diễn, hoặc độ nghiêng của xe thay đổi quá 15° so với tư thế lúc bật chống trộm. Các cú va chạm đơn lẻ, gió hay người dựa vào xe đều được bỏ qua.
- **SMS cảnh báo** có link `https://maps.google.com/?q=lat,lon` bấm được, kèm tốc độ, số vệ tinh, và cho biết vị trí là trực tiếp (live) hay vị trí cuối cùng đã biết.
- **Chế độ theo dõi**: sau cảnh báo đầu tiên, gửi thêm N tin SMS, mỗi tin cách nhau T giây, rồi tự bật lại chống trộm.
- **LCD** luân phiên giữa trang vị trí (lat/lon) và trang trạng thái (trạng thái, số vệ tinh, giờ UTC).
- Chân GPIO, số điện thoại, ngưỡng và thời gian đều cấu hình trong `idf.py menuconfig`.

## Phần cứng

| Linh kiện | Ghi chú |
|---|---|
| ESP32 DevKit (ESP32-WROOM-32) | Bo ESP32 classic bất kỳ |
| MPU6050 (GY-521) | Gia tốc kế + con quay hồi chuyển, địa chỉ I2C 0x68 |
| Module 4G LTE + GNSS SIMCom A7670C | LTE Cat 1, **không có 2G**: cần SIM 4G (VoLTE) gửi được SMS. Chọn bản có GNSS. Lệnh AT qua TXD/RXD, NMEA qua GNSS_TX |
| LCD 16x2 có mạch chuyển I2C (PCF8574) | Địa chỉ 0x27 (hoặc 0x3F), cắm vào header P1 |
| Còi LS1 + điện trở R1 1 kΩ | Còi chủ động (mặc định) hoặc thụ động, trên GPIO23 |
| Nguồn | 12 V từ xe → mạch hạ áp (buck). Module GSM tiêu thụ **dòng đỉnh tới 2 A** khi phát sóng |

## Đấu nối (GPIO mặc định, đều đổi được trong menuconfig)

GPIO mặc định khớp với schematic/PCB (U1 = ESP32 DevKit V1 38 chân, P1 = header LCD, P2 = header module GSM/GNSS, MU1 = MPU6050, LS1/R1 = còi).

### MPU6050

| Chân MPU6050 | Nối tới | Ghi chú |
|---|---|---|
| VCC | 3V3 | Bo GY-521 cũng chạy được với 5 V |
| GND | GND | |
| SCL | **GPIO22** | Bus I2C dùng chung |
| SDA | **GPIO21** | Bus I2C dùng chung |
| XCL | không nối | I2C master phụ, không dùng |
| XDA | không nối | (nếu bo có chân này) |
| AD0 | GND | Địa chỉ 0x68 (nối lên 3V3 → 0x69, và đổi `MPU6050_ADDR_AD0_LOW` trong `motion.c`) |
| INT | không nối | PCB không đi dây INT. Firmware đọc cờ `MOT_INT` qua I2C mỗi 100 ms (`ATB_MPU_POLL_MS`). Nếu nối INT vào một GPIO, đặt `ATB_MPU_INT_GPIO` |

### Module 4G/GNSS SIMCom A7670C

| Chân P2 | Chân module | Nối tới | Ghi chú |
|---|---|---|---|
| 9 | VIN | +5 V | **Nguồn ≥ 2 A.** Gắn thêm tụ 470–1000 µF sát module |
| 8 | GND | GND | Chung mass với ESP32 |
| 5 | TXD | **GPIO16** (ESP32 RX, UART1) | Phản hồi lệnh AT |
| 6 | RXD | **GPIO4** (ESP32 TX, UART1) | Lệnh AT |
| 1 | GNSS_TX | **GPIO5** (ESP32 RX, UART2) | Câu NMEA ($GxRMC, $GxGGA), **115200 baud** |
| 2 | GNSS_RX | **GPIO17** (ESP32 TX, UART2) | Tùy chọn (cấu hình GNSS) |
| – | RST / DTR / RI | không nối | PCB không đi dây, firmware đặt -1 (bỏ qua reset cứng, DTR, RI) |

> GPIO5 là chân strapping, nhưng mức cao mặc định của nó trùng với mức nghỉ (idle) của đường TX nên module không làm hỏng quá trình khởi động.

### LCD 16x2 (I2C)

| Chân LCD | Nối tới |
|---|---|
| VCC | 5 V (đa số mạch I2C cần 5 V để đủ độ tương phản) |
| GND | GND |
| SDA | **GPIO21** |
| SCL | **GPIO22** |

(Header P1: 1 = GND, 2 = +5 V, 3 = SDA, 4 = SCL.)

> Khi LCD chạy 5 V, điện trở kéo lên trên mạch I2C sẽ kéo SDA/SCL lên 5 V. Hãy tháo các điện trở đó, hoặc dùng mạch chuyển mức, và gắn điện trở kéo lên 4.7 kΩ về 3.3 V cho SDA/SCL.

### Còi (LS1)

GPIO23 → R1 1 kΩ → LS1(+), LS1(−) → GND.

| Sự kiện | Âm thanh |
|---|---|
| Khởi động | 1 tiếng bíp ngắn |
| Bắt đầu bật chống trộm (ARMING) | 2 tiếng bíp |
| Đã bật chống trộm (ARMED) | 1 tiếng bíp dài |
| Phát hiện trộm (ALARM) | Hú còi ngắt quãng trong `ATB_BUZZER_ALARM_S` giây (0 = tới khi hết chế độ theo dõi) |

Cấu hình trong **menuconfig → Buzzer**: còi chủ động/thụ động (`ATB_BUZZER_PASSIVE`, thụ động thì phát PWM `ATB_BUZZER_FREQ_HZ`), đảo mức (`ATB_BUZZER_ACTIVE_LOW`), tắt tiếng bíp phản hồi (`ATB_BUZZER_FEEDBACK`).

> GPIO chỉ cấp khoảng 2 mA qua R1 1 kΩ, đủ cho còi chủ động 3 V loại nhỏ. Nếu còi kêu nhỏ (ví dụ còi 5 V), dùng transistor NPN (S8050/2N2222) để đóng cắt còi.

### Tóm tắt GPIO

| GPIO | Chức năng |
|---|---|
| 21 / 22 | I2C SDA / SCL (MPU6050 + LCD) |
| 4 / 16 | UART1 TX / RX → AT modem |
| 17 / 5 | UART2 TX / RX → GNSS NMEA |
| 23 | Còi (LS1 qua R1) |
| 1 / 3 | UART0 (console USB, không dùng) |

Khi đổi chân, tránh các chân strapping (0, 2, 5, 12, 15) và chân flash (6–11).

## Cấu trúc dự án

```
anti_theft_bike/
├── CMakeLists.txt
├── sdkconfig.defaults
├── README.md
├── main/
│   ├── CMakeLists.txt
│   ├── Kconfig.projbuild     # menuconfig: chân GPIO, số điện thoại, ngưỡng
│   ├── app.h                 # kiểu dữ liệu, trạng thái, cổng dùng chung
│   ├── main.c                # khởi tạo + máy trạng thái báo động + soạn SMS
│   ├── motion.c              # ngắt MPU6050 INT + logic xác nhận trộm
│   ├── display.c             # các trang LCD
│   └── buzzer.c              # còi: bíp phản hồi + hú còi khi báo động
└── components/
    ├── mpu6050/              # driver MPU6050 (API i2c_master)
    ├── lcd_i2c/              # driver HD44780 qua PCF8574
    ├── gnss/                 # task phân tích NMEA (RMC, GGA)
    └── modem/                # lớp lệnh AT, gửi SMS
```

### Kiến trúc phần mềm

| Task | Độ ưu tiên | Vai trò |
|---|---|---|
| `motion` | 6 | Đọc cờ MOT_INT mỗi 100 ms (hoặc thức dậy khi có MPU INT nếu nối dây), xác nhận trộm, đặt `APP_EVT_THEFT` |
| `gnss` | 5 | Đọc UART2, phân tích NMEA, giữ vị trí mới nhất sau mutex |
| `main` (app_main) | 1 | Máy trạng thái, gửi SMS qua modem |
| `display` | 3 | Cập nhật LCD mỗi giây |
| `buzzer` | 4 | Phát tiếng bíp / còi hú theo lệnh, không chặn task gọi |

## Trạng thái và luồng hoạt động

"Arm" = bật chống trộm, "disarm" = tắt chống trộm. Trạng thái hiện tại hiển thị trên LCD (trang trạng thái, dòng 1).

### Các trạng thái

| Trạng thái | LCD | Ý nghĩa | Còi | Chuyển động |
|---|---|---|---|---|
| **DISARMED** | `DISARMED` | Đã tắt chống trộm, chỉ hiển thị GPS | Im lặng | Bỏ qua |
| **ARMING** | `ARMING` | Đang chuẩn bị bật: chờ `ATB_ARM_DELAY_S` giây để chủ xe rời đi | 2 tiếng bíp | Bỏ qua |
| **ARMED** | `ARMED` | Đang canh xe | 1 tiếng bíp dài khi vào | Kiểm tra, nếu giống bị trộm → ALARM |
| **ALARM** | `!ALARM!` | Đã phát hiện trộm: hú còi, gửi SMS cảnh báo và SMS theo dõi | Hú `ATB_BUZZER_ALARM_S` giây | Bỏ qua |

### Sơ đồ chuyển trạng thái

```
                  ATB_ARM_ON_BOOT = y
   (khởi động) ──────────────────────────┐
        │                                ▼
        │ ATB_ARM_ON_BOOT = n      ┌──────────┐
        ▼                          │  ARMING  │ ◄──────────────────────────────┐
  ┌──────────┐   (chưa có lệnh     └────┬─────┘                                │
  │ DISARMED │    arm, xem TODO)        │ hết ATB_ARM_DELAY_S                  │
  └──────────┘                          │ → lấy tư thế tham chiếu              │
                                        ▼                                      │
                                   ┌──────────┐                                │
                                   │  ARMED   │                                │
                                   └────┬─────┘                                │
                                        │ motion xác nhận chuyển động bất thường
                                        ▼                                      │
                                   ┌──────────┐   đã gửi 1 tin ALERT           │
                                   │  ALARM   │   + ATB_TRACK_MAX_SMS tin      │
                                   └──────────┘   TRACKING ────────────────────┘
```

### Luồng hoạt động chi tiết

**1. Khởi động**

1. Còi bíp 1 tiếng, khởi tạo bus I2C.
2. LCD hiện `Anti-Theft Bike` / `Starting...` (thiếu LCD vẫn chạy tiếp).
3. Mở UART2 để đọc NMEA từ GNSS.
4. Khởi tạo modem:
   - Gửi `AT` tối đa 30 lần (mỗi lần chờ 1 s) để chờ module khởi động.
   - Cấu hình SMS dạng text (`AT+CMGF=1`), tắt echo.
   - Kiểm tra SIM (`AT+CPIN?`). Có SIM: chờ đăng ký mạng tối đa 60 s. Không có SIM: bỏ qua bước chờ.
   - Bật GNSS (`AT+CGNSSPWR=1`).
   - Nếu modem không trả lời: vẫn chạy tiếp, cảnh báo chỉ được ghi ra log.
5. Khởi tạo MPU6050, bật ngắt motion phần cứng, tạo task `motion`.
6. Nếu `ATB_ARM_ON_BOOT = y` (mặc định): chuyển sang **ARMING**. Nếu không: ở lại **DISARMED**.

**2. ARMING**

1. Tắt còi (nếu đang hú), bíp 2 tiếng.
2. Chờ `ATB_ARM_DELAY_S` giây (mặc định 10 s).
3. Xóa các sự kiện trộm cũ, bật phát hiện chuyển động.
4. Task `motion` đo 50 mẫu (~0,5 s) và lấy trung bình làm **tư thế tham chiếu** (hướng trọng lực khi xe đang dựng).
5. Chuyển sang **ARMED**, bíp 1 tiếng dài.

**3. ARMED: phát hiện trộm**

Task `motion` đọc cờ `MOT_INT` của MPU6050 mỗi 100 ms:

- **Có `MOT_INT`** (MPU6050 thấy rung vượt `ATB_MPU_MOT_THR`): lấy mẫu 100 Hz trong `ATB_CONFIRM_WINDOW_MS` (2 s). Báo trộm nếu:
  - số mẫu "active" ≥ `ATB_CONFIRM_MIN_ACTIVE` (gia tốc lệch khỏi 1 g quá `ATB_ACCEL_THR_MG` hoặc quay nhanh hơn `ATB_GYRO_THR_DPS`), **hoặc**
  - độ nghiêng (đã lọc ~0,2 s) lệch khỏi tư thế tham chiếu quá `ATB_TILT_THR_DEG`.
- **Không có `MOT_INT`**: mỗi ~1 s, đo trung bình 10 mẫu và báo trộm nếu độ nghiêng lệch quá `ATB_TILT_THR_DEG` (bắt trường hợp xe bị nghiêng từ từ, không đủ mạnh để kích ngắt).

Khi xác nhận trộm, task `motion` log `ABNORMAL MOVEMENT` và đặt `APP_EVT_THEFT`. Vòng lặp chính nhận sự kiện và chuyển sang **ALARM**.

**4. ALARM**

1. Hú còi trong `ATB_BUZZER_ALARM_S` giây (bắt đầu trước khi gửi SMS).
2. Gửi tin **ALERT** (`ALERT! Bike moved.` + link Google Maps). Thất bại thì thử lại, tối đa 3 lần, cách nhau 5 s.
3. Cứ mỗi `ATB_TRACK_INTERVAL_S` giây, gửi một tin **TRACKING** với vị trí mới nhất.
4. Sau `ATB_TRACK_MAX_SMS` tin TRACKING: quay về **ARMING**. Thiết bị lấy tư thế hiện tại làm tham chiếu mới và tiếp tục canh.

Trong lúc ALARM, chuyển động mới không tạo thêm tin ALERT. Nếu sau khi arm lại xe vẫn bị di chuyển, một chu kỳ ALARM mới bắt đầu.

Với cấu hình mặc định (5 tin TRACKING, cách nhau 120 s, chờ arm 10 s), từ lúc phát hiện trộm tới lúc arm lại mất khoảng 10 phút.

### Giới hạn hiện tại

- **Chưa có cách disarm**: không có nút, chìa khóa, lệnh SMS hay BLE. Với `ATB_ARM_ON_BOOT = y`, cứ cấp nguồn là arm. Muốn dùng xe thì phải ngắt nguồn thiết bị (xem TODO).
- **ALARM kết thúc theo số tin nhắn**, không theo việc xe đã đứng yên hay chưa.
- Khi arm lại sau ALARM, tư thế hiện tại (có thể đang bị đặt nghiêng) trở thành tư thế tham chiếu mới.

## Build và nạp chương trình

Yêu cầu ESP-IDF v5.2 trở lên (dùng driver `i2c_master` mới). Đã thử với v6.x.

```bash
. $HOME/esp-idf/esp-idf/export.sh
cd anti_theft_bike
idf.py set-target esp32
idf.py menuconfig          # → "Anti-Theft Bike Configuration"
idf.py -p /dev/ttyUSB0 flash monitor
```

Trong **menuconfig → Anti-Theft Bike Configuration**, tối thiểu cần đặt:

- **Modem / SMS → Phone number**: ví dụ `+84912345678`
- **Modem / SMS → GNSS enable command**: mặc định là `AT+CGNSSPWR=1` (lệnh bật GNSS của A7670C / dòng SIMCom A76xx). Để trống nếu GPS là chip riêng tự phát NMEA.
- **Pin assignment**: nếu cách đấu nối khác với bảng ở trên.

### Danh sách tham số cấu hình

Tất cả nằm trong **menuconfig → Anti-Theft Bike Configuration**, khai báo trong [main/Kconfig.projbuild](main/Kconfig.projbuild).

**Pin assignment**

| Tham số | Mặc định | Ý nghĩa |
|---|---|---|
| `ATB_I2C_SDA_GPIO` | 21 | SDA của bus I2C (MPU6050 + LCD) |
| `ATB_I2C_SCL_GPIO` | 22 | SCL của bus I2C |
| `ATB_I2C_FREQ_HZ` | 100000 | Xung clock I2C (Hz) |
| `ATB_MPU_INT_GPIO` | -1 | Chân INT của MPU6050. -1 = không nối, đọc cờ ngắt qua I2C |
| `ATB_MPU_POLL_MS` | 100 | Chu kỳ đọc cờ ngắt khi không nối INT (ms) |
| `ATB_MODEM_TX_GPIO` | 4 | ESP32 TX → RXD của modem (lệnh AT) |
| `ATB_MODEM_RX_GPIO` | 16 | ESP32 RX ← TXD của modem |
| `ATB_MODEM_RST_GPIO` | -1 | Chân reset modem (-1 = không nối) |
| `ATB_MODEM_DTR_GPIO` | -1 | Chân DTR modem (-1 = không nối) |
| `ATB_MODEM_RI_GPIO` | -1 | Chân RI modem (-1 = không nối) |
| `ATB_GNSS_RX_GPIO` | 5 | ESP32 RX ← GNSS_TX (NMEA) |
| `ATB_GNSS_TX_GPIO` | 17 | ESP32 TX → GNSS_RX |
| `ATB_BUZZER_GPIO` | 23 | Chân còi (-1 = không có còi) |

**Buzzer** (chỉ hiện khi `ATB_BUZZER_GPIO` ≥ 0)

| Tham số | Mặc định | Ý nghĩa |
|---|---|---|
| `ATB_BUZZER_PASSIVE` | n | Bật nếu là còi thụ động (cần PWM) |
| `ATB_BUZZER_FREQ_HZ` | 2700 | Tần số PWM cho còi thụ động (Hz) |
| `ATB_BUZZER_ACTIVE_LOW` | n | Bật nếu còi kêu khi GPIO ở mức thấp |
| `ATB_BUZZER_ALARM_S` | 30 | Thời gian hú còi khi báo động (s). 0 = hú tới khi hết chế độ theo dõi |
| `ATB_BUZZER_FEEDBACK` | y | Bíp khi khởi động / ARMING / ARMED |

**Modem / SMS**

| Tham số | Mặc định | Ý nghĩa |
|---|---|---|
| `ATB_PHONE_NUMBER` | `+84000000000` | **Số nhận SMS cảnh báo**, định dạng quốc tế. Bắt buộc đổi |
| `ATB_MODEM_BAUD` | 115200 | Baud UART lệnh AT |
| `ATB_GNSS_BAUD` | 115200 | Baud UART NMEA |
| `ATB_MODEM_RST_ACTIVE_LOW` | y | Chân reset modem tích cực mức thấp |
| `ATB_GNSS_ENABLE_CMD` | `AT+CGNSSPWR=1` | Lệnh AT bật GNSS. Để trống nếu GPS là chip riêng |

**Motion detection** (xem thêm [Tinh chỉnh phát hiện chuyển động](#tinh-chỉnh-phát-hiện-chuyển-động))

| Tham số | Mặc định | Ý nghĩa |
|---|---|---|
| `ATB_MPU_MOT_THR` | 40 (~80 mg) | Ngưỡng đánh thức phần cứng. Càng thấp càng nhạy |
| `ATB_MPU_MOT_DUR_MS` | 5 | Thời gian vượt ngưỡng để MPU6050 báo ngắt (ms) |
| `ATB_ACCEL_THR_MG` | 250 | Độ lệch gia tốc so với 1 g để một mẫu tính là "active" (mg) |
| `ATB_GYRO_THR_DPS` | 30 | Tốc độ quay để một mẫu tính là "active" (°/s) |
| `ATB_TILT_THR_DEG` | 15 | Độ nghiêng so với tư thế lúc arm, vượt là báo động (°) |
| `ATB_CONFIRM_WINDOW_MS` | 2000 | Thời gian theo dõi sau khi bị đánh thức (ms) |
| `ATB_CONFIRM_MIN_ACTIVE` | 60 | Số mẫu active (100 Hz) cần trong cửa sổ để báo động |

**Alarm behaviour**

| Tham số | Mặc định | Ý nghĩa |
|---|---|---|
| `ATB_ARM_ON_BOOT` | y | Tự arm khi cấp nguồn |
| `ATB_ARM_DELAY_S` | 10 | Thời gian chờ ở ARMING trước khi bắt đầu canh (s) |
| `ATB_TRACK_INTERVAL_S` | 120 | Khoảng cách giữa các tin TRACKING (s) |
| `ATB_TRACK_MAX_SMS` | 5 | Số tin TRACKING mỗi lần báo động (0 = chỉ gửi tin ALERT) |

### Đặt cấu hình không cần menuconfig

Giá trị đang dùng được lưu trong file `sdkconfig` (không đưa lên git). Có thể sửa trực tiếp, ví dụ `CONFIG_ATB_PHONE_NUMBER="+84912345678"`, rồi build lại.

Để cấu hình được giữ lại khi xóa `sdkconfig` hoặc build trên máy khác, thêm vào `sdkconfig.defaults`:

```
CONFIG_ATB_PHONE_NUMBER="+84912345678"
CONFIG_ATB_TRACK_INTERVAL_S=60
```

> `sdkconfig` có sẵn sẽ được ưu tiên hơn `sdkconfig.defaults` và giá trị mặc định trong Kconfig. Đổi `sdkconfig.defaults` xong mà không thấy tác dụng thì xóa `sdkconfig` rồi build lại (lưu ý: mọi giá trị đã chỉnh trong menuconfig mà không có trong `sdkconfig.defaults` sẽ trở về mặc định).

**Cấu hình rút gọn khi test trên bàn** (một chu kỳ báo động còn khoảng 1 phút thay vì 10 phút). Nhớ đặt lại trước khi lắp lên xe:

```
CONFIG_ATB_ARM_DELAY_S=5
CONFIG_ATB_TRACK_INTERVAL_S=20
CONFIG_ATB_TRACK_MAX_SMS=2
CONFIG_ATB_BUZZER_ALARM_S=5
```

## SMS mẫu

```
ALERT! Bike moved.
https://maps.google.com/?q=21.028511,105.804817
Spd:0km/h Sat:8 LIVE
```

## Tinh chỉnh phát hiện chuyển động

| Tùy chọn | Mặc định | Tác dụng |
|---|---|---|
| `ATB_MPU_MOT_THR` | 40 (~80 mg) | Độ nhạy đánh thức phần cứng. Càng thấp = càng hay thức dậy |
| `ATB_ACCEL_THR_MG` | 250 mg | Độ lệch gia tốc so với 1 g được tính là "active" |
| `ATB_GYRO_THR_DPS` | 30 °/s | Tốc độ quay được tính là "active" |
| `ATB_CONFIRM_WINDOW_MS` | 2000 | Thời gian theo dõi sau khi thức dậy |
| `ATB_CONFIRM_MIN_ACTIVE` | 60 | Số mẫu active (trên 200) cần để kích hoạt |
| `ATB_TILT_THR_DEG` | 15° | Mức thay đổi độ nghiêng so với tư thế lúc bật chống trộm, tự nó đủ để kích hoạt (độ nghiêng được lọc ~0.2 s nên rung không bị tính) |

Để tinh chỉnh, chạy `idf.py monitor` và theo dõi các dòng log `motion: confirm: active=X/200 tilt=Y` trong lúc lắc, dắt và dựa vào xe.




