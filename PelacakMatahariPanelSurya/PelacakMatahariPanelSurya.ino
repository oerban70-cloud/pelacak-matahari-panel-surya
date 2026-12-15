/*
 * Video YouTube (Short): https://www.youtube.com/shorts/xYsT61NcEcE
 * Channel: Sagalana — https://www.youtube.com/@sagalana8347
 */

/*
 * Pelacak Matahari Panel Surya Otomatis — ESP32 + 2x LDR + Servo SG90 + LCD I2C
 *
 * Cara kerja:
 *   Dua sensor LDR (kiri dan kanan) dipasang di kedua sisi panel surya,
 *   dipisahkan sekat kecil supaya bayangan matahari jatuh berbeda di
 *   keduanya. ESP32 membandingkan terang kiri dan kanan, lalu memutar
 *   servo SG90 satu derajat ke sisi yang lebih terang. Kalau selisihnya
 *   kecil (di dalam deadband), panel dianggap sudah menghadap matahari
 *   dan servo diam — lampu hijau menyala sebagai tanda "terkunci".
 *   Saat gelap (malam hari), panel diparkir tegak lurus (90 derajat)
 *   menunggu matahari terbit.
 *
 * Tombol mode (GPIO15, tekan ke GND):
 *   Sekali tekan = pindah AUTO <-> MANUAL. Di mode MANUAL servo diam
 *   di sudut terakhir, cocok untuk menguji gerakan servo tanpa sensor.
 *
 * Wiring (lihat schematic.png):
 *   LDR kiri    -> GPIO34 (ADC) + resistor 10k ke GND (pembagi tegangan)
 *   LDR kanan   -> GPIO35 (ADC) + resistor 10k ke GND (pembagi tegangan)
 *   Servo SG90  -> sinyal GPIO13, VCC 5V, GND (catu 5V terpisah dari
 *                  pin 3V3 — servo menarik arus sampai 650 mA saat
 *                  bergerak, jangan dicatu dari pin 3V3 ESP32)
 *   LCD I2C 16x2 (alamat 0x27) -> SDA GPIO21, SCL GPIO22, VCC 5V, GND
 *   LED hijau   -> GPIO2 lewat resistor 220 ohm ke GND
 *   Tombol mode -> GPIO15 ke GND (pull-up internal aktif)
 *   ESP32 dicatu adaptor 5V 2A lewat USB
 *
 * Library yang dipakai (sudah termasuk di folder libraries/):
 *   ESP32Servo 3.2.1, LiquidCrystal_I2C 1.1.2
 *
 * Terverifikasi compile: ESP32 Dev Module, Arduino core ESP32 4.0.0.
 */

#include <Arduino.h>
#include <Wire.h>
#include <ESP32Servo.h>
#include <LiquidCrystal_I2C.h>

// -------------------- Konfigurasi pin --------------------
const uint8_t PIN_LDR_KIRI   = 34;  // ADC1, sensor cahaya sisi kiri panel
const uint8_t PIN_LDR_KANAN  = 35;  // ADC1, sensor cahaya sisi kanan panel
const uint8_t PIN_SERVO      = 13;  // sinyal PWM servo SG90
const uint8_t PIN_LED_KUNCI  = 2;   // LED hijau: menyala saat panel terkunci matahari
const uint8_t PIN_TOMBOL     = 15;  // tombol mode AUTO/MANUAL (tekan ke GND)

// -------------------- Konstanta perilaku --------------------
const uint16_t ADC_MAKSIMUM      = 4095;  // resolusi ADC ESP32 12-bit
const uint16_t DEADBAND          = 60;    // selisih di bawah ini = sudah menghadap matahari
const uint16_t AMBANG_GELAP      = 200;   // kedua LDR di bawah ini = malam hari
const uint8_t  LANGKAH_SERVO     = 1;     // derajat per langkah koreksi
const uint16_t INTERVAL_BACA_MS  = 100;   // baca sensor tiap 100 ms
const uint16_t INTERVAL_LCD_MS   = 500;   // perbarui LCD tiap 500 ms
const uint16_t DEBOUNCE_MS       = 200;   // debounce tombol mode
const uint8_t  JUMLAH_SAMPEL     = 5;     // sampel dirata-rata per pembacaan
const uint8_t  SUDUT_MINIMUM     = 0;     // servo paling kiri (menghadap timur)
const uint8_t  SUDUT_MAKSIMUM    = 180;   // servo paling kanan (menghadap barat)
const uint8_t  SUDUT_PARKIR      = 90;    // posisi parkir malam hari (tegak)
const uint16_t PULSA_MIN_US      = 500;   // pulsa servo SG90 posisi 0 derajat
const uint16_t PULSA_MAKS_US     = 2400;  // pulsa servo SG90 posisi 180 derajat
const uint8_t  ALAMAT_LCD        = 0x27;  // alamat I2C LCD 16x2
const uint8_t  KOLOM_LCD         = 16;
const uint8_t  BARIS_LCD         = 2;

// -------------------- Objek perangkat --------------------
Servo servoPanel;
LiquidCrystal_I2C lcd(ALAMAT_LCD, KOLOM_LCD, BARIS_LCD);

