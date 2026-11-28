// config.h – Hằng số cấu hình phần cứng và thời gian của firmware TV1.
// Chân nối theo bảng mục 5 tài liệu dự án (ESP32 DevKit dòng ESP32 thường).
#pragma once
#include <Arduino.h>

// ---------- Chân nối ----------
constexpr uint8_t PIN_DHT       = 4;   // DHT22 DATA
constexpr uint8_t PIN_I2C_SDA   = 21;  // BH1750 SDA
constexpr uint8_t PIN_I2C_SCL   = 22;  // BH1750 SCL
constexpr uint8_t PIN_LED_RED   = 25;  // LED đỏ, qua trở 330 Ω
constexpr uint8_t PIN_LED_GREEN = 26;  // LED xanh, qua trở 330 Ω
constexpr uint8_t PIN_BUZZER    = 27;  // còi qua NPN 2N2222 (trở 1 kΩ vào base); HIGH = kêu

// ---------- Nhịp đo ----------
constexpr uint32_t SAMPLE_PERIOD_MS       = 5000;  // CN01: mỗi 5 giây một mẫu
constexpr uint32_t FIRST_SAMPLE_DELAY_MS  = 2000;  // DHT22 cần khoảng 2 giây sau khi cấp nguồn

// ---------- Định danh thiết bị (báo cho TV2) ----------
// Khác "esp32-room-01" của tools/fake_device.py để thiết bị thật và giả lập không lẫn dữ liệu.
#define DEVICE_ID "esp32-phong01"

// ---------- Mạng ----------
constexpr uint32_t WIFI_ATTEMPT_TIMEOUT_MS  = 15000; // thời gian tối đa cho một lần thử kết nối
constexpr uint32_t WIFI_BACKOFF_MIN_MS      = 2000;  // khoảng chờ trước lần thử lại đầu tiên
constexpr uint32_t WIFI_BACKOFF_MAX_MS      = 60000; // khoảng chờ tối đa (nhân đôi sau mỗi lần hỏng)
// Tự cứu khi kết nối lại bị kẹt (26/11: mất Wi-Fi lúc sáng, thử lại mãi không được, khởi động lại thì vào ngay).
constexpr uint8_t  WIFI_RADIO_RESET_AFTER   = 3;      // số lần thử hỏng liên tiếp thì tắt/bật lại hẳn Wi-Fi
// Mất Wi-Fi liên tục quá 3 phút thì khởi động lại ESP32. 26/11 lúc 9:07: tắt/bật Wi-Fi 2 lần không được
// (mã lý do 2), khởi động lại thì vào mạng sau 5 s. 3 phút > 2 phút của tình huống 4 (tắt router 2 phút).
constexpr uint32_t WIFI_REBOOT_AFTER_MS     = 180000;
constexpr uint32_t HTTP_CONNECT_TIMEOUT_MS  = 4000;  // chờ mở kết nối TCP tới laptop; >2 s để kịp gửi lại SYN khi
                                                     // mất gói (Wi-Fi nhà trọ đo được trễ 80–160 ms, mất ~2,5 % gói)
// LED xanh chỉ chuyển sang nháy khi số lần gửi KHÔNG tới được backend liên tiếp đạt mức này (~10 s).
// Một lần lỗi lẻ (Wi-Fi trễ) không làm đèn chập chờn; backend có trả lời (kể cả lỗi 4xx/5xx) vẫn tính là tới được.
constexpr uint8_t  LINK_FAILS_TO_BLINK      = 2;
constexpr uint16_t HTTP_RESPONSE_TIMEOUT_MS = 3000;  // chờ phản hồi HTTP (docs/api.md: backend trả lời < 3 s)
// Gửi chạy ở tác vụ mạng riêng nên thời gian chờ không làm trễ nhịp đo; lỗi mạng thì gửi lại 1 lần.
