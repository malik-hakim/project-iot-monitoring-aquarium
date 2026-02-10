# 🔌 ESP32 Aquarium Monitoring & Control System

[![ESP32](https://img.shields.io/badge/ESP32-IoT-red.svg)](https://www.espressif.com/)
[![Arduino](https://img.shields.io/badge/Arduino-Compatible-00979D.svg)](https://www.arduino.cc/)
[![License](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

Firmware ESP32 untuk sistem monitoring dan kontrol akuarium ikan guppy dengan fitur auto pH treatment dan auto feeding menggunakan servo 180°.

## 🔗 Related Repositories

- **📊 Web Dashboard**: [Guppy Monitoring Dashboard](https://github.com/yourusername/guppy-monitoring-dashboard)
  - Flask server, REST API, dan web interface
  - Real-time monitoring dan data visualization
  - Configuration management untuk feeding system

## 📋 Daftar Isi

- [Fitur Utama](#-fitur-utama)
- [Hardware Requirements](#-hardware-requirements)
- [Pin Configuration](#-pin-configuration)
- [Library Dependencies](#-library-dependencies)
- [Installation](#-installation)
- [Configuration](#-configuration)
- [System Logic](#-system-logic)
- [Serial Monitor Output](#-serial-monitor-output)
- [Troubleshooting](#-troubleshooting)
- [API Communication](#-api-communication)
- [Contributing](#-contributing)

## ✨ Fitur Utama

### 📊 Real-time Monitoring
- ✅ **pH Sensor Analog**: Pembacaan pH dengan averaging 10 samples
- ✅ **DS18B20 Temperature**: Sensor suhu digital waterproof
- ✅ **ADC & Voltage Monitoring**: Raw data untuk debugging
- ✅ **Auto Send to Server**: Interval 2 detik via HTTP POST

### 💊 Auto pH Treatment System
- ✅ **State Machine Logic**: IDLE → PUMP_ON → PUMP_WAIT
- ✅ **Smart Detection**: 3 kategori pH (IDEAL, MEMBAIK, ABNORMAL)
- ✅ **Cycle Management**: Pompa ON 2s, OFF 10s, evaluasi otomatis
- ✅ **Safety Features**:
  - Timeout 5 menit
  - Warning setiap 5 cycles
  - Auto-stop saat pH ideal
- ✅ **Active Low Relay**: Kompatibel dengan relay module umum

### 🐠 Auto Feeding System (Servo 180°)
- ✅ **Full Rotation Servo**: 0° → 180° → 0°
- ✅ **Flexible Timing**:
  - Gerak ke 180°: 1.5 detik
  - Gerak kembali 0°: 1.5 detik
- ✅ **Smart Triggers**:
  - Toggle ON: Feed segera
  - First time: Feed langsung
  - Interval: Feed sesuai jadwal
- ✅ **Web Configuration**: Interval diatur dari dashboard
- ✅ **Feeding Counter**: Total pemberian pakan tercatat
- ✅ **Timestamp Tracking**: Waktu feeding terakhir

### 🔄 Communication Features
- ✅ **WiFi Connectivity**: Auto-connect dengan retry
- ✅ **HTTP POST**: Kirim data sensor ke server
- ✅ **HTTP GET**: Load konfigurasi feeding
- ✅ **Config Polling**: Cek update setiap 5 detik
- ✅ **JSON Payload**: Format data terstruktur

## 🔌 Hardware Requirements

### Komponen Utama
| Komponen | Spesifikasi | Qty |
|----------|-------------|-----|
| ESP32 DevKit | ESP32-WROOM-32 | 1 |
| pH Sensor Analog | 0-14 pH dengan BNC probe | 1 |
| DS18B20 | Waterproof temperature sensor | 1 |
| Relay Module | 5V Single Channel (Active Low) | 1 |
| Servo Motor SG90 | 180° rotation | 1 |
| Water Pump | 3-12V DC pump | 1 |
| Power Supply | 5V 2A minimum | 1 |
| Resistor | 4.7kΩ (untuk DS18B20 pullup) | 1 |
| Breadboard/PCB | - | 1 |
| Jumper Wires | Male-Male, Male-Female | Set |


## 📌 Pin Configuration

```cpp
// ==================== PIN DEFINITIONS ====================
#define PH_PIN 34              // ADC1_CH6 - Analog pH sensor
#define RELAY_PIN 14           // Digital output untuk relay pompa
#define ONE_WIRE_BUS 23        // Data pin DS18B20
#define SERVO_PIN 13           // PWM output untuk servo motor
```

### Pin Mapping Table

| ESP32 Pin | Fungsi | Koneksi Ke | Tipe |
|-----------|--------|------------|------|
| GPIO 34 | Analog Input | pH Sensor Signal | ADC |
| GPIO 14 | Digital Output | Relay IN | GPIO |
| GPIO 23 | OneWire Data | DS18B20 Data (+ 4.7kΩ pullup) | GPIO |
| GPIO 13 | PWM Output | Servo Signal | PWM |
| 3.3V | Power | pH Sensor VCC, DS18B20 VCC | Power |
| 5V | Power | Relay VCC, Servo VCC | Power |
| GND | Ground | All GND | Ground |

### Wiring Diagram

```
┌─────────────────────────────────────────────────────────────┐
│                         ESP32                               │
├─────────────────────────────────────────────────────────────┤
│                                                             │
│  GPIO 34 ─────────────► pH Sensor (Signal/Analog Out)      │
│  3.3V ────────────────► pH Sensor (VCC)                    │
│  GND ─────────────────► pH Sensor (GND)                    │
│                                                             │
│  GPIO 23 ─────┬───────► DS18B20 (Data/Yellow)              │
│               │                                             │
│               └── 4.7kΩ ──┬─► 3.3V                         │
│  3.3V ────────────────────┼─► DS18B20 (VCC/Red)            │
│  GND ─────────────────────┴─► DS18B20 (GND/Black)          │
│                                                             │
│  GPIO 14 ─────────────► Relay Module (IN)                  │
│  5V ──────────────────► Relay Module (VCC)                 │
│  GND ─────────────────► Relay Module (GND)                 │
│                                                             │
│  GPIO 13 ─────────────► Servo Motor (Signal/Orange)        │
│  5V ──────────────────► Servo Motor (VCC/Red)              │
│  GND ─────────────────► Servo Motor (GND/Brown)            │
│                                                             │
└─────────────────────────────────────────────────────────────┘

┌─────────────────────────────────────────────────────────────┐
│                    Relay Module                             │
├─────────────────────────────────────────────────────────────┤
│  COM ──────────────────► Power Supply (+)                   │
│  NO (Normally Open) ───► Water Pump (+)                     │
│  Water Pump (-) ───────► Power Supply (-)                   │
└─────────────────────────────────────────────────────────────┘
```

### Important Notes

⚠️ **Relay Active Low**: 
- `HIGH` (3.3V) = Relay OFF
- `LOW` (0V) = Relay ON
- Default state: HIGH (OFF)

⚠️ **DS18B20 Pullup**: 
- Wajib pasang resistor 4.7kΩ antara Data dan VCC
- Tanpa pullup, sensor tidak terdeteksi

⚠️ **Servo Power**:
- Gunakan power supply eksternal 5V jika servo banyak gerak
- ESP32 USB power (500mA) mungkin tidak cukup

## 📚 Library Dependencies

Install library berikut melalui Arduino Library Manager:

```cpp
// WiFi & HTTP (Built-in ESP32)
#include <WiFi.h>
#include <HTTPClient.h>

// Temperature Sensor
#include <OneWire.h>              // by Paul Stoffregen
#include <DallasTemperature.h>    // by Miles Burton

// Servo Motor
#include <ESP32Servo.h>           // by Kevin Harrington
```

### Installation via Arduino IDE

1. **WiFi & HTTPClient**: ✅ Built-in (tidak perlu install)

2. **OneWire Library**:
   ```
   Sketch → Include Library → Manage Libraries
   Search: "OneWire"
   Install: OneWire by Paul Stoffregen
   ```

3. **DallasTemperature Library**:
   ```
   Search: "DallasTemperature"
   Install: DallasTemperature by Miles Burton
   ```

4. **ESP32Servo Library**:
   ```
   Search: "ESP32Servo"
   Install: ESP32Servo by Kevin Harrington
   ```

### Versi yang Direkomendasikan

| Library | Versi | Link |
|---------|-------|------|
| OneWire | 2.3.7+ | [GitHub](https://github.com/PaulStoffregen/OneWire) |
| DallasTemperature | 3.9.0+ | [GitHub](https://github.com/milesburton/Arduino-Temperature-Control-Library) |
| ESP32Servo | 0.13.0+ | [GitHub](https://github.com/madhephaestus/ESP32Servo) |

## 🚀 Installation

### 1. Setup Arduino IDE

```bash
# Install Arduino IDE 2.x
# Download dari: https://www.arduino.cc/en/software

# Tambah ESP32 Board Manager URL:
# File → Preferences → Additional Board Manager URLs:
https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json

# Install ESP32 Boards:
# Tools → Board → Boards Manager
# Search: "esp32"
# Install: "esp32 by Espressif Systems"
```

### 2. Clone Repository

```bash
git clone https://github.com/yourusername/guppy-esp32-firmware.git
cd guppy-esp32-firmware
```

### 3. Open Sketch

```bash
# Buka file .ino di Arduino IDE
# Atau gunakan PlatformIO jika lebih familiar
```

### 4. Install Libraries

Install semua library yang disebutkan di [Library Dependencies](#-library-dependencies)

### 5. Select Board & Port

```
Tools → Board → ESP32 Arduino → ESP32 Dev Module
Tools → Port → COM3 (sesuaikan dengan port ESP32 Anda)
```

### 6. Upload Firmware

```
Sketch → Upload
atau tekan Ctrl+U
```

## ⚙ Configuration

### WiFi Configuration

Edit kredensial WiFi di bagian atas kode:

```cpp
// ==================== WIFI CONFIGURATION ====================
const char* ssid = "YOUR_WIFI_SSID";          // Ganti dengan SSID WiFi
const char* password = "YOUR_WIFI_PASSWORD";   // Ganti dengan password WiFi
```

### Server Configuration

Update IP address dan port server Flask:

```cpp
const char* serverUrl = "http://YOUR_SERVER_IP:5000/api/submit";
const char* feedConfigUrl = "http://YOUR_SERVER_IP:5000/api/feed_config";
```

**Cara Cek IP Server:**
```bash
# Windows (Command Prompt)
ipconfig

# Linux/Mac (Terminal)
ifconfig
# atau
ip addr show
```

**Contoh:**
```cpp
// Jika IP server: 192.168.1.100
const char* serverUrl = "http://192.168.1.100:5000/api/submit";
const char* feedConfigUrl = "http://192.168.1.100:5000/api/feed_config";
```

### pH Sensor Calibration

Kalibrasi sensor pH untuk akurasi optimal:

```cpp
// ==================== SENSOR CONFIGURATION ====================
const float VOLTAGE_REF = 3.3;
const int ADC_RESOLUTION = 4095;
const float PH_SLOPE = -5.88;        // ← Sesuaikan hasil kalibrasi
const float PH_INTERCEPT = 21.64;    // ← Sesuaikan hasil kalibrasi
```

**Cara Kalibrasi:**

1. **Persiapan Buffer Solution**:
   - pH 4.0 (Asam)
   - pH 7.0 (Netral)
   - pH 10.0 (Basa)

2. **Kalibrasi 2-Point** (Minimal):
   ```
   a. Celupkan probe di buffer pH 7.0
   b. Tunggu stabilisasi (2-3 menit)
   c. Catat voltage dari Serial Monitor
   d. Ulangi dengan buffer pH 4.0
   e. Hitung slope dan intercept:
   
   Rumus: pH = SLOPE × Voltage + INTERCEPT
   
   Slope = (pH2 - pH1) / (V2 - V1)
   Intercept = pH1 - (Slope × V1)
   ```

3. **Update Konstanta**:
   ```cpp
   const float PH_SLOPE = -5.88;      // Hasil perhitungan
   const float PH_INTERCEPT = 21.64;  // Hasil perhitungan
   ```

### pH & Temperature Thresholds

Sesuaikan threshold sesuai jenis ikan:

```cpp
// ==================== pH THRESHOLDS ====================
const float PH_IDEAL_MIN = 6.5;      // pH minimum ideal
const float PH_IDEAL_MAX = 7.5;      // pH maksimum ideal
const float PH_ABNORMAL_MIN = 5.5;   // pH terlalu asam (treatment ON)
const float PH_ABNORMAL_MAX = 8.5;   // pH terlalu basa (treatment ON)

// ==================== TEMPERATURE THRESHOLDS ====================
const float TEMP_MIN = 24.0;         // Suhu minimum ideal (°C)
const float TEMP_MAX = 28.0;         // Suhu maksimum ideal (°C)
```

**Referensi untuk Ikan Guppy:**
| Parameter | Range Ideal | Range Aman |
|-----------|-------------|------------|
| pH | 6.5 - 7.5 | 6.0 - 8.0 |
| Suhu | 24°C - 28°C | 22°C - 30°C |

### Treatment Timing

Sesuaikan durasi treatment jika diperlukan:

```cpp
// ==================== AUTO TREATMENT CONFIGURATION ====================
const unsigned long PUMP_ON_TIME = 2000;       // 2 detik (2000ms)
const unsigned long PUMP_WAIT_TIME = 10000;    // 10 detik (10000ms)
const unsigned long TREATMENT_TIMEOUT = 300000; // 5 menit (300000ms)
const int MAX_CYCLES_WARNING = 20;             // Warning setelah 20 cycles
```

### Servo Timing (180° Mode)

Sesuaikan kecepatan gerak servo:

```cpp
// ==================== AUTO FEEDING CONFIGURATION - SERVO 180° ====================
const int SERVO_POS_START = 0;                // Posisi awal: 0°
const int SERVO_POS_END = 180;                // Posisi akhir: 180°
const unsigned long SERVO_MOVE_TIME = 1500;   // Waktu ke 180°: 1.5 detik
const unsigned long SERVO_RETURN_TIME = 1500; // Waktu kembali 0°: 1.5 detik
```

**Tips Tuning Servo:**
- Servo lambat: Increase `SERVO_MOVE_TIME` dan `SERVO_RETURN_TIME`
- Servo cepat: Decrease waktu (minimal 500ms untuk stabilitas)
- Servo tidak sampai posisi: Check power supply dan mekanik

## 🧠 System Logic

### pH Treatment State Machine

```
┌─────────────────────────────────────────────────────────────┐
│                    TREATMENT LOGIC                          │
└─────────────────────────────────────────────────────────────┘

    READ pH
       ├─► pH IDEAL (6.5-7.5)
       │   └─► STATE: IDLE
       │       └─► Pump: OFF
       │           └─► Treatment: INACTIVE
       │
       ├─► pH MEMBAIK (5.5-6.5 atau 7.5-8.5)
       │   ├─► Jika IDLE → Tetap IDLE
       │   └─► Jika TREATMENT AKTIF → Lanjut cycle
       │
       └─► pH ABNORMAL (<5.5 atau >8.5)
           └─► START TREATMENT
               ├─► STATE: PUMP_ON
               │   ├─► Pump ON selama 2 detik
               │   └─► Increment cycle counter
               │
               ├─► STATE: PUMP_WAIT
               │   ├─► Pump OFF selama 10 detik
               │   ├─► Read pH lagi
               │   └─► Decide: Lanjut cycle atau selesai?
               │
               └─► LOOP until pH IDEAL or TIMEOUT (5 menit)
```

### Treatment Flow Detail

```cpp
// Pseudocode Treatment Logic
if (pH >= 6.5 && pH <= 7.5) {
    // CASE 1: pH IDEAL
    Stop Treatment
    Pump OFF
    Reset Cycles
    
} else if (pH >= 5.5 && pH <= 8.5 && !treatmentActive) {
    // CASE 2: pH tidak ideal tapi tidak abnormal, belum ada treatment
    Do Nothing (Monitor only)
    
} else if (pH < 5.5 || pH > 8.5) {
    // CASE 3: pH ABNORMAL
    
    if (!treatmentActive) {
        Start Treatment
        Cycle = 1
        State = PUMP_ON
    }
    
    if (State == PUMP_ON) {
        Pump ON
        Wait 2 seconds
        State = PUMP_WAIT
    }
    
    if (State == PUMP_WAIT) {
        Pump OFF
        Wait 10 seconds
        Read pH again
        
        if (pH still ABNORMAL or pH MEMBAIK) {
            Cycle++
            State = PUMP_ON  // Repeat
        }
    }
}
```

### Feeding State Machine

```
┌─────────────────────────────────────────────────────────────┐
│                     FEEDING LOGIC                           │
└─────────────────────────────────────────────────────────────┘

    CHECK Feed Enabled
       ├─► Disabled
       │   └─► STATE: FEED_IDLE
       │       └─► Servo: 0°
       │
       └─► Enabled
           ├─► Toggle baru ON → Feed SEGERA
           ├─► First time → Feed LANGSUNG
           └─► Interval tercapai → Feed TERJADWAL
               │
               ├─► STATE: FEED_MOVING_TO_180
               │   ├─► Servo: 0° → 180°
               │   ├─► Waktu: 1.5 detik
               │   └─► Wait until position reached
               │
               ├─► STATE: FEED_MOVING_TO_0
               │   ├─► Servo: 180° → 0°
               │   ├─► Waktu: 1.5 detik
               │   └─► Wait until position reached
               │
               └─► STATE: FEED_IDLE
                   ├─► Increment total_feedings
                   ├─► Update last_feed_time
                   └─► Wait for next interval
```

### Feeding Triggers

```cpp
// Pseudocode Feeding Triggers
if (feedEnabled) {
    if (justToggled) {
        // Toggle baru dinyalakan
        Feed NOW
        
    } else if (lastFeedTime == 0) {
        // Belum pernah feeding (first time)
        Feed NOW
        
    } else if (currentTime - lastFeedTime >= interval) {
        // Interval sudah tercapai
        Feed NOW
    }
}
```

## 📺 Serial Monitor Output

### Startup Messages

```
╔════════════════════════════════════════════════════════════╗
║                                                            ║
║        SISTEM MONITORING & KONTROL AKUARIUM IKAN           ║
║                     ESP32 Based System                     ║
║                                                            ║
╚════════════════════════════════════════════════════════════╝

  Fitur Sistem:
  ✓ Monitoring pH & Suhu Real-time
  ✓ Auto Treatment (pH Abnormal)
  ✓ Auto Feeding (Servo 180°)
  ✓ Data Logging ke Server

┌────────────────────────────────────────┐
│  📡 Menghubungkan ke WiFi...           │
└────────────────────────────────────────┘
..........

╔════════════════════════════════════════╗
║  ✓ WiFi Connected                      ║
╚════════════════════════════════════════╝
   IP Address: 192.168.1.50
   Signal: -45 dBm

┌────────────────────────────────────────────────────────┐
│           PARAMETER IDEAL UNTUK IKAN                   │
├────────────────────────────────────────────────────────┤
│  pH Ideal        : 6.5 - 7.5                          │
│  pH Abnormal     : < 5.5 atau > 8.5                   │
│  Suhu Ideal      : 24.0°C - 28.0°C                    │
└────────────────────────────────────────────────────────┘

🚀 Sistem siap beroperasi!
🔧 Relay Mode: ACTIVE LOW (LOW=ON, HIGH=OFF)
🔄 Servo Mode: 180° (0° → 180° → 0°)
```

### Normal Operation

```
pH:7.12 [NORMAL] | T:26.3°C [NORMAL] | ✓ OK
pH:7.08 [NORMAL] | T:26.4°C [NORMAL] | ✓ OK
pH:7.15 [NORMAL] | T:26.2°C [NORMAL] | ✓ OK
```

### pH Treatment Active

```
╔════════════════════════════════════════════════════╗
║  ⚠️⚠️⚠️ ALERT: pH ABNORMAL ⚠️⚠️⚠️              ║
║  pH: 5.2 (Target: 6.5-7.5)                        ║
║  🚀 Mulai Auto Treatment - Cycle #1               ║
╚════════════════════════════════════════════════════╝

pH:5.20 [ASAM EKSTRIM] | T:26.5°C [NORMAL] | Treatment:ON Cycle:1 PUMP:ON | ✓ OK

┌─────────────────────────────────────────┐
│ 🟢 Cycle #1 selesai - Pompa OFF        │
│ 📊 pH saat ini: 5.20                   │
│ ⏳ Tunggu 10 detik untuk evaluasi...   │
└─────────────────────────────────────────┘

pH:5.35 [ASAM EKSTRIM] | T:26.5°C [NORMAL] | Treatment:ON Cycle:1 PUMP:OFF | ✓ OK

┌─────────────────────────────────────────┐
│ 🔴 pH masih ABNORMAL: 5.35             │
│ 🔄 Lanjut Cycle #2 - Pompa ON          │
└─────────────────────────────────────────┘

pH:5.78 [ASAM] | T:26.5°C [NORMAL] | Treatment:ON Cycle:3 PUMP:ON | ✓ OK

┌─────────────────────────────────────────┐
│ 🟡 pH MEMBAIK: 6.42                    │
│ 🎯 Target: 6.5-7.5                     │
│ 🔄 Lanjut Cycle #5 - Pompa ON          │
└─────────────────────────────────────────┘

╔════════════════════════════════════════════════════╗
║  ✅✅✅ TREATMENT SELESAI - pH IDEAL ✅✅✅      ║
║  pH: 6.85 (Target: 6.5-7.5)                       ║
║  Cycles: 8 | Durasi: 96 detik                     ║
╚════════════════════════════════════════════════════╝
```

### Auto Feeding Active

```
╔═════════════════════════════════════════╗
║ 🐟 AUTO FEEDING (Interval Tercapai)    ║
║ Servo berputar 0° → 180°...            ║
╚═════════════════════════════════════════╝
   🔄 Bergerak ke 180° (waktu: 1.5 detik)
   Interval: 60 menit

pH:7.12 [NORMAL] | T:26.3°C [NORMAL] | Feed:ON SERVO:→180° | ✓ OK

┌─────────────────────────────────────────┐
│ ✓ Servo mencapai 180°                  │
│ 🔄 Kembali ke 0° (waktu: 1.5 detik)    │
└─────────────────────────────────────────┘

pH:7.10 [NORMAL] | T:26.4°C [NORMAL] | Feed:ON SERVO:→0° | ✓ OK

┌─────────────────────────────────────────┐
│ ✓ Servo kembali ke 0°                  │
│ 🐟 FEEDING SELESAI                     │
│ Total pemberian pakan: 5               │
│ Timestamp: 1234567890 ms               │
│ Berikutnya: 60 menit lagi              │
└─────────────────────────────────────────┘
```

### Error Messages

```
⚠ Error: Sensor suhu tidak terdeteksi!
pH:7.12 [NORMAL] | T:-127.0°C [ERROR] | ✗ FAIL

╔════════════════════════════════════════╗
║  ✗ WiFi Connection Failed              ║
╚════════════════════════════════════════╝

pH:7.12 [NORMAL] | T:26.3°C [NORMAL] | WiFi OFF
```

## 🔧 Troubleshooting

### 1. ESP32 Tidak Terdeteksi

**Gejala:**
```
Port COM tidak muncul di Arduino IDE
```

**Solusi:**
1. Install driver CP2102 atau CH340:
   - [CP2102 Driver](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers)
   - [CH340 Driver](http://www.wch.cn/downloads/CH341SER_ZIP.html)
2. Coba port USB lain
3. Periksa kabel USB (gunakan kabel data, bukan charging only)
4. Tekan tombol BOOT saat upload

### 2. WiFi Tidak Connect

**Gejala:**
```
╔════════════════════════════════════════╗
║  ✗ WiFi Connection Failed              ║
╚════════════════════════════════════════╝
```

**Solusi:**
1. **Check SSID & Password**:
   ```cpp
   const char* ssid = "YOUR_WIFI";     // ← CASE SENSITIVE!
   const char* password = "12345678";   // ← Min 8 karakter
   ```

2. **Check WiFi Band**:
   - ESP32 hanya support 2.4GHz
   - Tidak support 5GHz WiFi

3. **Signal Strength**:
   - Dekatkan ESP32 ke router
   - RSSI < -80 dBm → terlalu jauh

4. **Router Settings**:
   - Aktifkan 2.4GHz band
   - Disable MAC filtering sementara
   - Check channel WiFi (gunakan 1, 6, atau 11)

### 3. Data Tidak Masuk ke Server

**Gejala:**
```
pH:7.12 [NORMAL] | T:26.3°C [NORMAL] | ✗ FAIL
```

**Solusi:**
1. **Check Server URL**:
   ```cpp
   // Pastikan format benar:
   const char* serverUrl = "http://192.168.1.100:5000/api/submit";
   //                      ^^^^^^ http BUKAN https
   //                             ^^^ IP server di network yang sama
   //                                         ^^^^ Port 5000
   ```

2. **Ping Server**:
   ```bash
   # Dari komputer yang sama dengan ESP32
   ping 192.168.1.100
   ```

3. **Check Server Running**:
   ```bash
   # Pastikan Flask server berjalan
   python app.py
   ```

4. **Check Firewall**:
   ```bash
   # Windows: Allow port 5000
   # Linux: sudo ufw allow 5000
   ```

5. **Same Network**:
   - ESP32 dan server harus di WiFi/LAN yang sama
   - Check IP dengan `ipconfig` (Windows) atau `ifconfig` (Linux)

### 4. pH Sensor Tidak Akurat

**Gejala:**
```
pH selalu 0.00 atau 14.00
pH berfluktuasi ekstrem (6.5 → 9.2 → 5.1)
```

**Solusi:**
1. **Check Connection**:
   - VCC → 3.3V (BUKAN 5V untuk analog sensor)
   - Signal → GPIO 34
   - GND → GND

2. **Kalibrasi Ulang**:
   ```cpp
   // Serial Monitor akan menampilkan:
   // ADC: 2048, Voltage: 1.650, pH: 7.12
   
   // Celupkan di buffer pH 7.0 → catat voltage
   // Celupkan di buffer pH 4.0 → catat voltage
   // Hitung slope dan intercept baru
   ```

3. **Probe Maintenance**:
   - Bersihkan dengan air distilasi
   - Simpan di KCl solution (jangan kering)
   - Ganti probe jika >1 tahun

4. **Check Analog Read**:
   ```cpp
   // Tambahkan debug:
   Serial.print("ADC Raw: ");
   Serial.println(analogRead(PH_PIN));
   ```

### 5. Sensor Suhu ERROR (-127.0°C)

**Gejala:**
```
T:-127.0°C [ERROR]
⚠ Error: Sensor suhu tidak terdeteksi!
```

**Solusi:**
1. **Check Wiring**:
   ```
   DS18B20 Data (Yellow) → GPIO 23
   DS18B20 VCC (Red)     → 3.3V
   DS18B20 GND (Black)   → GND
   ```

2. **Pullup Resistor**:
   ```
   ⚠️ WAJIB: Pasang 4.7kΩ antara Data dan VCC
   
   Data Pin ──┬──── GPIO 23
              │
              └──[4.7kΩ]──── 3.3V
   ```

3. **Test Sensor**:
   ```cpp
   // Di setup(), tambahkan:
   tempSensor.begin();
   Serial.print("Found ");
   Serial.print(tempSensor.getDeviceCount());
   Serial.println(" devices");
   
   // Output normal: "Found 1 devices"
   // Output error: "Found 0 devices"
   ```

4. **Check Sensor**:
   - Gunakan multimeter test continuity
   - Sensor rusak jika short circuit
   - Ganti sensor jika masih error

### 6. Relay Tidak Menyala

**Gejala:**
```
Treatment:ON Cycle:3 PUMP:ON
tapi pompa tidak jalan
```

**Solusi:**
1. **Check Relay Type**:
   ```cpp
   // Kebanyakan relay module = ACTIVE LOW
   digitalWrite(RELAY_PIN, LOW);   // ON
   digitalWrite(RELAY_PIN, HIGH);  // OFF
   
   // Jika punya ACTIVE HIGH relay, ganti:
   void turnPumpON() {
     digitalWrite(RELAY_PIN, HIGH);  // ON
   }
   void turnPumpOFF() {
     digitalWrite(RELAY_PIN, LOW);   // OFF
   }
   ```

2. **Check Connection**:
   ```
   ESP32 GPIO 14 → Relay IN
   ESP32 5V      → Relay VCC
   ESP32 GND     → Relay GND
   ```

3. **Test Relay Manual**:
   ```cpp
   void loop() {
     digitalWrite(RELAY_PIN, LOW);   // ON
     delay(2000);
     digitalWrite(RELAY_PIN, HIGH);  // OFF
     delay(2000);
   }
   // Harus dengar "klik" dari relay
   ```

4. **Check Power**:
   - Relay butuh 5V (BUKAN 3.3V)
   - Check LED di relay module (harus nyala)
   - Gunakan power supply eksternal jika perlu

5. **Check Pump**:
   - Test pompa langsung ke power supply
   - Pastikan pompa tidak rusak
   - Check kabel pompa

### 7. Servo Tidak Bergerak

**Gejala:**
```
Feed:ON SERVO:→180°
tapi servo tidak berputar
```

**Solusi:**
1. **Check Connection**:
   ```
   Servo Signal (Orange) → GPIO 13
   Servo VCC (Red)       → 5V
   Servo GND (Brown)     → GND
   ```

2. **Check Power Supply**:
   ```
   ⚠️ Servo butuh current tinggi (≥1A)
   - USB power mungkin tidak cukup
   - Gunakan power supply eksternal 5V 2A
   ```

3. **Test Servo Manual**:
   ```cpp
   void setup() {
     feedServo.attach(SERVO_PIN);
     feedServo.write(0);
     delay(2000);
     feedServo.write(90);
     delay(2000);
     feedServo.write(180);
     delay(2000);
   }
   ```

4. **Check Servo Type**:
   ```cpp
   // SG90 = 180° servo (0-180)
   // MG995 = 180° servo (0-180)
   // Continuous rotation servo = tidak cocok
   ```

5. **Mechanical Check**:
   - Lepas beban dari servo
   - Test tanpa mekanik apapun
   - Jika bergerak, beban terlalu berat

### 8. Feeding Tidak Sesuai Interval

**Gejala:**
```
Set interval 60 menit tapi feeding setiap 30 menit
atau
Feeding tidak jalan sama sekali
```

**Solusi:**
1. **Check Server Config**:
   ```bash
   # Buka browser:
   http://YOUR_SERVER_IP:5000/api/feed_config
   
   # Harus return:
   {"enabled": true, "interval_minutes": 60}
   ```

2. **Check ESP32 Loading Config**:
   ```cpp
   // Serial Monitor akan menampilkan saat load config
   // Jika tidak ada, server tidak response
   ```

3. **Manual Test**:
   ```cpp
   // Di loop(), tambahkan debug:
   Serial.print("Feed Enabled: ");
   Serial.println(feedEnabled);
   Serial.print("Interval (ms): ");
   Serial.println(feedIntervalMs);
   Serial.print("Last Feed: ");
   Serial.println(lastFeedTime);
   Serial.print("Time Now: ");
   Serial.println(millis());
   ```

4. **Server Log**:
   ```bash
   # Pastikan GET request berhasil:
   # [FEED CONFIG UPDATED]
   #   - enabled: true
   #   - interval_minutes: 60
   ```

## 📡 API Communication

### Data Flow

```
┌──────────────────────────────────────────────────────────┐
│                    ESP32 → Server                        │
└──────────────────────────────────────────────────────────┘

ESP32 (Client)                         Server (Flask)
      │                                      │
      ├─ POST /api/submit ──────────────────►│
      │  (Sensor data)                       │
      │                                      ├─ Save to JSON
      │                                      │
      │◄──────────────────── 200 OK ────────┤
      │  {"success": true}                   │
      │                                      │
      ├─ GET /api/feed_config ──────────────►│
      │                                      │
      │                                      ├─ Load config
      │◄──────────── 200 OK ─────────────────┤
      │  {"enabled":true,"interval":60}      │
      │                                      │
      └─ Loop every 2s/5s                    │
```

### JSON Payload Format

**POST /api/submit** (ESP32 → Server):
```json
{
  "adc_value": 2048,
  "voltage": 1.650,
  "ph_value": 7.12,
  "ph_status": "NORMAL",
  "temperature": 26.5,
  "temp_status": "NORMAL",
  "treatment_active": false,
  "pump_running": false,
  "treatment_cycles": 0,
  "feed_enabled": true,
  "total_feedings": 5,
  "last_feed_time": 1234567890
}
```

**GET /api/feed_config** (Server → ESP32):
```json
{
  "enabled": true,
  "interval_minutes": 60
}
```

### Error Handling

```cpp
// ESP32 akan retry jika:
// - WiFi disconnect → Reconnect otomatis
// - HTTP timeout (3 detik) → Skip, coba lagi next cycle
// - HTTP error (4xx, 5xx) → Log error, lanjut operasi
```

## 📞 Support


- **Email**: malikhakim030505@gmail.com

---

<div align="center">



⭐ Star this project if you find it useful!

[Dashboard](https://github.com/yourusername/guppy-monitoring-dashboard) 
</div>
