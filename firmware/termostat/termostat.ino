/*
 * ============================================================================
 *  Комнатный термостат для газового котла
 *  ESP-01S (ESP8266) + плата ESP-01S Relay v1.0 + DS18B20
 *
 *  Логика:
 *    - раз в 10 с читаем DS18B20 (без блокировки веб-сервера);
 *    - включаем реле, когда T <= уставка - гистерезис/2;
 *    - выключаем, когда T >= уставка + гистерезис/2;
 *    - соблюдаем минимальное время работы и минимальную паузу (антициклирование);
 *    - нет датчика -> реле обесточено (в доме не станет опасно жарко);
 *    - режим «выкл» -> реле обесточено всегда (квартира, мерзлота не грозит);
 *    - настройки живут в EEPROM, веб-интерфейс на 80 порту,
 *      mDNS (termostat.local), OTA (если задан пароль).
 *
 *  Плата: Generic ESP8266 Module, Flash 1MB (FS:64KB OTA:~470KB), 26 MHz,
 *         DIO, 115200. Подробности в docs/flashing.md
 * ============================================================================
 */

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <ArduinoOTA.h>
#include <EEPROM.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <math.h>

#include "config.h"
#include "webui.h"

// ---------------------------------------------------------------- константы
#define CFG_MAGIC    0x54534D31UL      // "TSM1"
#define CFG_VERSION  1
#define MODE_OFF     0
#define MODE_HEAT    1

#define MEASURE_PERIOD   10000UL       // как часто запускать преобразование, мс
#define CONV_TIME_MS      800UL        // 12 бит = 750 мс, берём с запасом
#define SENSOR_LOST_MS   45000UL       // сколько терпим без ответа датчика
#define SAVE_DELAY_MS     1500UL       // отложенная запись EEPROM (антиизнос)
#define AP_BOOT_DELAY_MS 15000UL       // даём домашней сети 15 с, потом поднимаем точку доступа
#define AP_WINDOW_MS    600000UL       // сколько точка доступа живёт после включения

// ------------------------------------------------------------------ настройки
struct __attribute__((packed)) Settings {
  uint32_t magic;
  uint16_t version;
  uint8_t  mode;          // MODE_OFF / MODE_HEAT
  uint8_t  frost;         // НЕ ИСПОЛЬЗУЕТСЯ (оставлено ради совместимости EEPROM)
  float    target;        // °C
  float    hysteresis;    // °C
  float    offset;        // °C
  float    frostTemp;     // НЕ ИСПОЛЬЗУЕТСЯ (оставлено ради совместимости EEPROM)
  uint16_t minOnSec;
  uint16_t minOffSec;
  char     ssid[33];
  char     pass[65];
  uint16_t pad;           // выравнивание до 128 байт (EEPROM пишет блоками по 4)
};

Settings cfg;

OneWire           oneWire(PIN_ONEWIRE);
DallasTemperature sensors(&oneWire);
ESP8266WebServer  server(80);

// ------------------------------------------------------------------ состояние
bool     relayOn       = false;
bool     sensorOk      = false;
float    tempC         = NAN;
uint32_t lastSwitchMs  = 0;
uint32_t bootMs        = 0;
uint32_t lastGoodMs    = 0;
uint32_t restartAt     = 0;
bool     savePending   = false;
uint32_t saveAt        = 0;
uint32_t lastWifiTry   = 0;
uint32_t wifiTrialAt   = 0;      // если AP+STA не смог подключиться — перезагрузимся в чистый STA
bool     apStarted     = false;
char     apNameBuf[33] = "";
uint32_t apAt          = 0;      // отложенное включение точки доступа по кнопке
uint32_t apUntil       = 0;      // когда гасить точку доступа (0 = не гасить)
bool     apBootDone    = false;
bool     servicesReady = false;
bool     otaEnabled    = false;
uint32_t lastScanMs    = 0;

bool     conversionPending = false;
uint32_t conversionStart   = 0;
uint32_t measureAt         = 0;

// ------------------------------------------------------------------- утилиты
static inline bool timeAfter(uint32_t now, uint32_t t) { return (int32_t)(now - t) >= 0; }

