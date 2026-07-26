/**
 * SmartCity Universal Sensor Firmware v2.1
 * -----------------------------------------
 * Server-driven zero-code design:
 *   - Bir xil .ino barcha sensor turlari uchun ishlaydi
 *   - ESP32 NVS'da saqlangan serial + secret orqali tokenni oladi
 *   - /device-token javobi sensorType (int) qaytaradi
 *   - sensorType asosida kerakli sensor kutubxonasi aktivlashadi
 *
 * Qo'llab-quvvatlanadigan sensor turlari:
 *   0 = DHT22        (Harorat + Namlik)          — DHT22
 *   1 = SoilMoisture (Tuproq namligi, analog)    — Capacitive Soil Moisture v2.0
 *   2 = WaterTemp    (Suv harorati, DS18B20)     — DS18B20 OneWire
 *   3 = Gas          (CO₂ darajasi, ppm)         — MQ-135 analog
 *
 * Pinout (standart):
 *   DHT22:       GPIO 4
 *   SoilMoisture: GPIO 34 (ADC)
 *   DS18B20:     GPIO 5  (OneWire)
 *   MQ-135:      GPIO 35 (ADC)
 *
 * Kerakli kutubxonalar (Arduino Library Manager):
 *   - DHT sensor library (Adafruit)
 *   - OneWire
 *   - DallasTemperature
 *   - Preferences (built-in ESP32)
 *   - WiFiClientSecure (built-in ESP32)
 *   - ArduinoJson
 */

#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <DHT.h>
#include <OneWire.h>
#include <DallasTemperature.h>

// ── Konfiguratsiya ────────────────────────────────────────────────
#define WIFI_SSID         "Wi-Fi"
#define WIFI_PASSWORD     "12345678"
#define API_BASE_URL      "http://your-server.com/api" // http://localhost:50965/
#define SEND_INTERVAL_MS  30000   // 30 sekund

// ── Pin raqamlari ─────────────────────────────────────────────────
#define PIN_DHT22         4
#define PIN_SOIL_ADC      34
#define PIN_DS18B20       5
#define PIN_GAS_ADC       35

// ── Sensor ob'yektlari ────────────────────────────────────────────
DHT dht(PIN_DHT22, DHT22);
OneWire oneWire(PIN_DS18B20);
DallasTemperature ds18b20(&oneWire);

// ── Global holatlar ───────────────────────────────────────────────
Preferences prefs;
String g_token;
int    g_sensorType = -1;   // -1 = hali aniqlanmagan
unsigned long g_lastSend = 0;

// ─────────────────────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\n[SmartCity] Ishga tushmoqda...");

    // NVS dan serial + secret o'qish
    prefs.begin("smartcity", false);
    String serial = prefs.getString("serial", "");
    String secret = prefs.getString("secret", "");
    prefs.end();

    if (serial.isEmpty() || secret.isEmpty()) {
        Serial.println("[ERROR] NVS'da serial yoki secret topilmadi!");
        Serial.println("  -> prefs.putString(\"serial\", \"ESP32-XXXX\") ni flash qiling");
        while (true) delay(5000);
    }

    // Wi-Fi ulanish
    connectWiFi();

    // Token + sensorType olish
    fetchDeviceToken(serial, secret);

    // Sensor kutubxonalarini ishga tushirish
    initSensor();
}

// ─────────────────────────────────────────────────────────────────
void loop() {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[WiFi] Uzildi, qayta ulanmoqda...");
        connectWiFi();
    }

    if (millis() - g_lastSend >= SEND_INTERVAL_MS) {
        sendReading();
        g_lastSend = millis();
    }
}

// ── WiFi ulanish ──────────────────────────────────────────────────
void connectWiFi() {
    Serial.printf("[WiFi] %s ga ulanmoqda...\n", WIFI_SSID);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    int tries = 0;
    while (WiFi.status() != WL_CONNECTED && tries < 20) {
        delay(500);
        Serial.print(".");
        tries++;
    }
    if (WiFi.status() == WL_CONNECTED)
        Serial.printf("\n[WiFi] Ulandi: %s\n", WiFi.localIP().toString().c_str());
    else
        Serial.println("\n[WiFi] Ulanishda xatolik!");
}

// ── Tokenni serverdan olish ───────────────────────────────────────
void fetchDeviceToken(const String& serial, const String& secret) {
    String url = String(API_BASE_URL) + "/sensors/device-token?serial="
                 + serial + "&secret=" + secret;

    HTTPClient http;
    http.begin(url);
    int code = http.GET();

    if (code == 200) {
        StaticJsonDocument<256> doc;
        deserializeJson(doc, http.getString());
        g_token      = doc["token"].as<String>();
        g_sensorType = doc["sensorType"] | 0;   // default: DHT22
        Serial.printf("[Token] OK | sensorType=%d\n", g_sensorType);
    } else {
        Serial.printf("[Token] Xato: HTTP %d\n", code);
    }
    http.end();
}

// ── Sensor turiga qarab ishga tushirish ───────────────────────────
void initSensor() {
    switch (g_sensorType) {
        case 0:  // DHT22
            dht.begin();
            Serial.println("[Init] DHT22 tayyor");
            break;
        case 1:  // SoilMoisture (analog, qo'shimcha init kerak emas)
            analogReadResolution(12);
            Serial.println("[Init] SoilMoisture (analog) tayyor");
            break;
        case 2:  // WaterTemp (DS18B20)
            ds18b20.begin();
            Serial.println("[Init] DS18B20 tayyor");
            break;
        case 3:  // Gas (MQ-135 analog, isitish vaqti kerak)
            analogReadResolution(12);
            Serial.println("[Init] MQ-135 isiyapti (60s)...");
            delay(60000);   // MQ-135 isitish davri
            Serial.println("[Init] MQ-135 tayyor");
            break;
        default:
            Serial.println("[Init] Noma'lum sensor turi, DHT22 sifatida ishlatiladi");
            g_sensorType = 0;
            dht.begin();
    }
}

