/*
 * tv1_test_phan_cung.ino – Kiểm tra từng khối phần cứng ngay sau khi lắp (TV1, tuần 1).
 * Nạp sketch này TRƯỚC firmware chính. Serial Monitor: 115200 baud, chọn "New Line".
 * Gõ một số rồi Enter:
 *   1 = LED đỏ   2 = LED xanh   3 = còi   4 = DHT22   5 = quét I2C + BH1750   0 = chạy tất cả
 * Tọa độ trong thông báo lỗi khớp bảng cắm breadboard của tài liệu hướng dẫn tuần 1.
 */
#include <Wire.h>
#include <DHT.h>
#include <BH1750.h>
#include "driver/rtc_io.h"  // trở kéo lên của chân RTC (GPIO13/25/26/27) khi đo bằng ADC (test 6)

const uint8_t PIN_DHT = 4, PIN_SDA = 21, PIN_SCL = 22;
const uint8_t PIN_LED_RED = 25, PIN_LED_GREEN = 26, PIN_BUZZER = 27;

DHT dht(PIN_DHT, DHT22);
BH1750 lightMeter;

void blinkPin(uint8_t pin, int times, int onMs, int offMs) {
  for (int i = 0; i < times; i++) {
    digitalWrite(pin, HIGH);
    delay(onMs);
    digitalWrite(pin, LOW);
    delay(offMs);
  }
}

void testRed() {
  Serial.println(F("[1] LED do nhay 3 lan..."));
  blinkPin(PIN_LED_RED, 3, 300, 300);
  Serial.println(F("    Khong sang? Kiem tra: day GPIO25 o j4, tro 330 ohm f4-f8,"));
  Serial.println(F("    LED chan dai h8 / chan ngan h9, day noi j9 -> dai J- (GND)."));
}

void testGreen() {
  Serial.println(F("[2] LED xanh nhay 3 lan..."));
  blinkPin(PIN_LED_GREEN, 3, 300, 300);
  Serial.println(F("    Khong sang? Kiem tra: day GPIO26 o j12, tro 330 ohm f12-f16,"));
  Serial.println(F("    LED chan dai h16 / chan ngan h17, day noi j17 -> dai J- (GND)."));
}

void testBuzzer() {
  Serial.println(F("[3] Coi keu 3 tieng ngan..."));
  blinkPin(PIN_BUZZER, 3, 150, 350);
  Serial.println(F("    Im lang? Kiem tra: day 5V/VIN o g20, coi (+) j20 / (-) j23, transistor C g23 B g24 E g25,"));
  Serial.println(F("    tro 1k d24-f24, day GPIO27 o b24, tro 10k j24 -> J-, day noi j25 -> J-, diode vach o f20."));
}

// ---------- Test 6: đo mạch LED/còi theo sơ đồ, không cần nhìn đèn ----------
// Tắt ngõ ra, bật trở kéo lên bên trong (~45 kΩ) rồi đọc điện áp chân bằng ADC:
//   GPIO -> trở 330 Ω -> LED -> GND : LED "kẹp" điện áp ở mức Vf (~1,5–2,6 V)
//   GPIO -> trở 1 kΩ -> base 2N2222 -> emitter -> GND : tiếp giáp B-E kẹp ~0,5–0,9 V
//   hở mạch (thiếu dây/LED/trở hoặc mất GND) : trở kéo lên đưa lên ~3,1 V
//   chập xuống GND : ~0 V
// GPIO13 không nối gì làm mốc "hở mạch" để chắc phép đo đúng.
const uint8_t PIN_FREE_REF = 13;

uint32_t pullupMillivolts(uint8_t pin) {
  pinMode(pin, INPUT);
  analogRead(pin);  // lần đầu: gắn chân vào ADC (driver tắt trở kéo)
  rtc_gpio_pulldown_dis((gpio_num_t)pin);
  rtc_gpio_pullup_en((gpio_num_t)pin);
  delay(20);
  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) sum += analogReadMilliVolts(pin);
  rtc_gpio_pullup_dis((gpio_num_t)pin);
  return sum / 8;
}

void restoreOutputs() {
  for (uint8_t p : {PIN_LED_RED, PIN_LED_GREEN, PIN_BUZZER}) {
    pinMode(p, OUTPUT);
    digitalWrite(p, LOW);
  }
}

