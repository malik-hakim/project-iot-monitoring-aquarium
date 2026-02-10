#include <WiFi.h>
#include <HTTPClient.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <ESP32Servo.h>

// ==================== PIN CONFIGURATION ====================
#define PH_PIN 34              // Pin analog untuk sensor pH
#define RELAY_PIN 14           // Pin untuk relay pompa treatment
#define ONE_WIRE_BUS 23         // GPIO4 untuk DS18B20
#define SERVO_PIN 13           // Pin untuk servo motor pakan

// ==================== WIFI CONFIGURATION ====================
const char* ssid = "mm";
const char* password = "11111112";
const char* serverUrl = "http://10.91.254.64:5000/api/submit";
const char* feedConfigUrl = "http://10.91.254.64:5000/api/feed_config";

// ==================== SENSOR CONFIGURATION ====================
const float VOLTAGE_REF = 3.3;
const int ADC_RESOLUTION = 4095;
const float PH_SLOPE = -5.88;
const float PH_INTERCEPT = 21.64;
const int NUM_SAMPLES = 10;

// ==================== pH THRESHOLDS ====================
const float PH_IDEAL_MIN = 6.5;
const float PH_IDEAL_MAX = 7.5;
const float PH_ABNORMAL_MIN = 5.5;
const float PH_ABNORMAL_MAX = 8.5;

// ==================== TEMPERATURE THRESHOLDS ====================
const float TEMP_MIN = 24.0;
const float TEMP_MAX = 28.0;

// ==================== AUTO TREATMENT CONFIGURATION ====================
const unsigned long PUMP_ON_TIME = 2000;      // Pompa ON: 2 detik
const unsigned long PUMP_WAIT_TIME = 10000;   // Pompa OFF: 10 detik
const unsigned long TREATMENT_TIMEOUT = 300000; // Timeout: 5 menit
const int MAX_CYCLES_WARNING = 20;

// ==================== AUTO FEEDING CONFIGURATION - SERVO 180° ====================
const int SERVO_POS_START = 0;       // Posisi awal: 0 derajat
const int SERVO_POS_END = 180;       // Posisi akhir: 180 derajat
const unsigned long SERVO_MOVE_TIME = 1500;   // Waktu bergerak ke 180°: 1.5 detik
const unsigned long SERVO_RETURN_TIME = 1500; // Waktu kembali ke 0°: 1.5 detik

// ==================== DATA SENDING CONFIGURATION ====================
const unsigned long SEND_INTERVAL = 2000;
const unsigned long CONFIG_CHECK_INTERVAL = 5000;

// ==================== TREATMENT STATE MACHINE ====================
enum TreatmentState {
  IDLE,           // Tidak ada treatment
  PUMP_ON,        // Pompa sedang menyala (2 detik)
  PUMP_WAIT       // Pompa mati, tunggu evaluasi (10 detik)
};

// ==================== FEEDING STATE MACHINE ====================
enum FeedingState {
  FEED_IDLE,           // Tidak ada feeding
  FEED_MOVING_TO_180,  // Servo bergerak ke 180°
  FEED_MOVING_TO_0     // Servo kembali ke 0°
};

// ==================== SENSOR OBJECTS ====================
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature tempSensor(&oneWire);
Servo feedServo;

// ==================== GLOBAL VARIABLES ====================
float Voltage, pHValue, temperature;
unsigned long lastSendTime = 0;
unsigned long lastConfigCheck = 0;

// Treatment state variables
TreatmentState treatmentState = IDLE;
bool treatmentActive = false;
bool pumpRunning = false;
unsigned long pumpStartTime = 0;
unsigned long waitStartTime = 0;
unsigned long treatmentStartTime = 0;
int treatmentCycles = 0;

// Auto feeding state variables
bool feedEnabled = false;
bool prevFeedEnabled = false;
bool feedJustEnabled = false;
unsigned long feedIntervalMs = 3600000;
unsigned long lastFeedTime = 0;
FeedingState feedingState = FEED_IDLE;
unsigned long servoMoveStartTime = 0;
int totalFeedings = 0;