// ── O'lchovni o'qib serverga yuborish ─────────────────────────────
void sendReading() {
    if (g_token.isEmpty()) {
        Serial.println("[Send] Token yo'q, o'tkazib yuborildi");
        return;
    }

    StaticJsonDocument<256> doc;
    doc["token"] = g_token;
    bool hasReading = false;

    switch (g_sensorType) {
        case 0: {  // DHT22
            float temp = dht.readTemperature();
            float hum  = dht.readHumidity();
            if (isnan(temp) || isnan(hum)) {
                Serial.println("[DHT22] O'qishda xato");
                return;
            }
            doc["temperature"] = round(temp * 10.0) / 10.0;
            doc["humidity"]    = round(hum  * 10.0) / 10.0;
            hasReading = true;
            Serial.printf("[DHT22] T=%.1f°C H=%.1f%%\n", temp, hum);
            break;
        }
        case 1: {  // SoilMoisture
            // ADC qiymatini namlik foiziga aylantirish
            // Quruq tuproq: ~3000, Ho'l tuproq: ~1000 (kalibrovka kerak)
            int raw = analogRead(PIN_SOIL_ADC);
            float moisture = map(raw, 3000, 1000, 0, 100);
            moisture = constrain(moisture, 0, 100);
            doc["soilMoisture"] = round(moisture * 10.0) / 10.0;
            hasReading = true;
            Serial.printf("[Soil] raw=%d moisture=%.1f%%\n", raw, moisture);
            break;
        }
        case 2: {  // WaterTemp (DS18B20)
            ds18b20.requestTemperatures();
            float temp = ds18b20.getTempCByIndex(0);
            if (temp == DEVICE_DISCONNECTED_C) {
                Serial.println("[DS18B20] Sensor topilmadi");
                return;
            }
            doc["waterTemperature"] = round(temp * 10.0) / 10.0;
            hasReading = true;
            Serial.printf("[DS18B20] T=%.1f°C\n", temp);
            break;
        }
        case 3: {  // Gas (MQ-135 → CO₂, ppm)
            // CO₂ hisoblash: logaritmik model (MQ-135 datasheet + community calibration)
            //   Rs  = sensor qarshiligi gazda
            //   Ro  = sensor qarshiligi toza havoda (kalibrovka qiymati)
            //   ppm = a * (Rs/Ro)^b  — CO₂ uchun empirik konstantalar
            //
            // Kalibrovka qilish:
            //   1. Sensorni toza havoda 20 daqiqa isiting
            //   2. Serial'dan Rs qiymatini o'qing
            //   3. Ro = Rs / 3.6  (CO₂ uchun toza havoda Rs/Ro ≈ 3.6)
            //   4. Topilgan Ro ni quyidagi MQ135_RO ga yozing va qayta flash qiling
            const float MQ135_RL = 10.0f;        // load resistance (kΩ) — PCB ga qarab
            const float MQ135_RO = 76.63f;       // Ro (kΩ) — toza havoda kalibrovka kerak
            const float MQ135_A  = 116.6020682f; // CO₂ uchun a konstanta
            const float MQ135_B  = -2.769034857f;// CO₂ uchun b konstanta

            int   raw     = analogRead(PIN_GAS_ADC);
            float voltage = raw * (3.3f / 4095.0f);               // ESP32 ADC: 3.3V maks
            if (voltage < 0.01f) {                                  // sensor ulanmagan
                Serial.println("[MQ-135] Sensor ulanmagan (voltage=0)");
                return;
            }
            float Rs    = MQ135_RL * (3.3f - voltage) / voltage;  // sensor qarshiligi (kΩ)
            float ratio = Rs / MQ135_RO;                           // Rs/Ro
            float ppm   = MQ135_A * pow(ratio, MQ135_B);
            ppm = constrain(ppm, 400.0f, 5000.0f);                // CO₂: toza havo ~400ppm

            doc["gasLevel"] = (int)round(ppm);
            hasReading = true;
            Serial.printf("[MQ-135] raw=%d V=%.3f Rs=%.2f ratio=%.3f CO2=%.0fppm\n",
                          raw, voltage, Rs, ratio, ppm);
            break;
        }
    }

    if (!hasReading) return;

    // Serverga yuborish
    String body;
    serializeJson(doc, body);

    HTTPClient http;
    http.begin(String(API_BASE_URL) + "/sensors/data");
    http.addHeader("Content-Type", "application/json");
    int code = http.POST(body);

    if (code == 200) {
        Serial.println("[Send] OK");
    } else if (code == 401) {
        // Token eskirgan — yangi token olish
        Serial.println("[Send] 401 — token yangilanmoqda...");
        prefs.begin("smartcity", false);
        String serial = prefs.getString("serial", "");
        String secret = prefs.getString("secret", "");
        prefs.end();
        fetchDeviceToken(serial, secret);
    } else {
        Serial.printf("[Send] Xato: HTTP %d\n", code);
    }
    http.end();
}

// ── NVS ga serial/secret yozish (bir martalik setup) ─────────────
// Bu funksiyani ishlatish uchun setup() boshida chaqiring:
//   writeNVS("ESP32-SENSOR-001", "<DeviceRegistration:Secret qiymati>");
void writeNVS(const char* serial, const char* secret) {
    prefs.begin("smartcity", false);
    prefs.putString("serial", serial);
    prefs.putString("secret", secret);
    prefs.end();
    Serial.println("[NVS] Yozildi");
}
