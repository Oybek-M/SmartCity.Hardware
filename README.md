# SmartCity IoT — Connectivity Test

> **Maqsad:** Frontend ↔ Backend ↔ ESP32 aloqasini sinovdan o'tkazish  
> **Sensorlar:** DHT22 (harorat + namlik)  
> **Backend:** C# .NET 8 Minimal API (in-memory saqlash)

---

## 📁 Fayl Tuzilmasi

```
test-connection/
├── backend/
│   └── SmartCity.TestApi/
│       ├── SmartCity.TestApi.csproj
│       └── Program.cs          ← .NET 8 Minimal API
├── frontend/
│   └── index.html              ← Polling + Grafik sahifasi
├── esp32/
│   └── dht22_test.ino          ← Arduino kodi
└── README.md                   ← Shu fayl
```

---

## ⚡ Tezkor Boshlash

### Qadam 1: Backend ni Ishga Tushirish

**.NET 8 SDK o'rnatilgan bo'lishi kerak.** Tekshirish:
```bash
dotnet --version
# 8.x.x bo'lishi kerak
```

Backend papkaga kirib ishga tushirish:
```bash
cd test-connection/backend/SmartCity.TestApi
dotnet run
```

Muvaffaqiyatli bo'lsa:
```
╔══════════════════════════════════════════════╗
║   SmartCity IoT — Test API ishga tushdi!     ║
╠══════════════════════════════════════════════╣
║  ESP32 → POST http://YOUR_IP:5000/api/sensors/data
║  Frontend → GET http://localhost:5000/api/sensors/latest
╚══════════════════════════════════════════════╝
```

---

### Qadam 2: ESP32 ni Sozlash

`esp32/dht22_test.ino` faylini **Arduino IDE** yoki **VS Code + PlatformIO** da oching.

**O'zgartirish kerak bo'lgan qatorlar:**

```cpp
// Sizning WiFi ma'lumotlaringiz:
const char* WIFI_SSID     = "WIFI_NOMI";      // ← o'zgartiring
const char* WIFI_PASSWORD = "WIFI_PAROLI";    // ← o'zgartiring

// Kompyuteringizning lokal IP si:
// Windows: ipconfig → "IPv4 Address"
// Linux:   ip a → wlan0 yoki eth0
const char* SERVER_IP = "192.168.1.100";      // ← o'zgartiring!

// Token backend dagi ro'yxat bilan mos bo'lishi kerak:
const char* SENSOR_TOKEN = "sensor_test_001"; // ← o'zgartirish mumkin
```

**Kutubxonalarni o'rnatish** (Arduino Library Manager → "Kutubxonalar" → "Boshqarish"):
```
1. DHT sensor library       (Adafruit tomonidan)
2. Adafruit Unified Sensor  (Adafruit tomonidan) — DHT uchun kerak
3. ArduinoJson              (Benoit Blanchon tomonidan) — v6+
```

**DHT22 ulash sxemasi:**
```
DHT22         ESP32
─────────────────────
Pin 1 (VCC)  → 3.3V (yoki 5V)
Pin 2 (DATA) → GPIO4      ← DHTPIN (o'zgartirishingiz mumkin)
Pin 3 (NC)   → ulash shart emas
Pin 4 (GND)  → GND

+ DATA va VCC orasiga 10kΩ pull-up rezistor ulang
```

Kodni yuklang va **Serial Monitor** (115200 baud) ni oching.

---

### Qadam 3: Frontend ni Ochish