// -------------------- Status berjalan --------------------
uint8_t  sudutPanel   = SUDUT_PARKIR;  // sudut servo saat ini
bool     modeOtomatis = true;          // true = AUTO, false = MANUAL
bool     malamHari    = false;         // true = kedua LDR gelap
int16_t  selisihTerakhir = 0;          // kiri - kanan (positif = kiri lebih terang)
uint32_t waktuBacaTerakhir  = 0;
uint32_t waktuLcdTerakhir   = 0;
uint32_t waktuTombolTerakhir = 0;

// Baca satu LDR dengan rata-rata beberapa sampel supaya stabil.
uint16_t bacaLdr(uint8_t pin) {
  uint32_t jumlah = 0;
  for (uint8_t i = 0; i < JUMLAH_SAMPEL; i++) {
    jumlah += analogRead(pin);
    delay(2);
  }
  return jumlah / JUMLAH_SAMPEL;
}

// Gerakkan servo ke sudut baru, dijaga tetap di dalam 0-180 derajat.
// Parameter int16_t supaya sudut 0 dikurangi 1 tidak underflow ke 255.
void gerakKeSudut(int16_t sudutBaru) {
  sudutBaru = constrain(sudutBaru, (int16_t)SUDUT_MINIMUM, (int16_t)SUDUT_MAKSIMUM);
  if (sudutBaru != sudutPanel) {
    sudutPanel = sudutBaru;
    servoPanel.write(sudutPanel);
  }
}

// Satu langkah pelacakan: bandingkan LDR kiri-kanan, koreksi 1 derajat.
void lacakMatahari() {
  uint16_t kiri  = bacaLdr(PIN_LDR_KIRI);
  uint16_t kanan = bacaLdr(PIN_LDR_KANAN);
  selisihTerakhir = (int16_t)kiri - (int16_t)kanan;

  // Malam hari: kedua sensor gelap, parkir panel tegak dan matikan LED.
  if (kiri < AMBANG_GELAP && kanan < AMBANG_GELAP) {
    malamHari = true;
    digitalWrite(PIN_LED_KUNCI, LOW);
    gerakKeSudut(SUDUT_PARKIR);
    return;
  }
  malamHari = false;

  // Selisih masih di dalam deadband: panel sudah menghadap matahari.
  if (abs(selisihTerakhir) <= (int16_t)DEADBAND) {
    digitalWrite(PIN_LED_KUNCI, HIGH);
    return;
  }
  digitalWrite(PIN_LED_KUNCI, LOW);

  // Kiri lebih terang: putar ke kiri (sudut mengecil);
  // kanan lebih terang: putar ke kanan (sudut membesar).
  if (selisihTerakhir > 0) {
    gerakKeSudut(sudutPanel - LANGKAH_SERVO);
  } else {
    gerakKeSudut(sudutPanel + LANGKAH_SERVO);
  }
}

// Tombol ditekan (LOW karena pull-up): ganti mode AUTO/MANUAL.
void cekTombolMode() {
  if (digitalRead(PIN_TOMBOL) == LOW &&
      millis() - waktuTombolTerakhir > DEBOUNCE_MS) {
    waktuTombolTerakhir = millis();
    modeOtomatis = !modeOtomatis;
    Serial.print("Mode: ");
    Serial.println(modeOtomatis ? "AUTO" : "MANUAL");
  }
}

// Tampilkan sudut, selisih cahaya, dan mode di LCD.
void tampilkanLcd() {
  lcd.setCursor(0, 0);
  lcd.print("Sudut:");
  lcd.print(sudutPanel);
  lcd.print((char)223);  // simbol derajat
  lcd.print("    ");
  lcd.setCursor(0, 1);
  if (malamHari) {
    lcd.print("MALAM-PARKIR    ");
  } else if (!modeOtomatis) {
    lcd.print("MANUAL          ");
  } else if (abs(selisihTerakhir) <= (int16_t)DEADBAND) {
    lcd.print("TERKUNCI        ");
  } else {
    lcd.print("Lacak d:");
    lcd.print(selisihTerakhir);
    lcd.print("   ");
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED_KUNCI, OUTPUT);
  pinMode(PIN_TOMBOL, INPUT_PULLUP);
  digitalWrite(PIN_LED_KUNCI, LOW);

  // LCD: mulai dari posisi parkir supaya panel tidak miring saat boot.
  lcd.init();
  lcd.backlight();
  lcd.print("Pelacak Matahari");
  lcd.setCursor(0, 1);
  lcd.print("Panel Surya");
  delay(1500);
  lcd.clear();

  // Servo: kalibrasi pulsa SG90, mulai dari tengah (90 derajat).
  servoPanel.setPeriodHertz(50);
  servoPanel.attach(PIN_SERVO, PULSA_MIN_US, PULSA_MAKS_US);
  servoPanel.write(SUDUT_PARKIR);

  Serial.println("Pelacak matahari panel surya siap.");
  Serial.println("Tombol GPIO15: ganti mode AUTO/MANUAL.");
}

void loop() {
  cekTombolMode();

  if (modeOtomatis && millis() - waktuBacaTerakhir >= INTERVAL_BACA_MS) {
    waktuBacaTerakhir = millis();
    lacakMatahari();
  }

  if (millis() - waktuLcdTerakhir >= INTERVAL_LCD_MS) {
    waktuLcdTerakhir = millis();
    tampilkanLcd();
  }
}
