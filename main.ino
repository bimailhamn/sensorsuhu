/*
 * ============================================================
 * ESP32-S3 + 2x SHT20 + MQTT (sesuai HARDWARE_INTEGRATION.md)
 * ============================================================
 * 
 * - Dua sensor SHT20 pada bus I2C terpisah
 * - Mengirim data ke MQTT broker
 * - Subscribe ke topik kontrol (hanya log, tidak dieksekusi)
 * - PCF8574 dan lampu tidak digunakan (abaikan)
 * ============================================================
 */

#include <WiFi.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <DFRobot_SHT20.h>

// ============================================================
// KONFIGURASI WIFI
// ============================================================
const char* ssid = "NXN-2.4G-BAWAH";
const char* password = "QWERTYUI";

// ============================================================
// KONFIGURASI MQTT
// ============================================================
const char* mqttServer = "192.168.18.29";  // ganti dengan IP broker
const int   mqttPort   = 1883;
const char* clientID   = "esp-sensor1";   // bebas

// ============================================================
// PIN I2C
// ============================================================
#define I2C1_SDA 8
#define I2C1_SCL 9
#define I2C2_SDA 18
#define I2C2_SCL 17

#define SHT20_ADDR 0x40

// ============================================================
// OBJEK GLOBAL
// ============================================================
DFRobot_SHT20 sht20_1(&Wire, SHT20_ADDR);
DFRobot_SHT20 sht20_2(&Wire1, SHT20_ADDR);

float temp1 = 0, humi1 = 0;
float temp2 = 0, humi2 = 0;

unsigned long lastPublish = 0;
const unsigned long PUBLISH_INTERVAL = 5000; // 5 detik (≤ 10 detik)

WiFiClient espClient;
PubSubClient mqttClient(espClient);

// ============================================================
// FUNGSI DEKLARASI
// ============================================================
void setupWiFi();
void setupMQTT();
void reconnectMQTT();
void publishSensors();
void scanBus(TwoWire &wire);
void mqttCallback(char* topic, byte* payload, unsigned int length);

// ============================================================
// SETUP
// ============================================================
void setup() {
  Serial.begin(115200);
  delay(2000);

  Serial.println("\n\n╔════════════════════════════════════════╗");
  Serial.println("║  ESP32-S3 + 2x SHT20 + MQTT           ║");
  Serial.println("╚════════════════════════════════════════╝");

  // ---- 1. Inisialisasi I2C ----
  Serial.println("[INIT] I2C Bus 1 (GPIO 8/9)...");
  Wire.begin(I2C1_SDA, I2C1_SCL, 400000);
  delay(100);

  Serial.println("[INIT] I2C Bus 2 (GPIO 18/17)...");
  Wire1.begin(I2C2_SDA, I2C2_SCL, 400000);
  delay(100);

  // ---- 2. Inisialisasi SHT20 ----
  Serial.println("[INIT] SHT20 #1 (Bus 1)...");
  sht20_1.initSHT20();
  delay(100);
  sht20_1.checkSHT20();   // tampilkan status (opsional)
  Serial.println("  ✓ Sensor 1 siap");

  Serial.println("[INIT] SHT20 #2 (Bus 2)...");
  sht20_2.initSHT20();
  delay(100);
  sht20_2.checkSHT20();
  Serial.println("  ✓ Sensor 2 siap\n");

  // ---- 3. Scan I2C (debug) ----
  Serial.println("[SCAN] Bus 1 devices:");
  scanBus(Wire);
  Serial.println("\n[SCAN] Bus 2 devices:");
  scanBus(Wire1);

  // ---- 4. WiFi & MQTT ----
  setupWiFi();
  setupMQTT();

  Serial.println("\n════════════════════════════════════════");
  Serial.println("Siap mengirim data sensor via MQTT...\n");
}