//============================================================================
// FUNCTION DECLARATIONS
//============================================================================
void printStartupHeader();
void connectWiFi();
void printIdealParameters();
void loadFeedConfig();
float readPHSensor();
float readTemperatureSensor();
String determinePHStatus(float ph);
String determineTemperatureStatus(float temp);
bool isPHAbnormal(float ph);
void turnPumpON();
void turnPumpOFF();
void handleAutoTreatment(bool phAbnormal, float currentPh);
void handleAutoFeeding();
void displaySerialData(float ph, String phStatus, float temp, String tempStatus);
bool sendDataToServer(int adcValue, float voltage, float ph, String phStatus, 
                     float temp, String tempStatus, bool treatActive, 
                     bool pumpActive, int cycles, bool feedActive, int totalFeeds,
                     unsigned long lastFeed);

//============================================================================
// SETUP FUNCTION
//============================================================================
void setup() {
  Serial.begin(115200);
  delay(1000);
  
  // Inisialisasi pin
  pinMode(PH_PIN, INPUT);
  pinMode(RELAY_PIN, OUTPUT);
  
  // ✅ RELAY ACTIVE LOW: HIGH = OFF
  digitalWrite(RELAY_PIN, HIGH);  // Relay OFF di awal
  
  // Inisialisasi servo 180 derajat
  feedServo.attach(SERVO_PIN);
  feedServo.write(SERVO_POS_START);  // Set ke posisi 0 derajat
  delay(500);  // Tunggu servo mencapai posisi
  
  // Inisialisasi sensor suhu
  tempSensor.begin();
  
  printStartupHeader();
  connectWiFi();
  printIdealParameters();
  
  // Load konfigurasi pakan dari server
  loadFeedConfig();
  
  delay(1000);
  Serial.println("\n🚀 Sistem siap beroperasi!");
  Serial.println("🔧 Relay Mode: ACTIVE LOW (LOW=ON, HIGH=OFF)");
  Serial.println("🔄 Servo Mode: 180° (0° → 180° → 0°)\n");
}

//============================================================================
// MAIN LOOP
//============================================================================
void loop() {
  unsigned long currentTime = millis();
  
  // 1. Baca sensor pH
  pHValue = readPHSensor();
  
  // 2. Baca sensor suhu
  temperature = readTemperatureSensor();
  
  // 3. Tentukan status
  String phStatus = determinePHStatus(pHValue);
  String tempStatus = determineTemperatureStatus(temperature);
  bool phAbnormal = isPHAbnormal(pHValue);
  
  // 4. Logika Auto Treatment
  handleAutoTreatment(phAbnormal, pHValue);
  
  // 5. Logika Auto Feeding
  handleAutoFeeding();
  
  // 6. Tampilkan data di Serial Monitor
  displaySerialData(pHValue, phStatus, temperature, tempStatus);
  
  // 7. Kirim data ke server
  if (currentTime - lastSendTime >= SEND_INTERVAL) {
    if (WiFi.status() == WL_CONNECTED) {
      int adcValue = analogRead(PH_PIN);
      bool success = sendDataToServer(adcValue, Voltage, pHValue, phStatus, 
                                      temperature, tempStatus, 
                                      treatmentActive, pumpRunning, treatmentCycles,
                                      feedEnabled, totalFeedings, lastFeedTime);
      Serial.print(success ? " | ✓ OK" : " | ✗ FAIL");
    } else {
      Serial.print(" | WiFi OFF");
    }
    lastSendTime = currentTime;
  }
  
  // 8. Cek update konfigurasi pakan dari server
  if (currentTime - lastConfigCheck >= CONFIG_CHECK_INTERVAL) {
    loadFeedConfig();
    lastConfigCheck = currentTime;
  }
  
  Serial.println();
  delay(500);
}

//============================================================================
// RELAY CONTROL FUNCTIONS - ACTIVE LOW
//============================================================================
void turnPumpON() {
  // ✅ ACTIVE LOW: LOW = ON
  digitalWrite(RELAY_PIN, LOW);
  pumpRunning = true;
  Serial.print(" [🔴 POMPA:ON]");
}