```
test-connection/frontend/index.html
```
Faylni brauzerda to'g'ridan-to'g'ri oching (file:// bo'ladi).

1. **Backend API manzili:** `http://localhost:5000` (default)
2. **"Ulanish"** tugmasini bosing
3. **Polling interval:** 5 soniya (default) — istalgancha o'zgartirish mumkin

---

## 🔍 Test Natijalarini Tekshirish

### Backend consolida:
```
[10:30:05] ✅ Ma'lumot qabul qilindi | Token: sensor_test_001 | Harorat: 22.5°C | Namlik: 45.3%
[10:30:10] ✅ Ma'lumot qabul qilindi | Token: sensor_test_001 | Harorat: 22.6°C | Namlik: 45.2%
```

### ESP32 Serial Monitorda:
```
[00:00:05] 🌡️  Harorat: 22.5°C  |  💧 Namlik: 45.3%
   📤 Yuborilmoqda: {"token":"sensor_test_001","temperature":22.5,"humidity":45.3}
   ✅ Server javob: 200 OK
   📥 Javob: {"status":"ok","message":"Ma'lumot qabul qilindi","timestamp":"..."}
```

### Frontend sahifasida:
- Sensor kartochkasi paydo bo'ladi ✅
- Harorat va namlik ko'rsatiladi ✅
- "Online" yashil badge ko'rinadi ✅
- Grafik yangilanib boradi ✅

---

## 🐛 Muammolar va Yechimlar

| Muammo | Sababi | Yechim |
|--------|--------|--------|
| WiFi ga ulanmadi | SSID/Parol noto'g'ri | `WIFI_SSID` va `WIFI_PASSWORD` ni tekshiring |
| HTTP xato (connection refused) | Server IP noto'g'ri | `ipconfig`/`ip a` bilan IP ni aniqlang |
| 401 Unauthorized | Token mos emas | `SENSOR_TOKEN` backend `validTokens` da bormi? |
| NaN xato (DHT22) | Sensor ulangan emas | VCC, GND, DATA va pull-up rezistorni tekshiring |
| CORS xato (frontend) | Backend ishlamayapti | `dotnet run` ishlayaptimi? |
| Frontend kelmayapti | file:// protokol | Brauzerda to'g'ridan index.html ni oching |

---

## 🔧 API Manzillari (Test)

| Endpoint | Method | Tavsif |
|----------|--------|--------|
| `GET /` | GET | Health check |
| `POST /api/sensors/data` | POST | ESP32 ma'lumot yuboradi |
| `GET /api/sensors/latest` | GET | So'nggi qiymatlar (frontend polling) |
| `GET /api/sensors/history?sensorId=X&limit=50` | GET | Tarix |
| `GET /api/sensors/stats` | GET | Statistika |

### Manuel Test (curl):
```bash
# Health check
curl http://localhost:5000/

# So'nggi qiymatlar
curl http://localhost:5000/api/sensors/latest

# Test ma'lumot yuborish (ESP32 o'rniga)
curl -X POST http://localhost:5000/api/sensors/data \
  -H "Content-Type: application/json" \
  -d '{"token":"sensor_test_001","temperature":23.5,"humidity":48.2}'

# Statistika
curl http://localhost:5000/api/sensors/stats
```

### Postman / Thunder Client:
```
POST http://localhost:5000/api/sensors/data
Content-Type: application/json

{
  "token": "sensor_test_001",
  "temperature": 23.5,
  "humidity": 48.2
}
```

---

## 📝 Konfiguratsiya

**Backend da yangi token qo'shish** (`Program.cs`):
```csharp
var validTokens = new HashSet<string>
{
    "sensor_test_001",
    "sensor_test_002",    // ← yangi sensor
    "test_token"
};
```

**Polling intervalini o'zgartirish** (Frontend):
- Sahifada "Polling interval" dropdown dan tanlang (2s, 5s, 10s, 30s)

**ESP32 da intervalini o'zgartirish:**
```cpp
const int SEND_INTERVAL_MS = 5000;  // ms da (5000 = 5 soniya)
```

---

## ✅ Muvaffaqiyatli Test = Keyingi Bosqich Tayyor

Connectivity test o'tgandan keyin:
1. **PostgreSQL + Redis** ulash
2. **To'liq DB sxema** implementatsiyasi  
3. **Alert tizimi** qo'shish
4. **Telegram bot** integratsiyasi
5. **React/Vue frontend** yaratish

---

*Oxirgi yangilash: 2026-04-10*
