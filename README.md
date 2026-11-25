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

> ⚠️ **Mức logic**: kiểm tra UART của module có phải 3.3 V không. Nếu là 2.8 V hoặc 1.8 V, hoặc chạy 5 V, hãy dùng mạch chuyển mức (level shifter).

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

Máy trạng thái:

```
 DISARMED ──arm──> ARMING ──(ARM_DELAY)──> ARMED ──theft──> ALARM
                     ^                                        │
                     └────── sau TRACK_MAX_SMS tin theo dõi ──┘
```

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

## SMS mẫu

```
ALERT! Bike moved.
https://maps.google.com/?q=21.028511,105.804817
Spd:0km/h Sat:8 LIVE
```

## Tinh chỉnh phát hiện chuyển động

| Tùy chọn | Mặc định | Tác dụng |
|---|---|---|
| `ATB_MPU_MOT_THR` | 20 (~40 mg) | Độ nhạy đánh thức phần cứng. Càng thấp = càng hay thức dậy |
| `ATB_ACCEL_THR_MG` | 150 mg | Độ lệch gia tốc so với 1 g được tính là "active" |
| `ATB_GYRO_THR_DPS` | 20 °/s | Tốc độ quay được tính là "active" |
| `ATB_CONFIRM_WINDOW_MS` | 2000 | Thời gian theo dõi sau khi thức dậy |
| `ATB_CONFIRM_MIN_ACTIVE` | 40 | Số mẫu active (trên 200) cần để kích hoạt |
| `ATB_TILT_THR_DEG` | 15° | Mức thay đổi độ nghiêng so với tư thế lúc bật chống trộm, tự nó đủ để kích hoạt |

Để tinh chỉnh, chạy `idf.py monitor` và theo dõi các dòng log `motion: confirm: active=X/200 tilt=Y` trong lúc lắc, dắt và dựa vào xe.

## Xử lý sự cố

| Hiện tượng | Kiểm tra |
|---|---|
| `no answer to AT` | Đấu ngược TX/RX? Baud rate (thử 9600/115200)? Module được cấp nguồn ≥ 2 A? |
| `SIM not ready` | Lắp SIM đúng chiều? Đã tắt mã PIN? |
| Sụt áp (brownout) / khởi động lại khi gửi SMS | Nguồn quá yếu. Gắn thêm tụ lớn và dùng mạch ổn áp riêng |
| `GPS searching...` mãi không hết | Đã gắn anten GNSS và anten nhìn thấy bầu trời? Lệnh bật GNSS (`AT+CGNSSPWR=1`) có trả về `OK` không? Cold start có thể mất 1–5 phút |
| Cảnh báo `WHO_AM_I = 0x70` | MPU6050 bản clone, thường vẫn chạy tốt |
| LCD trắng / hiện ô vuông | Chỉnh biến trở độ tương phản. Thử địa chỉ 0x3F |

## Lộ trình / TODO

- [ ] Bật/tắt chống trộm bằng lệnh SMS (`ARM`, `DISARM`, `STATUS`) từ số của chủ xe (dùng chân RI + `AT+CMGR`)
- [ ] Công tắc bật chống trộm vật lý, hoặc chìa khóa BLE/RFID
- [x] Ngõ ra còi / buzzer
- [ ] Lưu cấu hình vào NVS (số điện thoại, trạng thái chống trộm qua các lần khởi động lại)
- [ ] Deep sleep với MPU INT làm nguồn đánh thức, để tiết kiệm ắc quy xe
- [ ] Giám sát điện áp ắc quy xe (ADC) và gửi cảnh báo "mất nguồn"
- [ ] Thử lại `modem_init()` khi thất bại, và giám sát đăng ký mạng
- [ ] Gửi vị trí qua GPRS/MQTT bên cạnh SMS