static inline float clampf(float v, float lo, float hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

static void copyStr(char *dst, size_t dstSize, const String &src) {
  memset(dst, 0, dstSize);
  size_t n = src.length();
  if (n > dstSize - 1) n = dstSize - 1;
  memcpy(dst, src.c_str(), n);
}

// ------------------------------------------------------------------ EEPROM
void saveSettings() {
  cfg.magic   = CFG_MAGIC;
  cfg.version = CFG_VERSION;
  EEPROM.put(0, cfg);
  EEPROM.commit();
  Serial.println(F("[cfg] сохранено"));
}

void loadSettings() {
  EEPROM.begin(sizeof(Settings));
  EEPROM.get(0, cfg);

  if (cfg.magic != CFG_MAGIC || cfg.version != CFG_VERSION) {
    Serial.println(F("[cfg] EEPROM пустая -> значения по умолчанию"));
    memset(&cfg, 0, sizeof(cfg));
    cfg.magic       = CFG_MAGIC;
    cfg.version     = CFG_VERSION;
    cfg.mode        = MODE_HEAT;
    cfg.frost       = 0;
    cfg.target      = DEF_TARGET;
    cfg.hysteresis  = DEF_HYST;
    cfg.offset      = DEF_OFFSET;
    cfg.frostTemp   = DEF_FROST_TEMP;
    cfg.minOnSec    = DEF_MIN_ON_SEC;
    cfg.minOffSec   = DEF_MIN_OFF_SEC;
    copyStr(cfg.ssid, sizeof(cfg.ssid), String(WIFI_SSID));
    copyStr(cfg.pass, sizeof(cfg.pass), String(WIFI_PASS));
    saveSettings();
    return;
  }

  cfg.ssid[sizeof(cfg.ssid) - 1] = 0;
  cfg.pass[sizeof(cfg.pass) - 1] = 0;

  // страховка от мусора в EEPROM
  if (cfg.mode > MODE_HEAT) cfg.mode = MODE_HEAT;
  cfg.frost      = cfg.frost ? 1 : 0;
  cfg.target     = clampf(cfg.target, TEMP_MIN, TEMP_MAX);
  cfg.hysteresis = clampf(cfg.hysteresis, HYST_MIN, HYST_MAX);
  cfg.offset     = clampf(cfg.offset, OFFSET_MIN, OFFSET_MAX);
  cfg.frostTemp  = clampf(cfg.frostTemp, FROST_MIN, FROST_MAX);
  if (cfg.minOnSec  > MIN_ON_MAX)  cfg.minOnSec  = DEF_MIN_ON_SEC;
  if (cfg.minOffSec > MIN_OFF_MAX) cfg.minOffSec = DEF_MIN_OFF_SEC;
}

void scheduleSave() {
  savePending = true;
  saveAt      = millis() + SAVE_DELAY_MS;
}

// -------------------------------------------------------------------- реле
void setRelay(bool on) {
  if (on == relayOn) return;
  relayOn = on;
  digitalWrite(PIN_RELAY, on ? RELAY_ON_LEVEL : !RELAY_ON_LEVEL);
  lastSwitchMs = millis();
  Serial.printf("[relay] %s\n", on ? "ВКЛ" : "ВЫКЛ");
}

// --------------------------------------------------------------- 1-Wire
void sensorTick(uint32_t now) {
  if (conversionPending) {
    if (timeAfter(now, conversionStart + CONV_TIME_MS)) {
      conversionPending = false;
      int n = sensors.getDeviceCount();
      if (n == 0) {
        Serial.println(F("[ds] датчик не найден"));
        lastScanMs = now;                 // не долбим шину поиском каждую секунду
      } else {
        float t = sensors.getTempCByIndex(0);
        if (t == DEVICE_DISCONNECTED_C || t < -55.0f || t > 125.0f) {
          Serial.println(F("[ds] ошибка чтения"));
        } else {
          tempC      = t + cfg.offset;
          sensorOk   = true;
          lastGoodMs = now;
        }
      }
    }
    return;
  }

  // если датчик пропал — раз в 10 с пробуем найти его снова
  if (sensors.getDeviceCount() == 0) {
    if (!timeAfter(now, lastScanMs + MEASURE_PERIOD)) return;
    lastScanMs = now;
    sensors.begin();
    if (sensors.getDeviceCount() == 0) return;
  }

  // если датчик молчит слишком долго — считаем, что данных нет
  if (sensorOk && !timeAfter(lastGoodMs + SENSOR_LOST_MS, now)) sensorOk = false;

  if (!timeAfter(now, measureAt + MEASURE_PERIOD)) return;
  measureAt = now;
  sensors.requestTemperatures();
  conversionPending = true;
  conversionStart   = now;
}

// ------------------------------------------------------------- управление
void controlTick(uint32_t now) {
  // нет данных о температуре — греем? нет. Лучше прохладно, чем жарко.
  if (!sensorOk || isnan(tempC)) {
    setRelay(false);
    return;
  }

  bool wantHeat = false;
  bool wantIdle = false;

  if (cfg.mode == MODE_HEAT) {
    wantHeat = (tempC <= cfg.target - cfg.hysteresis * 0.5f);
    wantIdle = (tempC >= cfg.target + cfg.hysteresis * 0.5f);
  } else {
    // режим «Выключено»: реле всегда обесточено
    wantIdle = true;
  }

  uint32_t sinceSwitch = now - lastSwitchMs;

  if (relayOn) {
    if (wantIdle && sinceSwitch >= (uint32_t)cfg.minOnSec * 1000UL) setRelay(false);
  } else {
    if (wantHeat && sinceSwitch >= (uint32_t)cfg.minOffSec * 1000UL) setRelay(true);
  }
}

// ------------------------------------------------------------------- Wi-Fi
static void makeApName(char *buf, size_t n) {
  snprintf(buf, n, "Termostat-%04X", (unsigned)(ESP.getChipId() & 0xFFFF));
}

void startAP() {
  if (apStarted) return;
  apStarted = true;
  makeApName(apNameBuf, sizeof(apNameBuf));
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(apNameBuf, AP_PASSWORD);
  Serial.printf("[wifi] точка доступа %s / %s\n", apNameBuf, AP_PASSWORD);
}

void stopAP() {
  if (!apStarted) return;
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  apStarted = false;
  apUntil   = 0;
  Serial.println(F("[wifi] точка доступа выключена"));
}

void netTick(uint32_t now) {
  // точка доступа по кнопке со страницы
  if (apAt && timeAfter(now, apAt)) {
    apAt = 0;
    if (!apStarted) { startAP(); apUntil = now + AP_WINDOW_MS; }
  }

  // после каждого включения показываем точку доступа 10 минут:
  // так адрес видно, даже если нет доступа к роутеру
  if (!apBootDone && timeAfter(now, bootMs + AP_BOOT_DELAY_MS)) {
    apBootDone = true;
    if (!apStarted && cfg.ssid[0] != 0) { startAP(); apUntil = now + AP_WINDOW_MS; }
  }

  // гасим её, когда всё хорошо и время вышло
  if (apStarted && apUntil && timeAfter(now, apUntil) && WiFi.status() == WL_CONNECTED) stopAP();

  if (cfg.ssid[0] == 0) {
    if (!apStarted) startAP();
    return;
  }

  if (WiFi.status() == WL_CONNECTED) {
    wifiTrialAt = 0;                 // подключились — перезагрузка не нужна
    if (!servicesReady) {
      servicesReady = true;
      Serial.printf("[wifi] %s, IP %s\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
      MDNS.begin(DEVICE_HOSTNAME);
      MDNS.addService("http", "tcp", 80);
      ArduinoOTA.setHostname(DEVICE_HOSTNAME);
      if (strlen(OTA_PASSWORD) > 0) ArduinoOTA.setPassword(OTA_PASSWORD);
      ArduinoOTA.begin();
      otaEnabled = true;
    }
    return;
  }

  // новая сеть не подхватилась в режиме AP+STA — перезагружаемся в чистый STA
  if (wifiTrialAt && timeAfter(now, wifiTrialAt)) {
    wifiTrialAt = 0;
    Serial.println(F("[wifi] AP+STA не подключился, перезагрузка"));
    restartAt = now + 100;
    return;
  }

  if (timeAfter(now, lastWifiTry + 20000UL)) {
    lastWifiTry = now;
    WiFi.begin(cfg.ssid, cfg.pass);
  }
}

// ------------------------------------------------------------------ HTTP
void sendStateJson() {
  String j;
  j.reserve(460);
  j += F("{\"t\":");
  if (sensorOk && !isnan(tempC)) j += String(tempC, 2); else j += F("null");
  j += F(",\"target\":");   j += String(cfg.target, 1);
  j += F(",\"hyst\":");     j += String(cfg.hysteresis, 2);
  j += F(",\"minon\":");    j += String(cfg.minOnSec);
  j += F(",\"minoff\":");   j += String(cfg.minOffSec);
  j += F(",\"offset\":");   j += String(cfg.offset, 2);
  j += F(",\"mode\":");     j += String(cfg.mode);
  j += F(",\"relay\":");    j += String(relayOn ? 1 : 0);
  j += F(",\"sensor\":");   j += String(sensorOk ? 1 : 0);
  j += F(",\"ap\":");       j += String(apStarted ? 1 : 0);
  j += F(",\"apssid\":\""); j += (apStarted ? apNameBuf : ""); j += '"';
  j += F(",\"appass\":\""); j += (apStarted ? AP_PASSWORD : ""); j += '"';
  j += F(",\"rssi\":");     j += String(WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0);
  j += F(",\"ssid\":\"");   j += (WiFi.status() == WL_CONNECTED ? WiFi.SSID() : cfg.ssid); j += '"';
  j += F(",\"ip\":\"");     j += (WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString()
                                                              : WiFi.softAPIP().toString()); j += '"';
  j += F(",\"up\":");       j += String((millis() - bootMs) / 1000UL);
  j += F(",\"up_since\":"); j += String((uint32_t)((lastSwitchMs - bootMs) / 1000UL));
  j += F(",\"ver\":\"");    j += F(FW_VERSION); j += '"';
  j += F(",\"min_on_left\":");  j += String(relayOn  ? max(0L, (long)cfg.minOnSec  - (long)((millis() - lastSwitchMs) / 1000UL)) : 0);
  j += F(",\"min_off_left\":"); j += String(!relayOn ? max(0L, (long)cfg.minOffSec - (long)((millis() - lastSwitchMs) / 1000UL)) : 0);
  j += '}';
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

void handleRoot() {
  server.sendHeader("Cache-Control", "no-store, max-age=0");
  server.send_P(200, "text/html", INDEX_HTML);
}

void handleSet() {
  if (server.hasArg("target")) {
    float v = server.arg("target").toFloat();
    if (v >= TEMP_MIN && v <= TEMP_MAX) { cfg.target = v; scheduleSave(); }
  }
  if (server.hasArg("hyst")) {
    float v = server.arg("hyst").toFloat();
    if (v >= HYST_MIN && v <= HYST_MAX) { cfg.hysteresis = v; scheduleSave(); }
  }
  if (server.hasArg("minon")) {
    long v = server.arg("minon").toInt();
    if (v >= 0 && v <= MIN_ON_MAX) { cfg.minOnSec = (uint16_t)v; scheduleSave(); }
  }
  if (server.hasArg("minoff")) {
    long v = server.arg("minoff").toInt();
    if (v >= 0 && v <= MIN_OFF_MAX) { cfg.minOffSec = (uint16_t)v; scheduleSave(); }
  }
  if (server.hasArg("offset")) {
    float v = server.arg("offset").toFloat();
    if (v >= OFFSET_MIN && v <= OFFSET_MAX) { cfg.offset = v; scheduleSave(); }
  }
  if (server.hasArg("mode")) {
    int m = server.arg("mode").toInt();
    if (m == MODE_OFF || m == MODE_HEAT) {
      if (cfg.mode != m && m == MODE_OFF) setRelay(false);
      cfg.mode = (uint8_t)m;
      scheduleSave();
    }
  }
  controlTick(millis());
  sendStateJson();
}

void handleWifi() {
  if (!server.hasArg("ssid")) {
    server.send(400, "application/json", "{\"ok\":0,\"err\":\"no ssid\"}");
    return;
  }
  String ssid = server.arg("ssid");
  String pass = server.hasArg("pass") ? server.arg("pass") : String("");
  ssid.trim();
  if (ssid.length() == 0 || ssid.length() > 32 || pass.length() > 63) {
    server.send(400, "application/json", "{\"ok\":0,\"err\":\"bad params\"}");
    return;
  }
  copyStr(cfg.ssid, sizeof(cfg.ssid), ssid);
  copyStr(cfg.pass, sizeof(cfg.pass), pass);
  saveSettings();

  // применяем на ходу, без перезагрузки: точка доступа остаётся живой,
  // поэтому страница успевает показать новый IP, а не «умирает»
  WiFi.disconnect();
  WiFi.begin(cfg.ssid, cfg.pass);
  lastWifiTry = millis();
  // AP+STA на ESP8266 иногда не хочет ассоциироваться с роутером.
  // Если за 25 секунд не получилось — перезагрузимся и попробуем в чистом STA.
  wifiTrialAt = millis() + 25000UL;

  server.send(200, "application/json", "{\"ok\":1}");
}

void handleScan() {
  // блокирует примерно на 2 секунды — только по кнопке в интерфейсе
  int n = WiFi.scanNetworks();
  String j = "[";
  bool first = true;
  for (int i = 0; i < n && i < 12; i++) {
    String s = WiFi.SSID(i);
    s.replace("\"", "'");
    if (s.length() == 0) continue;
    if (!first) j += ',';
    first = false;
    j += F("{\"n\":\"");
    j += s;
    j += F("\",\"r\":");
    j += String(WiFi.RSSI(i));
    j += F(",\"e\":");
    j += String(WiFi.encryptionType(i) == ENC_TYPE_NONE ? 0 : 1);
    j += '}';
  }
  j += ']';
  WiFi.scanDelete();
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

// включить точку доступа, не теряя домашнюю сеть
void handleApMode() {
  char name[33];
  makeApName(name, sizeof(name));

  // сначала отвечаем: переключение в AP+STA может на миг оборвать связь
  String j = F("{\"ok\":1,\"apssid\":\"");
  j += name;
  j += F("\",\"appass\":\"");
  j += AP_PASSWORD;
  j += F("\",\"apip\":\"192.168.4.1\"}");
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);

  if (!apStarted) {
    strncpy(apNameBuf, name, sizeof(apNameBuf) - 1);
    apAt = millis() + 400;
  }
}

// забыть домашнюю сеть: после перезагрузки устройство сразу поднимет точку доступа
void handleForgetWifi() {
  cfg.ssid[0] = 0;
  cfg.pass[0] = 0;
  saveSettings();
  server.send(200, "application/json", "{\"ok\":1}");
  restartAt = millis() + 1000;
}

void handleReboot() {
  server.send(200, "application/json", "{\"ok\":1}");
  restartAt = millis() + 800;
}

void handleNotFound() {
  // если включена точка доступа — уводим любой запрос на страницу
  if (apStarted) {
    server.sendHeader("Location", "/", true);
    server.send(302, "text/plain", "");
    return;
  }
  server.send(404, "text/plain", "Not found");
}

// ------------------------------------------------------------------- setup
void setup() {
  // первым делом гасим реле: при старте GPIO0 подтянут вверх и реле кратко щёлкает
  pinMode(PIN_RELAY, OUTPUT);
  digitalWrite(PIN_RELAY, !RELAY_ON_LEVEL);

#if PIN_ONEWIRE == 3
  // GPIO3 — это RXD. Если отдать его UART, 1-Wire на нём работать не будет,
  // поэтому включаем UART только на передачу: логи идут по TX (GPIO1).
  Serial.begin(115200, SERIAL_8N1, SERIAL_TX_ONLY);
#else
  Serial.begin(115200);
#endif
  Serial.println();
  Serial.printf("\nТермостат v%s\n", FW_VERSION);

  bootMs       = millis();
  lastSwitchMs = bootMs;

  loadSettings();

  sensors.begin();
  sensors.setWaitForConversion(false);
  sensors.setResolution(11);          // 0.125 °C, преобразование ~375 мс
  lastScanMs = millis();
  Serial.printf("[ds] найдено датчиков: %d\n", sensors.getDeviceCount());

  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  WiFi.mode(WIFI_STA);
  WiFi.hostname(DEVICE_HOSTNAME);
  WiFi.begin(cfg.ssid, cfg.pass);
  lastWifiTry = millis();

  server.on("/",           HTTP_GET,  handleRoot);
  server.on("/api/state",  HTTP_GET,  sendStateJson);
  server.on("/api/set",    HTTP_GET,  handleSet);
  server.on("/api/wifi",   HTTP_GET,  handleWifi);
  server.on("/api/scan",   HTTP_GET,  handleScan);
  server.on("/api/apmode", HTTP_GET,  handleApMode);
  server.on("/api/forget", HTTP_GET,  handleForgetWifi);
  server.on("/api/reboot", HTTP_GET,  handleReboot);
  server.onNotFound(handleNotFound);
  server.begin();
}

// -------------------------------------------------------------------- loop
void loop() {
  uint32_t now = millis();

  if (restartAt && timeAfter(now, restartAt)) {
    Serial.println(F("[sys] перезагрузка"));
    delay(100);
    ESP.restart();
  }
  if (savePending && timeAfter(now, saveAt)) {
    savePending = false;
    saveSettings();
  }

  if (otaEnabled) ArduinoOTA.handle();
  server.handleClient();
  if (servicesReady) MDNS.update();

  sensorTick(now);
  controlTick(now);
  netTick(now);

  // лог раз в 5 минут, чтобы не засорять UART
  static uint32_t lastLog = 0;
  if (timeAfter(now, lastLog + 300000UL)) {
    lastLog = now;
    Serial.printf("[stat] T=%.1f уставка=%.1f режим=%d реле=%d rssi=%d up=%lus\n",
                  sensorOk ? tempC : -99.0f, cfg.target, cfg.mode, relayOn,
                  WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0,
                  (millis() - bootMs) / 1000UL);
  }

  yield();
}