void turnPumpOFF() {
  // ✅ ACTIVE LOW: HIGH = OFF
  digitalWrite(RELAY_PIN, HIGH);
  pumpRunning = false;
  Serial.print(" [🟢 POMPA:OFF]");
}

//============================================================================
// AUTO TREATMENT FUNCTION - SIMPLIFIED & FIXED
//============================================================================
void handleAutoTreatment(bool phAbnormal, float currentPh) {
  unsigned long currentTime = millis();
  bool phIdeal = (currentPh >= PH_IDEAL_MIN && currentPh <= PH_IDEAL_MAX);
  
  // ===== CASE 1: pH IDEAL → MATIKAN SEMUA =====
  if (phIdeal) {
    if (treatmentState != IDLE) {
      turnPumpOFF();
      
      int totalCycles = treatmentCycles;
      unsigned long duration = (currentTime - treatmentStartTime) / 1000;
      
      // Reset state
      treatmentState = IDLE;
      treatmentActive = false;
      treatmentCycles = 0;
      
      Serial.println("\n╔════════════════════════════════════════════════════╗");
      Serial.println("║  ✅✅✅ TREATMENT SELESAI - pH IDEAL ✅✅✅      ║");
      Serial.printf("║  pH: %.2f (Target: %.1f-%.1f)                   ║\n", 
                    currentPh, PH_IDEAL_MIN, PH_IDEAL_MAX);
      Serial.printf("║  Cycles: %d | Durasi: %lu detik                 ║\n", 
                    totalCycles, duration);
      Serial.println("╚════════════════════════════════════════════════════╝\n");
    } else {
      // Sudah idle, pastikan pompa OFF
      if (pumpRunning) {
        turnPumpOFF();
      }
    }
    return;
  }
  
  // ===== CASE 2: pH TIDAK IDEAL tapi tidak abnormal DAN tidak ada treatment =====
  if (!phAbnormal && treatmentState == IDLE) {
    if (pumpRunning) {
      turnPumpOFF();
    }
    return;
  }
  
  // ===== CASE 3: pH ABNORMAL & belum ada treatment → MULAI TREATMENT =====
  if (phAbnormal && treatmentState == IDLE) {
    treatmentState = PUMP_ON;
    treatmentActive = true;
    treatmentStartTime = currentTime;
    pumpStartTime = currentTime;
    treatmentCycles = 1;
    
    turnPumpON();
    
    Serial.println("\n╔════════════════════════════════════════════════════╗");
    Serial.println("║  ⚠️⚠️⚠️ ALERT: pH ABNORMAL ⚠️⚠️⚠️              ║");
    Serial.printf("║  pH: %.2f (Target: %.1f-%.1f)                   ║\n", 
                  currentPh, PH_IDEAL_MIN, PH_IDEAL_MAX);
    Serial.println("║  🚀 Mulai Auto Treatment - Cycle #1             ║");
    Serial.println("╚════════════════════════════════════════════════════╝\n");
    return;
  }
  
  // ===== CASE 4: CEK TIMEOUT =====
  if (treatmentState != IDLE && (currentTime - treatmentStartTime > TREATMENT_TIMEOUT)) {
    turnPumpOFF();
    
    int failedCycles = treatmentCycles;
    treatmentState = IDLE;
    treatmentActive = false;
    treatmentCycles = 0;
    
    Serial.println("\n╔════════════════════════════════════════════════════╗");
    Serial.println("║  ⏰ TIMEOUT: Treatment dihentikan (5 menit)       ║");
    Serial.printf("║  pH terakhir: %.2f | Cycles: %d                   ║\n", 
                  currentPh, failedCycles);
    Serial.println("║  ⚠️ MOHON CEK MANUAL KONDISI AKUARIUM!            ║");
    Serial.println("╚════════════════════════════════════════════════════╝\n");
    return;
  }
  
  // ===== CASE 5: TREATMENT SEDANG JALAN - State Machine =====
  switch (treatmentState) {
    
    case PUMP_ON:
      // Pompa sedang menyala, cek apakah sudah 2 detik
      if (currentTime - pumpStartTime >= PUMP_ON_TIME) {
        turnPumpOFF();
        treatmentState = PUMP_WAIT;
        waitStartTime = currentTime;
        
        Serial.println("\n┌─────────────────────────────────────────┐");
        Serial.printf("│ 🟢 Cycle #%d selesai - Pompa OFF       │\n", treatmentCycles);
        Serial.printf("│ 📊 pH saat ini: %.2f                   │\n", currentPh);
        Serial.println("│ ⏳ Tunggu 10 detik untuk evaluasi...   │");
        Serial.println("└─────────────────────────────────────────┘");
      }
      break;
      
    case PUMP_WAIT:
      // Pompa sedang mati, cek apakah sudah 10 detik
      if (currentTime - waitStartTime >= PUMP_WAIT_TIME) {
        
        if (phAbnormal) {
          // Masih abnormal, lanjut cycle berikutnya
          treatmentState = PUMP_ON;
          pumpStartTime = currentTime;
          treatmentCycles++;
          
          turnPumpON();
          
          Serial.println("\n┌─────────────────────────────────────────┐");
          Serial.printf("│ 🔴 pH masih ABNORMAL: %.2f             │\n", currentPh);
          Serial.printf("│ 🔄 Lanjut Cycle #%d - Pompa ON         │\n", treatmentCycles);
          Serial.println("└─────────────────────────────────────────┘");
          
        } else {
          // Tidak abnormal tapi belum ideal, tetap lanjut
          treatmentState = PUMP_ON;
          pumpStartTime = currentTime;
          treatmentCycles++;
          
          turnPumpON();
          
          Serial.println("\n┌─────────────────────────────────────────┐");
          Serial.printf("│ 🟡 pH MEMBAIK: %.2f                    │\n", currentPh);
          Serial.printf("│ 🎯 Target: %.1f-%.1f                   │\n", 
                       PH_IDEAL_MIN, PH_IDEAL_MAX);
          Serial.printf("│ 🔄 Lanjut Cycle #%d - Pompa ON         │\n", treatmentCycles);
          Serial.println("└─────────────────────────────────────────┘");
        }
        
        // Warning jika cycle terlalu banyak
        if (treatmentCycles >= MAX_CYCLES_WARNING && treatmentCycles % 5 == 0) {
          Serial.println("\n⚠️⚠️⚠️ WARNING ⚠️⚠️⚠️");
          Serial.printf("Cycle ke-%d | pH: %.2f | Durasi: %lu detik\n", 
                       treatmentCycles, currentPh, 
                       (currentTime - treatmentStartTime) / 1000);
        }
      }
      break;
      
    case IDLE:
    default:
      if (pumpRunning) {
        turnPumpOFF();
      }
      break;
  }
}