// ============================================================
// LOOP UTAMA
// ============================================================
void loop() {
  if (!mqttClient.connected()) {
    reconnectMQTT();
  }
  mqttClient.loop();

  // Publish sensor secara periodik
  if (millis() - lastPublish >= PUBLISH_INTERVAL) {
    lastPublish = millis();

    // Baca sensor 1
    temp1 = sht20_1.readTemperature();
    humi1 = sht20_1.readHumidity();
    if (temp1 > 100 || temp1 < -50) temp1 = 0;
    if (humi1 > 100 || humi1 < 0)   humi1 = 0;

    // Baca sensor 2
    temp2 = sht20_2.readTemperature();
    humi2 = sht20_2.readHumidity();
    if (temp2 > 100 || temp2 < -50) temp2 = 0;
    if (humi2 > 100 || humi2 < 0)   humi2 = 0;

    // Kirim ke MQTT
    publishSensors();
  }
}

// ============================================================
// IMPLEMENTASI FUNGSI
// ============================================================

// ---------- WiFi ----------
void setupWiFi() {
  Serial.print("[WiFi] Menghubungkan ke ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n[WiFi] Terhubung! IP: " + WiFi.localIP().toString());
}

// ---------- MQTT ----------
void setupMQTT() {
  mqttClient.setServer(mqttServer, mqttPort);
  mqttClient.setCallback(mqttCallback);
}

void reconnectMQTT() {
  while (!mqttClient.connected()) {
    Serial.print("[MQTT] Mencoba koneksi...");
    if (mqttClient.connect(clientID)) {
      Serial.println(" berhasil");
      // Subscribe ke semua topik kontrol (sesuai kontrak)
      mqttClient.subscribe("pussenkav/server/esp/fan1");
      mqttClient.subscribe("pussenkav/server/esp/fan2");
      mqttClient.subscribe("pussenkav/server/esp/fan3");
      mqttClient.subscribe("pussenkav/server/esp/fan4");
      mqttClient.subscribe("pussenkav/server/esp/lamp1");
      mqttClient.subscribe("pussenkav/server/esp/lamp2");
      mqttClient.subscribe("pussenkav/server/esp/lamp3");
      mqttClient.subscribe("pussenkav/server/esp/lamp4");
      mqttClient.subscribe("pussenkav/server/esp/lamp5");
      mqttClient.subscribe("pussenkav/server/esp/lamp6");
    } else {
      Serial.print(" gagal, rc=");
      Serial.print(mqttClient.state());
      Serial.println(" -> coba lagi 5 detik");
      delay(5000);
    }
  }
}

// ---------- Callback MQTT (untuk perintah kontrol) ----------
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }

  // Hanya log perintah (tidak dieksekusi karena fokus sensor)
  Serial.print("[MQTT] Perintah dari ");
  Serial.print(topic);
  Serial.print(": ");
  Serial.println(msg);

  // Jika nanti ingin mengaktifkan kontrol, tambahkan logika di sini.
  // Sesuai permintaan, PCF8574/lampu diabaikan dulu.
}

// ---------- Publish sensor ----------
void publishSensors() {
  char buffer[64];

  // Sensor 1
  snprintf(buffer, sizeof(buffer), "{\"suhu\":%.1f,\"humidity\":%.1f}", temp1, humi1);
  mqttClient.publish("pussenkav/esp/server/sensor1", buffer);
  Serial.print("[MQTT] Publik sensor1: ");
  Serial.println(buffer);

  // Sensor 2
  snprintf(buffer, sizeof(buffer), "{\"suhu\":%.1f,\"humidity\":%.1f}", temp2, humi2);
  mqttClient.publish("pussenkav/esp/server/sensor2", buffer);
  Serial.print("[MQTT] Publik sensor2: ");
  Serial.println(buffer);
}

// ---------- Scan I2C (debug) ----------
void scanBus(TwoWire &wire) {
  int count = 0;
  for (uint8_t addr = 0x01; addr < 0x7F; addr++) {
    wire.beginTransmission(addr);
    if (wire.endTransmission() == 0) {
      Serial.print("  Found: 0x");
      if (addr < 16) Serial.print("0");
      Serial.print(addr, HEX);
      if (addr == 0x40) Serial.print(" [SHT20]");
      Serial.println();
      count++;
    }
  }
  if (count == 0) Serial.println("  No devices found!");
}

// ============================================================
// END
// ============================================================