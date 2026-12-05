#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <PZEM004Tv30.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <time.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_ADDR 0x3C
#define PZEM_RX 16
#define PZEM_TX 17

const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";
const char* DB_URL    = "https://YOUR-PROJECT-default-rtdb.REGION.firebasedatabase.app";
const char* METER_ID  = "meter1";

const unsigned long WINDOW_SEC = 60;   // 60 for testing, 900 for 15 minutes

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
PZEM004Tv30 pzem(Serial2, PZEM_RX, PZEM_TX);

// ---- window accumulators ----
double sumP = 0, sumS = 0, sumV = 0, sumI = 0, validTime = 0;
float peakP = 0, peakI = 0, energyStart = 0, energyLast = 0;
bool haveStart = false;
unsigned int samples = 0;
time_t winStart, winEnd;
unsigned long lastMs;

// ---- upload state ----
String pendingKey = "";
String pendingBody = "";
String lastStatus = "Waiting";

bool validReading(float v, float f) {
  return !isnan(v) && v > 100 && v < 300 && f > 45 && f < 65;
}

void resetWindow(time_t now, float carryEnergy, bool carryHave) {
  sumP = sumS = sumV = sumI = validTime = 0;
  peakP = 0;
  peakI = 0;
  samples = 0;
  energyStart = carryEnergy;
  haveStart = carryHave;
  winStart = now;
  winEnd = (now / WINDOW_SEC + 1) * WINDOW_SEC;   // aligned to the clock
}

void finishWindow(time_t now) {
  if (validTime >= 1.0 && haveStart) {
    float avgP = sumP / validTime;
    float avgV = sumV / validTime;
    float avgI = sumI / validTime;
    float pf = (sumS > 0) ? sumP / sumS : 0;
    if (pf > 1) pf = 1;
    float ePzem = energyLast - energyStart;
    if (ePzem < 0) ePzem = 0;
    float eCalc = sumP / 3600000.0;               // W*s -> kWh

    pendingKey = String((unsigned long)winEnd);
    pendingBody = "{\"ts\":" + pendingKey +
                  ",\"duration\":" + String((unsigned long)(winEnd - winStart)) +
                  ",\"energy_pzem\":" + String(ePzem, 3) +
                  ",\"energy_calc\":" + String(eCalc, 4) +
                  ",\"avg_power\":" + String(avgP, 1) +
                  ",\"peak_power\":" + String(peakP, 1) +
                  ",\"avg_voltage\":" + String(avgV, 1) +
                  ",\"avg_current\":" + String(avgI, 3) +
                  ",\"peak_current\":" + String(peakI, 3) +
                  ",\"pf\":" + String(pf, 2) +
                  ",\"samples\":" + String(samples) + "}";
    Serial.println("Window done: " + pendingBody);
  } else {
    Serial.println("Window skipped (no valid data)");
  }
  resetWindow(now, energyLast, haveStart);
}

void tryUpload() {
  if (pendingBody == "") return;
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.reconnect();
    lastStatus = "WiFi down";
    return;
  }
  WiFiClientSecure client;
  client.setInsecure();                           // OK for development
  HTTPClient http;
  http.begin(client, String(DB_URL) + "/" + METER_ID + "/readings/" + pendingKey + ".json");
  http.addHeader("Content-Type", "application/json");
  int code = http.PUT(pendingBody);
  http.end();
  Serial.printf("Firebase response: %d\n", code);
  if (code == 200) {
    pendingBody = "";
    pendingKey = "";
    lastStatus = "Upload OK";
  } else {
    lastStatus = "Retry " + String(code);
  }
}

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("OLED not found");
    while (true) delay(1000);
  }
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("Connecting WiFi...");
  display.display();

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.println("\nWiFi connected");

  configTime(19800, 0, "pool.ntp.org");           // India UTC+5:30
  while (time(nullptr) < 100000) delay(500);

  lastMs = millis();
  resetWindow(time(nullptr), 0, false);
}

void loop() {
  float voltage   = pzem.voltage();
  float current   = pzem.current();
  float power     = pzem.power();
  float energy    = pzem.energy();
  float frequency = pzem.frequency();

  time_t now = time(nullptr);
  unsigned long ms = millis();
  double dt = (ms - lastMs) / 1000.0;             // real time since last reading
  lastMs = ms;
  if (dt > 30) dt = 30;

  bool ok = validReading(voltage, frequency);
  if (ok) {
    if (!haveStart) { energyStart = energy; haveStart = true; }
    energyLast = energy;
    sumP += power * dt;
    sumS += (double)voltage * current * dt;
    sumV += voltage * dt;
    validTime += dt;
    if (power > peakP) peakP = power;
    if (!isnan(current)) {
      sumI += current * dt;
      if (current > peakI) peakI = current;
    }
    samples++;
  }

  if (now >= winEnd) finishWindow(now);
  tryUpload();

  display.clearDisplay();
  display.setCursor(0, 0);
  if (ok) {
    Serial.printf("V=%.1f I=%.3f P=%.1f E=%.3f\n", voltage, current, power, energy);
    display.printf("V : %.1f V\n", voltage);
    display.printf("I : %.3f A\n", current);
    display.printf("P : %.1f W\n", power);
    display.printf("E : %.3f kWh\n", energy);
  } else {
    Serial.println("PZEM read error / invalid reading");
    display.println("PZEM read error");
    display.println("Check AC supply");
    display.println("and TX/RX wiring");
    display.println();
  }
  display.printf("Window: %ld s left\n", (long)(winEnd - now));
  display.println(lastStatus);
  display.display();
  delay(2000);
}