//============================================================================
// AUTO FEEDING FUNCTIONS - SERVO 180°
//============================================================================
void handleAutoFeeding() {
  if (!feedEnabled) {
    if (feedingState != FEED_IDLE) {
      feedServo.write(SERVO_POS_START);  // Kembali ke 0°
      feedingState = FEED_IDLE;
      Serial.println("\n🐟 Feeding dimatikan - Servo ke posisi 0°");
    }
    feedJustEnabled = false;
    lastFeedTime = 0;
    return;
  }
  
  unsigned long currentTime = millis();
  
  if (currentTime < lastFeedTime) {
    lastFeedTime = currentTime;
  }
  
  // ===== STATE MACHINE UNTUK SERVO 180° =====
  switch (feedingState) {
    
    case FEED_IDLE:
      {
        bool shouldFeed = false;
        
        if (feedJustEnabled) {
          shouldFeed = true;
          Serial.println("\n╔═════════════════════════════════════════╗");
          Serial.println("║ 🐟 AUTO FEEDING DIAKTIFKAN             ║");
          Serial.println("║ Servo berputar SEGERA (Toggle ON)...  ║");
          Serial.println("╚═════════════════════════════════════════╝");
        } else if (lastFeedTime == 0) {
          shouldFeed = true;
          Serial.println("\n╔═════════════════════════════════════════╗");
          Serial.println("║ 🐟 FEEDING PERTAMA KALI                ║");
          Serial.println("║ Servo berputar 0° → 180°...           ║");
          Serial.println("╚═════════════════════════════════════════╝");
        } else if (currentTime - lastFeedTime >= feedIntervalMs) {
          shouldFeed = true;
          Serial.println("\n╔═════════════════════════════════════════╗");
          Serial.println("║ 🐟 AUTO FEEDING (Interval Tercapai)    ║");
          Serial.println("║ Servo berputar 0° → 180°...           ║");
          Serial.println("╚═════════════════════════════════════════╝");
        }
        
        if (shouldFeed) {
          feedingState = FEED_MOVING_TO_180;
          servoMoveStartTime = currentTime;
          feedServo.write(SERVO_POS_END);  // Gerakkan ke 180°
          
          Serial.printf("   🔄 Bergerak ke %d° (waktu: %.1f detik)\n", 
                       SERVO_POS_END, SERVO_MOVE_TIME / 1000.0);
          Serial.printf("   Interval: %lu menit\n", feedIntervalMs / 60000);
        }
      }
      break;
      
    case FEED_MOVING_TO_180:
      // Cek apakah sudah mencapai waktu di posisi 180°
      if (currentTime - servoMoveStartTime >= SERVO_MOVE_TIME) {
        feedingState = FEED_MOVING_TO_0;
        servoMoveStartTime = currentTime;
        feedServo.write(SERVO_POS_START);  // Kembali ke 0°
        
        Serial.println("\n┌─────────────────────────────────────────┐");
        Serial.printf("│ ✓ Servo mencapai %d°                   │\n", SERVO_POS_END);
        Serial.printf("│ 🔄 Kembali ke %d° (waktu: %.1f detik)  │\n", 
                     SERVO_POS_START, SERVO_RETURN_TIME / 1000.0);
        Serial.println("└─────────────────────────────────────────┘");
      }
      break;
      
    case FEED_MOVING_TO_0:
      // Cek apakah sudah kembali ke posisi 0°
      if (currentTime - servoMoveStartTime >= SERVO_RETURN_TIME) {
        feedingState = FEED_IDLE;
        totalFeedings++;
        lastFeedTime = currentTime;
        feedJustEnabled = false;
        
        Serial.println("\n┌─────────────────────────────────────────┐");
        Serial.printf("│ ✓ Servo kembali ke %d°                 │\n", SERVO_POS_START);
        Serial.println("│ 🐟 FEEDING SELESAI                     │");
        Serial.printf("│ Total pemberian pakan: %d              │\n", totalFeedings);
        Serial.printf("│ Timestamp: %lu ms                      │\n", lastFeedTime);
        Serial.printf("│ Berikutnya: %lu menit lagi             │\n", feedIntervalMs / 60000);
        Serial.println("└─────────────────────────────────────────┘");
      }
      break;
  }
}