void reportLed(const char* name, uint8_t pin, uint32_t mv, const char* where) {
  Serial.printf("    %s (GPIO%u): %lu mV -> ", name, (unsigned)pin, (unsigned long)mv);
  if (mv >= 2900) {
    Serial.printf("HO MACH. Kiem tra theo so do: %s\n", where);
  } else if (mv < 300) {
    Serial.println(F("CHAP XUONG GND (truoc LED): xem day/tro co cham dai J- khong"));
  } else if (mv < 1000) {
    Serial.println(F("thap bat thuong: LED co the bi chap, hoac cam nham vao nhanh coi"));
  } else {
    Serial.println(F("OK: co tro + LED + duong ve GND"));
  }
}

void testCircuits() {
  Serial.println(F("[6] Do mach LED/coi theo so do (khong can nhin den)..."));
  const uint32_t ref = pullupMillivolts(PIN_FREE_REF);
  Serial.printf("    Moc ho mach GPIO13 (khong noi gi): %lu mV%s\n", (unsigned long)ref,
                ref >= 2900 ? " (phep do dung)" : " -> phep do KHONG tin cay, bo qua ket qua duoi");
  const uint32_t red = pullupMillivolts(PIN_LED_RED);
  const uint32_t green = pullupMillivolts(PIN_LED_GREEN);
  const uint32_t buz = pullupMillivolts(PIN_BUZZER);
  restoreOutputs();
  reportLed("LED do", PIN_LED_RED, red,
            "day D25->j4, tro 330 f4-f8, LED chan dai h8/ngan h9 (dung chieu), day j9->J-, day 3 GND ESP32->J-");
  reportLed("LED xanh", PIN_LED_GREEN, green,
            "day D26->j12, tro 330 f12-f16, LED chan dai h16/ngan h17 (dung chieu), day j17->J-, day 3 GND ESP32->J-");
  Serial.printf("    Coi (GPIO27): %lu mV -> ", (unsigned long)buz);
  if (buz >= 2900) {
    Serial.println(F("HO MACH. Kiem tra: day D27->b24, tro 1k d24-f24, transistor B g24 / E g25, day j25->J-"));
  } else if (buz < 300) {
    Serial.println(F("CHAP XUONG GND: xem tro 1k / chan B transistor"));
  } else if (buz <= 1100) {
    Serial.println(F("OK: co tro 1k + tiep giap B-E transistor ve GND (nguon 5V cua coi xem bang test 3)"));
  } else {
    Serial.println(F("bat thuong: co the cam nham LED vao nhanh coi"));
  }
  if (red >= 2900 && green >= 2900 && buz >= 2900) {
    Serial.println(F("    => Ca 3 nhanh deu ho: gan nhu chac chan MAT GND dai J- (day 3: GND ESP32 -> J- gan hang 2)."));
  }
}

void testDht() {
  Serial.println(F("[4] Doc DHT22 (cho 2,5 s)..."));
  delay(2500);  // DHT22 doc toi da 1 lan moi 2 giay
  const float h = dht.readHumidity(true);
  const float t = dht.readTemperature(false, false);
  if (isnan(h) || isnan(t)) {
    Serial.println(F("    LOI: khong doc duoc DHT22."));
    Serial.println(F("    Kiem tra: DHT22 OUT o e4, day GPIO4 o c4, DHT22 + vao dai A+ (3V3), - vao dai A- (GND);"));
    Serial.println(F("    module chua co tro keo len thi them tro 10k tu a4 len dai A+."));
  } else {
    Serial.printf("    OK: %.1f C, %.1f %%RH\n", t, h);
  }
}

// Đo mức một đường I2C khi tắt bộ I2C, lần lượt với trở kéo xuống rồi kéo lên bên trong ESP32 (~45 kΩ).
// Module BH1750 có trở kéo lên (~4,7–10 kΩ) tới VCC của nó, mạnh hơn trở trong ESP32:
//   kéo xuống vẫn đọc 1  -> có trở kéo lên của module = module có nguồn, dây tới được
//   kéo xuống 0, kéo lên 1 -> đường hở: dây chưa tới module, hoặc module chưa có nguồn VCC
//   kéo lên vẫn đọc 0    -> đường bị giữ thấp: chập GND, dính thiếc, hoặc chip chưa có nguồn kẹp xuống
const char* lineState(uint8_t pin) {
  pinMode(pin, INPUT_PULLDOWN);
  delay(3);
  const int withDown = digitalRead(pin);
  pinMode(pin, INPUT_PULLUP);
  delay(3);
  const int withUp = digitalRead(pin);
  pinMode(pin, INPUT);
  if (withDown) return "OK (co tro keo len cua module)";
  if (withUp) return "HO (day chua toi module hoac module chua co nguon VCC)";
  return "BI GIU THAP (chap GND / dinh thiec / module chua co nguon)";
}

