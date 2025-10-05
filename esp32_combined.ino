#include <WiFi.h>
#include <HTTPClient.h>
#include <ModbusIP_ESP8266.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "DHT.h"

// ------------------ PIN & TIPE SENSOR ------------------
#define DHTPIN 10
#define DHTTYPE DHT11
#define trigger 2
#define echo 4

// ------------------ MODBUS DATA ADDRESS ------------------
#define SLAVE_ID 1
#define IReg_temp_address 1
#define IReg_hum_address 2
#define IReg_dist_address 3

LiquidCrystal_I2C lcd(0x27, 16, 2); // alamat umum LCD

// --- Konfigurasi WiFi dan Mikrotik ---
const char* ssid = "PandanWangi-Lt.7-B";        // SSID hotspot Mikrotik
const char* password = "";                      // Password WiFi
const char* loginURL = "http://pandanwangi.net/login"; // URL login Mikrotik
const char* hotspotUser = "36bs";               // Username Mikrotik
const char* hotspotPass = "sempaja";            // Password Mikrotik

// --- Objek dan variabel global ---
class HCSR04 {
  private:
    byte _trigPin;
    byte _echoPin;
    long _duration;
    int _distance;

  public:
    HCSR04(byte trigPin, byte echoPin) {
      _trigPin = trigPin;
      _echoPin = echoPin;
    }

    void begin() {
      pinMode(_trigPin, OUTPUT);
      pinMode(_echoPin, INPUT);
    }

    int readDistance() {
      digitalWrite(_trigPin, LOW);
      delayMicroseconds(2);
      digitalWrite(_trigPin, HIGH);
      delayMicroseconds(10);
      digitalWrite(_trigPin, LOW);
      _duration = pulseIn(_echoPin, HIGH);
      _distance = _duration / 58;
      return _distance;
    }
};

HCSR04 ultrasonic(trigger, echo);
ModbusIP modbus;
DHT dht(DHTPIN, DHTTYPE);

void setup() {
  Serial.begin(115200);
  delay(1000);
  Wire.begin(8, 9); // SDA = 8, SCL = 9
  lcd.init();
  lcd.backlight();

  lcd.setCursor(0, 0);
  lcd.print("Menghubungkan...");
  lcd.setCursor(0, 1);
  lcd.print("WiFi: ");
  lcd.print(ssid);

  WiFi.begin(ssid, password);
  int retry = 0;
  while (WiFi.status() != WL_CONNECTED && retry < 30) {
    delay(500);
    Serial.print(".");
    retry++;
  }

  lcd.clear();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n[+] WiFi Terkoneksi");
    Serial.print("IP ESP32: ");
    Serial.println(WiFi.localIP());

    lcd.setCursor(0, 0);
    lcd.print("WiFi Connected");
    lcd.setCursor(0, 1);
    lcd.print(WiFi.localIP().toString());
    delay(2500);

    loginToMikrotik();
  } else {
    Serial.println("[-] Gagal konek WiFi!");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("WiFi Gagal!");
  }

  ultrasonic.begin();
  dht.begin();

  modbus.server();
  modbus.addIreg(IReg_temp_address);
  modbus.addIreg(IReg_hum_address);
  modbus.addIreg(IReg_dist_address);
}

void loginToMikrotik() {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Login Mikrotik...");
    lcd.setCursor(0, 1);
    lcd.print("Tunggu...");

    String postData = "username=" + String(hotspotUser) +
                      "&password=" + String(hotspotPass) +
                      "&dst=&popup=false";

    http.begin(loginURL);
    http.addHeader("Content-Type", "application/x-www-form-urlencoded");
    int httpResponseCode = http.POST(postData);

    lcd.clear();
    if (httpResponseCode > 0) {
      Serial.printf("[+] HTTP Response code: %d\n", httpResponseCode);
      String payload = http.getString();

      if (payload.indexOf("error") != -1 || payload.indexOf("invalid") != -1) {
        lcd.print("Login GAGAL!");
        lcd.setCursor(0, 1);
        lcd.print("Cek user/pass");
      } else {
        lcd.print("Login OK");
        lcd.setCursor(0, 1);
        lcd.print(WiFi.localIP().toString());
      }
    } else {
      lcd.print("Login Error!");
      lcd.setCursor(0, 1);
      lcd.print("Code: ");
      lcd.print(httpResponseCode);
    }
    http.end();
  }
}

void loop() {
  static unsigned long lastCheck = 0;
  if (millis() - lastCheck > 60000) {
    lastCheck = millis();

    if (WiFi.status() != WL_CONNECTED) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Reconnecting...");
      WiFi.reconnect();
    } else {
      loginToMikrotik();
    }
  }

  float temp = dht.readTemperature();
  float hum = dht.readHumidity();
  int distance = ultrasonic.readDistance();

  Serial.printf("Temp: %.1f°C | Hum: %.1f%% | Dist: %d cm\n", temp, hum, distance);

  // Update Modbus registers
  modbus.Ireg(IReg_temp_address, temp * 10);
  modbus.Ireg(IReg_hum_address, hum * 10);
  modbus.Ireg(IReg_dist_address, distance);
  modbus.task();

  // --- Tampilkan di LCD ---
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("T:");
  lcd.print(temp, 1);
  lcd.print("C H:");
  lcd.print(hum, 0);
  lcd.print("%");

  lcd.setCursor(0, 1);
  lcd.print("D:");
  lcd.print(distance);
  lcd.print("cm ");
  lcd.print(WiFi.localIP().toString());
  delay(1000);
}