void loadFeedConfig() {
  if (WiFi.status() != WL_CONNECTED) return;
  
  HTTPClient http;
  http.begin(feedConfigUrl);
  http.setTimeout(3000);
  
  int httpCode = http.GET();
  
  if (httpCode == 200) {
    String payload = http.getString();
    
    int enabledPos = payload.indexOf("\"enabled\":");
    int intervalPos = payload.indexOf("\"interval_minutes\":");
    
    prevFeedEnabled = feedEnabled;
    
    if (enabledPos > 0) {
      String enabledStr = payload.substring(enabledPos + 10, enabledPos + 15);
      feedEnabled = (enabledStr.indexOf("true") >= 0);
    }
    
    if (intervalPos > 0) {
      int commaPos = payload.indexOf(",", intervalPos);
      if (commaPos < 0) commaPos = payload.indexOf("}", intervalPos);
      String intervalStr = payload.substring(intervalPos + 19, commaPos);
      int intervalMinutes = intervalStr.toInt();
      
      if (intervalMinutes > 0) {
        feedIntervalMs = (unsigned long)intervalMinutes * 60000UL;
      }
    }
    
    if (feedEnabled && !prevFeedEnabled) {
      feedJustEnabled = true;
      lastFeedTime = 0;
      Serial.println("\n🔔 DETEKSI: Toggle feeding baru dinyalakan!");
    } else if (!feedEnabled && prevFeedEnabled) {
      Serial.println("\n🔕 DETEKSI: Toggle feeding dimatikan!");
      feedJustEnabled = false;
      lastFeedTime = 0;
    }
  }
  
  http.end();
}