void testI2c() {
  Serial.println(F("[5] Quet bus I2C (SDA=GPIO21, SCL=GPIO22)..."));
  Wire.end();  // tạm tắt I2C để đọc mức chân
  const char* sda = lineState(PIN_SDA);
  const char* scl = lineState(PIN_SCL);
  Serial.printf("    Muc SDA (GPIO21, hang 9):  %s\n", sda);
  Serial.printf("    Muc SCL (GPIO22, hang 11): %s\n", scl);
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(100000);
  int found = 0;
  uint8_t bhAddr = 0;
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.printf("    Thay thiet bi o 0x%02X\n", a);
      found++;
      if (a == 0x23 || a == 0x5C) bhAddr = a;
    }
  }
  if (found == 0) {
    // Thử hoán đổi SDA/SCL: thứ tự chân module là VCC-GND-SCL-SDA-ADDR nên rất dễ cắm đảo.
    Wire.end();
    Wire.begin(PIN_SCL, PIN_SDA);
    uint8_t swapped = 0;
    for (uint8_t a : {(uint8_t)0x23, (uint8_t)0x5C}) {
      Wire.beginTransmission(a);
      if (Wire.endTransmission() == 0) swapped = a;
    }
    Wire.end();
    Wire.begin(PIN_SDA, PIN_SCL);
    Wire.setClock(100000);
    if (swapped) {
      Serial.printf("    LOI: SDA va SCL bi DAO (dao lai thi thay BH1750 o 0x%02X).\n", swapped);
      Serial.println(F("    Sua: chan SDA cua module -> e9, chan SCL -> e11 (rut USB truoc)."));
      return;
    }
    Serial.println(F("    LOI: khong thay thiet bi nao."));
    Serial.println(F("    Kiem tra: BH1750 SDA o e9 + GPIO21 o c9; SCL o e11 + GPIO22 o c11;"));
    Serial.println(F("    VCC vao dai A+ (3V3), GND vao dai A-; khong dao SDA/SCL."));
    return;
  }
  if (!bhAddr) {
    Serial.println(F("    Co thiet bi I2C nhung khong phai BH1750 (0x23 hoac 0x5C)."));
    return;
  }
  if (!lightMeter.begin(BH1750::CONTINUOUS_HIGH_RES_MODE, bhAddr, &Wire)) {
    Serial.println(F("    LOI: BH1750 khong nhan lenh cau hinh."));
    return;
  }
  delay(200);  // lan do dau tien can khoang 180 ms
  for (int i = 0; i < 3; i++) {
    const float lx = lightMeter.readLightLevel();
    if (lx < 0) Serial.println(F("    LOI doc BH1750"));
    else Serial.printf("    OK: %.1f lux (che tay len cam bien thi so phai giam)\n", lx);
    delay(1000);
  }
}

void printMenu() {
  Serial.println();
  Serial.println(F("== Kiem tra phan cung TV1 =="));
  Serial.println(F("1 LED do | 2 LED xanh | 3 coi | 4 DHT22 | 5 I2C + BH1750 | 6 do mach LED/coi | 0 tat ca"));
}

void setup() {
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  pinMode(PIN_LED_RED, OUTPUT);
  digitalWrite(PIN_LED_RED, LOW);
  pinMode(PIN_LED_GREEN, OUTPUT);
  digitalWrite(PIN_LED_GREEN, LOW);
  Serial.begin(115200);
  delay(300);
  dht.begin();
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(100000);
  printMenu();
}

void loop() {
  if (!Serial.available()) return;
  const char c = (char)Serial.read();
  switch (c) {
    case '1': testRed(); break;
    case '2': testGreen(); break;
    case '3': testBuzzer(); break;
    case '4': testDht(); break;
    case '5': testI2c(); break;
    case '6': testCircuits(); break;
    case '0': testCircuits(); testRed(); testGreen(); testBuzzer(); testDht(); testI2c(); break;
    default: return;  // bo qua Enter va ky tu khac
  }
  printMenu();
}
