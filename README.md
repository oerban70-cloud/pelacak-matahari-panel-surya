# Pelacak Matahari Panel Surya Otomatis — ESP32 + 2x LDR + Servo SG90

Panel surya yang diam tidak pernah mendapat sinar penuh seharian: pagi
matahari di timur, siang di atas kepala, sore di barat, sementara panel
tetap menghadap satu arah. Alat ini membuat panel mengikuti matahari
sendiri — dua sensor cahaya LDR membandingkan terangnya langit di kiri
dan kanan panel, lalu servo SG90 memutar panel ke sisi yang lebih terang,
satu derajat demi satu derajat, sampai panel menghadap matahari. Layar LCD
menampilkan sudut panel dan status pelacakan, lampu hijau menyala saat
panel sudah "terkunci" menghadap matahari, dan saat malam tiba panel
diparkir tegak menunggu matahari terbit.

Video: https://www.youtube.com/shorts/xYsT61NcEcE

## Yang dibutuhkan

| Komponen | Keterangan |
| --- | --- |
| ESP32 DevKit | WiFi + Bluetooth, dicatu USB 5V |
| Sensor cahaya LDR GL5528, 2 buah | Satu di sisi kiri panel, satu di sisi kanan |
| Resistor 10k ohm, 2 buah | Pembagi tegangan untuk tiap LDR |
| Servo SG90 | Putaran 0–180 derajat, torsi 1,8 kg-cm |
| LCD 16x2 I2C (alamat 0x27) | Menampilkan sudut panel dan status |
| LED hijau + resistor 220 ohm | Menyala saat panel terkunci menghadap matahari |
| Tombol tekan (push button) | Ganti mode AUTO / MANUAL |
| Panel surya mini 6V | Beban mekanik yang digerakkan servo |
| Adaptor 5V 2A | Catu daya USB untuk ESP32 |

## Wiring

| LDR kiri | ESP32 |
| --- | --- |
| 3V3 (lewat LDR) | 3V3 |
| OUT (titik tengah pembagi) | GPIO34 (ADC) |
| GND (lewat resistor 10k) | GND |

| LDR kanan | ESP32 |
| --- | --- |
| 3V3 (lewat LDR) | 3V3 |
| OUT (titik tengah pembagi) | GPIO35 (ADC) |
| GND (lewat resistor 10k) | GND |

| Servo SG90 | ESP32 |
| --- | --- |
| Sinyal (kabel oranye) | GPIO13 |
| VCC (kabel merah) | 5V (pin VIN) |
| GND (kabel coklat) | GND |

| LCD 16x2 I2C | ESP32 |
| --- | --- |
| SDA | GPIO21 |
| SCL | GPIO22 |
| VCC | 5V (pin VIN) |
| GND | GND |

| Lainnya | ESP32 |
| --- | --- |
| LED hijau (lewat resistor 220 ohm) | GPIO2 |
| Tombol mode (ke GND, pull-up internal) | GPIO15 |

Lihat `schematic.png` untuk skema lengkapnya.

> PERHATIAN: servo SG90 menarik arus sampai 650 mA saat bergerak — catu
> dari 5V adaptor (pin VIN), JANGAN dari pin 3V3 ESP32. Regulator 3V3 di
> board hanya sanggup sekitar 600 mA untuk seluruh board.

## Cara kerja

Tiap LDR dipasang seri dengan resistor 10k membentuk pembagi tegangan:
makin terang cahaya yang diterima LDR, makin kecil hambatannya, makin
tinggi tegangan di titik tengah pembagi. ESP32 membaca kedua titik tengah
lewat ADC 12-bit (nilai 0–4095) tiap 100 milidetik, dirata-rata dari 5
sampel supaya stabil.

Selisih kiri-kanan dibandingkan dengan deadband 60. Kalau selisihnya di
dalam deadband, panel dianggap sudah menghadap matahari: servo diam dan
LED hijau menyala. Kalau kiri lebih terang, servo bergerak 1 derajat ke
kiri; kalau kanan lebih terang, 1 derajat ke kanan. Gerakan 1 derajat per
langkah membuat panel bergerak halus tanpa bergetar (hunting) di sekitar
posisi yang benar.

Sekat kecil di antara kedua LDR membuat bayangan matahari jatuh berbeda
di keduanya — tanpa sekat, kedua LDR menerima cahaya yang hampir sama dan
panel tidak tahu harus berputar ke mana.

Saat kedua LDR gelap (nilai di bawah 200, malam hari), panel diparkir di
sudut 90 derajat dan LED dimatikan. Tombol mode mengganti AUTO ke MANUAL:
di mode MANUAL servo diam di sudut terakhir, cocok untuk menguji gerakan
servo tanpa menunggu matahari.

Dibanding panel yang diam menghadap satu arah, pelacak satu sumbu seperti
ini umumnya menangkap daya 20–25 persen lebih banyak dalam sehari, karena
panel selalu menghadap matahari dari pagi sampai sore.

## Konfigurasi

| Pengaturan | Nilai |
| --- | --- |
| Deadband (selisih dianggap sudah menghadap) | 60 (ADC 0–4095) |
| Ambang gelap (malam hari) | 200 |
| Langkah servo per koreksi | 1 derajat |
| Interval baca sensor | 100 ms |
| Interval perbarui LCD | 500 ms |
| Rentang sudut servo | 0–180 derajat |
| Sudut parkir malam hari | 90 derajat |
| Pulsa servo SG90 | 500–2400 mikrodetik, 50 Hz |
| Debounce tombol mode | 200 ms |
| Serial Monitor | 115200 baud |

## Hasil compile (terverifikasi)

- Board: ESP32 DevKit (`esp32:esp32:esp32`), ESP32 core 4.0.0
- Sketch: 337.275 byte (25%) dari 1.310.720 byte program storage
- RAM: 25.092 byte (7%) dari 327.680 byte dynamic memory
- Library: ESP32Servo 3.2.1, LiquidCrystal_I2C 1.1.2
  (lihat folder `libraries/`)

## Lisensi

MIT — lihat `LICENSE`.