//============================================================================
// WIFI CONNECTION FUNCTION
//============================================================================
void connectWiFi() {
  Serial.println("\n┌────────────────────────────────────────┐");
  Serial.println("│  📡 Menghubungkan ke WiFi...           │");
  Serial.println("└────────────────────────────────────────┘");
  
  WiFi.begin(ssid, password);
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  
  Serial.println();
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n╔════════════════════════════════════════╗");
    Serial.println("║  ✓ WiFi Connected                      ║");
    Serial.println("╚════════════════════════════════════════╝");
    Serial.print("   IP Address: ");
    Serial.println(WiFi.localIP());
    Serial.print("   Signal: ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm\n");
  } else {
    Serial.println("\n╔════════════════════════════════════════╗");
    Serial.println("║  ✗ WiFi Connection Failed              ║");
    Serial.println("╚════════════════════════════════════════╝\n");
  }
}

//============================================================================
// STARTUP HEADER FUNCTION
//============================================================================
void printStartupHeader() {
  Serial.println("\n\n");
  Serial.println("╔════════════════════════════════════════════════════════════╗");
  Serial.println("║                                                            ║");
  Serial.println("║        SISTEM MONITORING & KONTROL AKUARIUM IKAN           ║");
  Serial.println("║                     ESP32 Based System                     ║");
  Serial.println("║                                                            ║");
  Serial.println("╚════════════════════════════════════════════════════════════╝");
  Serial.println();
  Serial.println("  Fitur Sistem:");
  Serial.println("  ✓ Monitoring pH & Suhu Real-time");
  Serial.println("  ✓ Auto Treatment (pH Abnormal)");
  Serial.println("  ✓ Auto Feeding (Servo 180°)");
  Serial.println("  ✓ Data Logging ke Server");
  Serial.println();
}

//============================================================================
// IDEAL PARAMETERS FUNCTION
//============================================================================
void printIdealParameters() {
  Serial.println("┌────────────────────────────────────────────────────────┐");
  Serial.println("│           PARAMETER IDEAL UNTUK IKAN                   │");
  Serial.println("├────────────────────────────────────────────────────────┤");
  Serial.printf("│  pH Ideal        : %.1f - %.1f                        │\n", 
                PH_IDEAL_MIN, PH_IDEAL_MAX);
  Serial.printf("│  pH Abnormal     : < %.1f atau > %.1f                 │\n", 
                PH_ABNORMAL_MIN, PH_ABNORMAL_MAX);
  Serial.printf("│  Suhu Ideal      : %.1f°C - %.1f°C                    │\n", 
                TEMP_MIN, TEMP_MAX);
  Serial.println("└────────────────────────────────────────────────────────┘\n");
}

//============================================================================
// DISPLAY SERIAL DATA FUNCTION
//============================================================================
void displaySerialData(float ph, String phStatus, float temp, String tempStatus) {
  Serial.print("pH:");
  Serial.print(ph, 2);
  Serial.print(" [");
  Serial.print(phStatus);
  Serial.print("] | T:");
  Serial.print(temp, 1);
  Serial.print("°C [");
  Serial.print(tempStatus);
  Serial.print("]");
  
  if (treatmentActive) {
    Serial.print(" | Treatment:ON");
    Serial.print(" Cycle:");
    Serial.print(treatmentCycles);
    Serial.print(pumpRunning ? " PUMP:ON" : " PUMP:OFF");
  }
  
  if (feedEnabled) {
    Serial.print(" | Feed:ON");
    if (feedingState == FEED_MOVING_TO_180) {
      Serial.print(" SERVO:→180°");
    } else if (feedingState == FEED_MOVING_TO_0) {
      Serial.print(" SERVO:→0°");
    }
  }
}

//============================================================================
// SEND DATA TO SERVER FUNCTION
//============================================================================
bool sendDataToServer(int adcValue, float voltage, float ph, String phStatus, 
                     float temp, String tempStatus, bool treatActive, 
                     bool pumpActive, int cycles, bool feedActive, int totalFeeds,
                     unsigned long lastFeed) {
  if (WiFi.status() != WL_CONNECTED) {
    return false;
  }
  
  HTTPClient http;
  http.begin(serverUrl);
  http.addHeader("Content-Type", "application/json");
  http.setTimeout(3000);
  
  String jsonPayload = "{";
  jsonPayload += "\"adc_value\":" + String(adcValue) + ",";
  jsonPayload += "\"voltage\":" + String(voltage, 3) + ",";
  jsonPayload += "\"ph_value\":" + String(ph, 2) + ",";
  jsonPayload += "\"ph_status\":\"" + phStatus + "\",";
  jsonPayload += "\"temperature\":" + String(temp, 2) + ",";
  jsonPayload += "\"temp_status\":\"" + tempStatus + "\",";
  jsonPayload += "\"treatment_active\":" + String(treatActive ? "true" : "false") + ",";
  jsonPayload += "\"pump_running\":" + String(pumpActive ? "true" : "false") + ",";
  jsonPayload += "\"treatment_cycles\":" + String(cycles) + ",";
  jsonPayload += "\"feed_enabled\":" + String(feedActive ? "true" : "false") + ",";
  jsonPayload += "\"total_feedings\":" + String(totalFeeds);
  
  if (lastFeed > 0) {
    jsonPayload += ",\"last_feed_time\":" + String(lastFeed);
  }
  
  jsonPayload += "}";
  
  int httpCode = http.POST(jsonPayload);
  bool success = (httpCode == 200);
  
  http.end();
  return success;
}

//============================================================================
// SENSOR READING FUNCTIONS
//============================================================================
float readPHSensor() {
  long adcSum = 0;
  for (int i = 0; i < NUM_SAMPLES; i++) {
    adcSum += analogRead(PH_PIN);
    delay(10);
  }
  int adcValue = adcSum / NUM_SAMPLES;
  
  Voltage = adcValue * (VOLTAGE_REF / ADC_RESOLUTION);
  float ph = PH_SLOPE * Voltage + PH_INTERCEPT;
  
  if (ph < 0) ph = 0;
  if (ph > 14) ph = 14;
  
  return ph;
}

float readTemperatureSensor() {
  tempSensor.requestTemperatures();
  float temp = tempSensor.getTempCByIndex(0);
  
  if (temp == DEVICE_DISCONNECTED_C) {
    Serial.println("⚠ Error: Sensor suhu tidak terdeteksi!");
    return -127.0;
  }
  
  return temp;
}

//============================================================================
// STATUS DETERMINATION FUNCTIONS
//============================================================================
String determinePHStatus(float ph) {
  if (ph < PH_ABNORMAL_MIN) {
    return "ASAM EKSTRIM";
  } else if (ph > PH_ABNORMAL_MAX) {
    return "BASA EKSTRIM";
  } else if (ph < PH_IDEAL_MIN) {
    return "ASAM";
  } else if (ph > PH_IDEAL_MAX) {
    return "BASA";
  } else {
    return "NORMAL";
  }
}

String determineTemperatureStatus(float temp) {
  if (temp == -127.0) {
    return "ERROR";
  } else if (temp < TEMP_MIN) {
    return "DINGIN";
  } else if (temp > TEMP_MAX) {
    return "PANAS";
  } else {
    return "NORMAL";
  }
}

bool isPHAbnormal(float ph) {
  return (ph < PH_ABNORMAL_MIN || ph > PH_ABNORMAL_MAX);
}