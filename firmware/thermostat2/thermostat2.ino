/*
 * ============================================================================
 *  Термостат v2 — несколько блоков, связь по Wi-Fi (UDP broadcast)
 *
 *  Роль задаётся в config.h (ROLE) или ключом сборки -DROLE=2 / -DROLE=3.
 *
 *  ROLE_SENSOR — основной блок в комнате:
 *      читает DS18B20 и внешние датчики, считает гистерезис и
 *      антициклирование, шлёт реле команду ON/OFF (TS1), держит
 *      основную страницу с настройками.
 *
 *  ROLE_RELAY — у котла:
 *      слушает UDP, щёлкает реле, отвечает ACK.
 *      Нет команд 5 минут -> реле выключается (сторожевой таймер).
 *
 *  ROLE_REMOTE — дополнительный датчик:
 *      только DS18B20 и Wi-Fi, раз в 10 с шлёт температуру основному (TS2).
 *
 *  Пакеты (текст):
 *      датчик -> реле:     TS1 <токен> ON|OFF <температура>
 *      реле -> датчик:     TS1 <токен> ACK <0|1> 0
 *      REMOTE -> основной: TS2 <токен> T <chipId hex> <температура>
 *
 *  Плата: Generic ESP8266 Module, Flash 1MB (FS:64KB OTA:~470KB)
 * ============================================================================
 */

#include "config.h"

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <ArduinoOTA.h>
#include <EEPROM.h>
#include <WiFiUdp.h>
#include <math.h>
#include <time.h>

#if ROLE != ROLE_RELAY
  #include <OneWire.h>
  #include <DallasTemperature.h>
#endif

#include "webui.h"

// ---------------------------------------------------------------- константы
#define CFG_MAGIC    0x54534D31UL      // "TSM1"
#define CFG_VERSION  1
#define OVR_MARK     0x4F              // маркер: поля оверрайда в EEPROM инициализированы
#define MULTI_MARK   0x4D              // маркер: поля нескольких датчиков инициализированы
#define TENTH_MARK   0x54              // маркер: точность 0.1 °C и «выкл» в расписании
#define MODE_OFF     0
#define MODE_HEAT    1

#define MEASURE_PERIOD   10000UL       // опрос датчика
#define CONV_TIME_MS      800UL        // время преобразования DS18B20
#define SENSOR_LOST_MS   45000UL       // сколько терпим без данных
#define SAVE_DELAY_MS     1500UL       // отложенная запись EEPROM
#define AP_BOOT_DELAY_MS 15000UL       // точка доступа после включения
#if ROLE != ROLE_RELAY
  #define AP_WINDOW_MS  180000UL       // датчик: 3 минуты — меньше маяков, меньше нагрева рядом с DS18B20
#else
  #define AP_WINDOW_MS  600000UL       // реле: 10 минут — удобнее для OTA у котла
#endif

// ------------------------------------------------------------------ настройки
// Раскладка намеренно совместима с v1 и первой версией v2:
// новые поля добавлены в конец, старые байты не сдвигаются.

struct __attribute__((packed)) SchedDay {
  uint8_t  n;                         // сколько событий (0..MAX_EVENTS)
  uint16_t minute[MAX_EVENTS];        // минуты от начала суток
  uint8_t  tempHalf[MAX_EVENTS];      // температура в половинных градусах (10..60)
};

// Внешний датчик: chipId и имя, заданное на основном блоке
struct __attribute__((packed)) SensorCfg {
  uint32_t id;                        // 0 = слот пуст
  char     name[NAME_MAX + 1];
};

struct __attribute__((packed)) Settings {
  uint32_t magic;
  uint16_t version;
  uint8_t  mode;            // MODE_OFF / MODE_HEAT
  uint8_t  unusedFrost;     // не используется
  float    target;          // °C
  float    hysteresis;      // °C
  float    offset;          // °C
  float    unusedFrostTemp; // не используется
  uint16_t minOnSec;
  uint16_t minOffSec;
  char     ssid[33];
  char     pass[65];
  uint16_t pad;
  char     token[17];       // общий секрет с другой платой
  uint8_t  pad2[3];
  // --- расписание ---
  uint8_t  schedEnabled;
  uint8_t  schedValid;
  SchedDay sched[7];
  // --- временный оверрайд уставки (добавлен в конец, старые байты не сдвинуты) ---
  uint8_t  ovrActive;       // 1 = действует
  uint8_t  ovrTargetHalf;   // температура ×2 (10..60)
  uint8_t  ovrMark;         // OVR_MARK
  uint8_t  ovrPad;
  uint32_t ovrUntil;        // epoch окончания, 0 = бессрочно
  // --- несколько датчиков (добавлено в конец, старые байты не сдвинуты) ---
  uint8_t  multiMark;       // MULTI_MARK
  uint8_t  srcKind;         // 0 = локальный, 1 = внешний
  uint8_t  srcPad[2];
  uint32_t srcId;           // chipId выбранного внешнего датчика
  char     localName[NAME_MAX + 1];
  SensorCfg sens[MAX_REMOTES];
  // --- точность 0.1 °C и «выкл» в расписании (добавлено в конец) ---
  uint8_t  tenthMark;       // TENTH_MARK
  uint8_t  tenthPad;
  uint16_t schedT10[7][MAX_EVENTS]; // температура ×10; 0 = выключено
  int16_t  ovrTarget10;     // температура оверрайда ×10
};

Settings cfg;

ESP8266WebServer server(80);
WiFiUDP          udp;

// ---------------------------------------------------------------- состояние
bool     apStarted     = false;
bool     apBootDone    = false;
bool     servicesReady = false;
bool     otaEnabled    = false;
char     apNameBuf[33] = "";
char     devHost[24]   = "";      // hostname: termostat / rele / datchik-XXXX
uint32_t apAt          = 0;
uint32_t apUntil       = 0;
uint32_t bootMs        = 0;
uint32_t restartAt     = 0;
uint32_t saveAt        = 0;
bool     savePending   = false;
uint32_t lastWifiTry   = 0;
uint32_t wifiTrialAt   = 0;

#if ROLE != ROLE_RELAY
// ---------------------------------------------------------- здоровье сети
// На ESP8266 смена режима Wi-Fi (STA ↔ AP_STA) может закрыть сокеты: приём
// молча умирает, а отправка продолжает работать (beginPacket создаёт сокет
// заново и привязывается к случайному порту). Поэтому после каждого
// переключения режима сокеты перепривязываются, а «ослепший» приём лечится
// перепривязкой по таймеру.
bool     udpReady    = false;   // удалось ли привязать UDP 4210
bool     everRx      = false;   // был ли хоть один входящий пакет с загрузки
uint32_t lastRxMs    = 0;       // когда последний раз что-то приняли
uint32_t netRetryAt  = 0;       // следующая попытка привязки
uint8_t  netRebinds  = 0;       // сколько раз перепривязывали подряд

static void bindSockets() {
  udp.stop();
  udpReady = udp.begin(UDP_PORT);
  server.begin();               // повторный begin пересоздаёт слушающий сокет
  Serial.printf("[net] сокеты: udp=%d, heap=%u\n", udpReady ? 1 : 0, ESP.getFreeHeap());
}
#endif

bool     relayOn       = false;   // текущее состояние реле (для обеих ролей)

#if ROLE != ROLE_RELAY
  OneWire           oneWire(PIN_ONEWIRE);
  DallasTemperature sensors(&oneWire);

  bool     sensorOk     = false;
  float    tempC        = NAN;
  uint32_t lastGoodMs   = 0;
  uint32_t lastScanMs   = 0;
  uint32_t measureAt    = 0;
  uint32_t convStart    = 0;
  bool     convPending  = false;
#endif

#if ROLE == ROLE_SENSOR
  uint32_t lastSwitchMs = 0;
  uint32_t lastSendMs   = 0;
  uint32_t lastAckMs    = 0;
  bool     sentOnce     = false;
  bool     sentHeat     = false;
  bool     remoteRelay  = false;
  float    effTarget    = DEF_TARGET;   // температура с учётом расписания и оверрайда
  bool     effFromSched = false;
  bool     effFromOvr   = false;        // действует временный оверрайд
  bool     effOff       = false;        // по расписанию сейчас «выключено»
  // Внешние датчики: имена в cfg.sens[], свежесть и температура — здесь
  float    sensT[MAX_REMOTES];
  uint32_t sensLast[MAX_REMOTES];
  bool     sensOnline[MAX_REMOTES];     // был ли датчик на связи (для журнала)

  // ------------------------------------------------ журнал и история
#define HIST_NONE (-32768)
#define EV_REBOOT      1
#define EV_RELAY_ON    2
#define EV_RELAY_OFF   3
#define EV_SENSOR_LOST 4
#define EV_SENSOR_OK   5
#define EV_REMOTE_ADD  6
#define EV_SOURCE      7
#define EV_WINDOW_ON   8
#define EV_WINDOW_OFF  9
#define EV_WIFI_ON     10
#define EV_WIFI_OFF    11

  struct __attribute__((packed)) EventRec {
    uint32_t ms;      // millis() на момент события
    uint32_t at;      // epoch события (0, если время ещё не синхронизировано)
    int16_t  t10;     // температура ×10 или HIST_NONE
    uint8_t  code;
    uint8_t  arg;     // слот датчика + 1 (0 = локальный/нет)
  };

  EventRec events[LOG_SIZE];
  uint8_t  evPos   = 0;
  uint8_t  evCount = 0;
  bool     logTimeBackfilled = false;  // старые записи получили epoch после NTP

  int16_t  hist[HIST_SIZE];      // температура ×10 по минутам, HIST_NONE = нет данных
  uint16_t histPos = 0;
  uint32_t histAt  = 0;
  uint32_t histSrc = 0xFFFFFFFF; // какой источник записан (0 = локальный)
  uint32_t windowUntil = 0;      // пауза «открыто окно» до millis()

  // Точки графика с фиксированной сеткой 5 минут от первого измерения.
  // В отличие от hist[] они не сдвигаются каждую минуту.
  int16_t  graph[GRAPH_SIZE];
  uint16_t graphPos   = 0;       // следующий индекс записи
  uint16_t graphCount = 0;       // сколько точек уже накоплено (0..288)
  uint32_t graphAt    = 0;       // millis следующей 5-минутной точки
  uint32_t graphFirstMs = 0;     // millis первой точки (для точного epoch)
  uint32_t graphStart = 0;       // epoch первой (самой старой) точки

  static void logAdd(uint8_t code, float t, uint8_t arg = 0) {
    EventRec &e = events[evPos];
    uint32_t nowE = (uint32_t)time(nullptr);
    e.ms   = millis();
    e.at   = (nowE > 1600000000UL) ? nowE : 0;   // точное время события
    e.code = code;
    e.arg  = arg;
    e.t10  = isnan(t) ? HIST_NONE : (int16_t)lroundf(t * 10);
    evPos  = (evPos + 1) % LOG_SIZE;
    if (evCount < LOG_SIZE) evCount++;
  }

  // Когда NTP впервые синхронизировался, проставляем время и старым записям
  static void logBackfillTime() {
    if (logTimeBackfilled) return;
    uint32_t nowE = (uint32_t)time(nullptr);
    if (nowE < 1600000000UL) return;
    for (int k = 0; k < evCount; k++) {
      int idx = (evPos + LOG_SIZE - 1 - k) % LOG_SIZE;
      EventRec &e = events[idx];
      if (!e.at) e.at = nowE - (millis() - e.ms) / 1000UL;
    }
    logTimeBackfilled = true;
  }
#elif ROLE == ROLE_RELAY
  uint32_t lastCmdMs    = 0;
  float    remoteTemp   = NAN;
  char     lastCmdTxt[8] = "—";
#elif ROLE == ROLE_REMOTE
  uint32_t lastRemoteSendMs = 0;
#endif

// ------------------------------------------------------------------- утилиты
static inline bool timeAfter(uint32_t now, uint32_t t) { return (int32_t)(now - t) >= 0; }
static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

static void copyStr(char *dst, size_t dstSize, const String &src) {
  memset(dst, 0, dstSize);
  size_t n = src.length();
  if (n > dstSize - 1) n = dstSize - 1;
  memcpy(dst, src.c_str(), n);
}

static bool validToken(const char *s) {
  size_t n = strlen(s);
  if (n < 4 || n > 16) return false;
  for (size_t i = 0; i < n; i++) {
    char c = s[i];
    if (!(isalnum((unsigned char)c) || c == '-' || c == '_')) return false;
  }
  return true;
}

// ------------------------------------------------------- время и расписание
static bool timeSynced() { return time(nullptr) > 1600000000; }

// 0 = понедельник ... 6 = воскресенье
static bool getLocalTime(int &wd, int &hour, int &minute) {
  time_t utc = time(nullptr);
  if (utc < 1600000000) return false;
  time_t local = utc + TZ_OFFSET_SEC;
  struct tm t;
  gmtime_r(&local, &t);
  wd     = (t.tm_wday + 6) % 7;
  hour   = t.tm_hour;
  minute = t.tm_min;
  return true;
}

#if ROLE == ROLE_SENSOR
void scheduleSave();          // определена ниже
static float sourceTemp(uint32_t now, bool &fallback);   // определена ниже

// ближайшее событие расписания в epoch; 0 — событий нет
static uint32_t nextEventEpoch(int wd, int h, int m) {
  uint32_t nowE = (uint32_t)time(nullptr);
  uint32_t minStart = nowE - (nowE % 60);   // начало текущей минуты
  int nowMin = h * 60 + m;
  SchedDay &d = cfg.sched[wd];
  for (int i = 0; i < d.n; i++)
    if (d.minute[i] > nowMin)
      return minStart + (uint32_t)(d.minute[i] - nowMin) * 60UL;
  for (int k = 1; k <= 7; k++) {
    int day = (wd + k) % 7;
    if (cfg.sched[day].n > 0) {
      int mins = k * 1440 - nowMin + cfg.sched[day].minute[0];
      return minStart + (uint32_t)mins * 60UL;
    }
  }
  return 0;
}

// какое событие расписания действует сейчас.
// Если сегодня уже было событие — последнее из них. Если сегодня события есть,
// но сейчас раньше первого — берём последнее событие предыдущего дня с
// событиями (ночная температура тянется через полночь). Если на сегодня
// событий нет — false (действует обычная уставка).
static bool currentSchedEvent(int wd, int nowMin, int &outDay, int &outIdx) {
  SchedDay &today = cfg.sched[wd];
  if (today.n == 0) return false;
  int idx = -1;
  for (int i = 0; i < today.n; i++) if (today.minute[i] <= nowMin) idx = i;
  if (idx >= 0) { outDay = wd; outIdx = idx; return true; }
  for (int k = 1; k <= 6; k++) {
    int day = (wd - k + 7) % 7;
    if (cfg.sched[day].n > 0) {
      outDay = day;
      outIdx = cfg.sched[day].n - 1;
      return true;
    }
  }
  return false;
}

// какая температура должна быть сейчас: оверрайд важнее расписания
static void recomputeTarget() {
  int wd, h, m;
  bool haveTime = getLocalTime(wd, h, m);

  // оверрайд истекает по часам; без синхронизированного времени он не действует
  if (cfg.ovrActive && haveTime && cfg.ovrUntil &&
      (uint32_t)time(nullptr) >= cfg.ovrUntil) {
    cfg.ovrActive = 0;
    scheduleSave();
  }

  if (cfg.ovrActive && haveTime) {
    effTarget    = cfg.ovrTarget10 / 10.0f;
    effFromSched = false;
    effFromOvr   = true;
    effOff       = false;
    return;
  }

  effFromOvr = false;
  effOff     = false;
  if (cfg.schedEnabled && haveTime) {
    int sd, si;
    if (currentSchedEvent(wd, h * 60 + m, sd, si)) {
      uint16_t t10 = cfg.schedT10[sd][si];
      effFromSched  = true;
      if (t10 == 0) {                 // событие «выключено»
        effOff    = true;
        effTarget = cfg.target;
      } else {
        effTarget = t10 / 10.0f;
      }
      return;
    }
  }
  effTarget    = cfg.target;
  effFromSched = false;
}
#endif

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
    cfg.magic      = CFG_MAGIC;
    cfg.version    = CFG_VERSION;
    cfg.mode       = MODE_HEAT;
    cfg.target     = DEF_TARGET;
    cfg.hysteresis = DEF_HYST;
    cfg.offset     = DEF_OFFSET;
    cfg.minOnSec   = DEF_MIN_ON_SEC;
    cfg.minOffSec  = DEF_MIN_OFF_SEC;
    copyStr(cfg.ssid, sizeof(cfg.ssid), String(WIFI_SSID));
    copyStr(cfg.pass, sizeof(cfg.pass), String(WIFI_PASS));
    copyStr(cfg.token, sizeof(cfg.token), String(TS_TOKEN));
    // не выходим: общая проверка ниже заполнит расписание и сохранит всё разом
  }

  cfg.ssid[sizeof(cfg.ssid) - 1] = 0;
  cfg.pass[sizeof(cfg.pass) - 1] = 0;
  cfg.token[sizeof(cfg.token) - 1] = 0;

  if (cfg.mode > MODE_HEAT) cfg.mode = MODE_HEAT;
  cfg.target     = clampf(cfg.target, TEMP_MIN, TEMP_MAX);
  cfg.hysteresis = clampf(cfg.hysteresis, HYST_MIN, HYST_MAX);
  cfg.offset     = clampf(cfg.offset, OFFSET_MIN, OFFSET_MAX);
  if (cfg.minOnSec  > MIN_ON_MAX)  cfg.minOnSec  = DEF_MIN_ON_SEC;
  if (cfg.minOffSec > MIN_OFF_MAX) cfg.minOffSec = DEF_MIN_OFF_SEC;

  // токен мог остаться от старой прошивки (мусор во флеше) — тогда берём из config.h
  if (!validToken(cfg.token)) copyStr(cfg.token, sizeof(cfg.token), String(TS_TOKEN));

  // расписание: при первом запуске после обновления заполняем значением по умолчанию
  if (cfg.schedValid != 1) {
    cfg.schedEnabled = 0;
    cfg.schedValid   = 1;
    for (int d = 0; d < 7; d++) {
      cfg.sched[d].n = 1;
      cfg.sched[d].minute[0]   = 0;
      cfg.sched[d].tempHalf[0] = (uint8_t)lroundf(DEF_TARGET * 2);
    }
    saveSettings();
  } else {
    cfg.schedEnabled = cfg.schedEnabled ? 1 : 0;
    for (int d = 0; d < 7; d++) {
      if (cfg.sched[d].n > MAX_EVENTS) cfg.sched[d].n = 0;
      for (int i = 0; i < cfg.sched[d].n; i++) {
        if (cfg.sched[d].minute[i] >= 1440) cfg.sched[d].minute[i] = 0;
        if (cfg.sched[d].tempHalf[i] < 10 || cfg.sched[d].tempHalf[i] > 60)
          cfg.sched[d].tempHalf[i] = (uint8_t)lroundf(DEF_TARGET * 2);
      }
    }
  }

  // оверрайд: поля добавлены в конец структуры. При первом запуске после
  // обновления во флеше лежит 0xFF — помечаем и обнуляем, настройки не трогаем.
  if (cfg.ovrMark != OVR_MARK) {
    cfg.ovrActive     = 0;
    cfg.ovrTargetHalf = 0;
    cfg.ovrPad        = 0;
    cfg.ovrUntil      = 0;
    cfg.ovrMark       = OVR_MARK;
    saveSettings();
  }
  if (cfg.ovrTargetHalf < (uint8_t)(TEMP_MIN * 2) ||
      cfg.ovrTargetHalf > (uint8_t)(TEMP_MAX * 2)) cfg.ovrActive = 0;

  // несколько датчиков: поля тоже добавлены в конец
  if (cfg.multiMark != MULTI_MARK) {
    cfg.srcKind = 0;
    cfg.srcId   = 0;
    memset(cfg.sens, 0, sizeof(cfg.sens));
    copyStr(cfg.localName, sizeof(cfg.localName), String("Основной"));
    cfg.multiMark = MULTI_MARK;
    saveSettings();
  }
  if (cfg.localName[0] == 0)
    copyStr(cfg.localName, sizeof(cfg.localName), String("Основной"));
  if (cfg.srcKind > 1) cfg.srcKind = 0;

  // точность 0.1 °C: при первом запуске после обновления переносим старые
  // значения (полуградусы) в новые поля, не трогая остальные настройки
  if (cfg.tenthMark != TENTH_MARK) {
    memset(cfg.schedT10, 0, sizeof(cfg.schedT10));
    for (int d = 0; d < 7; d++) {
      for (int i = 0; i < cfg.sched[d].n && i < MAX_EVENTS; i++) {
        uint8_t h = cfg.sched[d].tempHalf[i];
        cfg.schedT10[d][i] = (h >= 10 && h <= 60)
            ? (uint16_t)h * 5
            : (uint16_t)lroundf(DEF_TARGET * 10);
      }
    }
    cfg.ovrTarget10 = 0;
    if (cfg.ovrActive && cfg.ovrTargetHalf >= 10 && cfg.ovrTargetHalf <= 60)
      cfg.ovrTarget10 = (int16_t)cfg.ovrTargetHalf * 5;
    cfg.tenthPad  = 0;
    cfg.tenthMark = TENTH_MARK;
    saveSettings();
  }
  for (int d = 0; d < 7; d++) {
    if (cfg.sched[d].n > MAX_EVENTS) cfg.sched[d].n = 0;
    for (int i = 0; i < MAX_EVENTS; i++) {
      uint16_t t10 = cfg.schedT10[d][i];
      if (t10 != 0 && (t10 < (uint16_t)lroundf(TEMP_MIN * 10) ||
                       t10 > (uint16_t)lroundf(TEMP_MAX * 10))) {
        cfg.schedT10[d][i] = (uint16_t)lroundf(DEF_TARGET * 10);
      }
      if (i >= cfg.sched[d].n) cfg.schedT10[d][i] = 0;
    }
  }
  if (cfg.ovrActive &&
      (cfg.ovrTarget10 < (int16_t)lroundf(TEMP_MIN * 10) ||
       cfg.ovrTarget10 > (int16_t)lroundf(TEMP_MAX * 10))) {
    cfg.ovrActive = 0;
  }
}

void scheduleSave() {
  savePending = true;
  saveAt      = millis() + SAVE_DELAY_MS;
}

// -------------------------------------------------------------------- реле
void setRelay(bool on) {
  if (on == relayOn) return;
  relayOn = on;
#if ROLE == ROLE_RELAY
  // физическое реле есть только у блока у котла;
  // у блока датчика реле на плате всегда обесточено
  digitalWrite(PIN_RELAY, on ? RELAY_ON_LEVEL : !RELAY_ON_LEVEL);
#endif
  Serial.printf("[relay] %s\n", on ? "ВКЛ" : "ВЫКЛ");
#if ROLE == ROLE_SENSOR
  logAdd(on ? EV_RELAY_ON : EV_RELAY_OFF, sensorOk ? tempC : NAN);
#endif
}

#if ROLE == ROLE_SENSOR
void markSwitch() { lastSwitchMs = millis(); }
#endif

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
#if ROLE != ROLE_RELAY
  bindSockets();          // смена режима могла закрыть сокеты — привязываем заново
#endif
}

void stopAP() {
  if (!apStarted) return;
#if ROLE != ROLE_RELAY
  // Режим Wi-Fi не переключаем: wifi_set_opmode рвёт сокеты (HTTP, OTA, UDP).
  // Достаточно погасить точку доступа, оставшись в AP_STA.
  WiFi.softAPdisconnect(false);
  bindSockets();
#else
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
#endif
  apStarted = false;
  apUntil   = 0;
  Serial.println(F("[wifi] точка доступа выключена"));
}

void netTick(uint32_t now) {
#if ROLE == ROLE_SENSOR
  static bool wifiWasUp = false;
  bool wifiUp = (WiFi.status() == WL_CONNECTED);
  if (wifiUp != wifiWasUp) {
    wifiWasUp = wifiUp;
    logAdd(wifiUp ? EV_WIFI_ON : EV_WIFI_OFF, NAN);
  }
#endif

  if (apAt && timeAfter(now, apAt)) {
    apAt = 0;
    if (!apStarted) { startAP(); apUntil = now + AP_WINDOW_MS; }
  }

  if (!apBootDone && timeAfter(now, bootMs + AP_BOOT_DELAY_MS)) {
    apBootDone = true;
    if (!apStarted && cfg.ssid[0] != 0) { startAP(); apUntil = now + AP_WINDOW_MS; }
  }

  if (apStarted && apUntil && timeAfter(now, apUntil) && WiFi.status() == WL_CONNECTED) stopAP();

  if (cfg.ssid[0] == 0) {
    if (!apStarted) startAP();
    return;
  }

  if (WiFi.status() == WL_CONNECTED) {
    wifiTrialAt = 0;
    if (!servicesReady) {
      servicesReady = true;
      Serial.printf("[wifi] %s, IP %s\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
      MDNS.begin(devHost);
      MDNS.addService("http", "tcp", 80);
      configTime(TZ_OFFSET_SEC, 0, NTP_SERVER1, NTP_SERVER2);   // часы из интернета
      ArduinoOTA.setHostname(devHost);
      if (strlen(OTA_PASSWORD) > 0) ArduinoOTA.setPassword(OTA_PASSWORD);
      ArduinoOTA.begin();
      otaEnabled = true;
#if ROLE != ROLE_RELAY
      bindSockets();          // сеть поднялась — привязываем сокеты к рабочему интерфейсу
#endif
    }
    return;
  }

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

// --------------------------------------------------------------------- UDP
static void udpSendBroadcast(const char *msg) {
  if (WiFi.status() != WL_CONNECTED) return;

  IPAddress ip   = WiFi.localIP();
  IPAddress mask = WiFi.subnetMask();
  IPAddress bc;
  for (int i = 0; i < 4; i++) bc[i] = ip[i] | (uint8_t)~mask[i];

  udp.beginPacket(bc, UDP_PORT);          // широковещательный адрес подсети
  udp.write(msg);
  udp.endPacket();

  udp.beginPacket(IPAddress(255, 255, 255, 255), UDP_PORT);  // и общий broadcast
  udp.write(msg);
  udp.endPacket();
}

#if ROLE == ROLE_SENSOR
static void sendCommand(uint32_t now) {
  bool fallback;
  float t = sourceTemp(now, fallback);
  char buf[64];
  snprintf(buf, sizeof(buf), "TS1 %s %s %.2f",
           cfg.token, relayOn ? "ON" : "OFF", isnan(t) ? -99.0f : t);
  udpSendBroadcast(buf);
  lastSendMs = now;
  sentOnce   = true;
  sentHeat   = relayOn;
}

static void handleAck(char *line, uint32_t now) {
  char *tok[6];
  int n = 0;
  for (char *p = strtok(line, " "); p && n < 6; p = strtok(NULL, " ")) tok[n++] = p;
  if (n < 4) return;
  if (strcmp(tok[0], "TS1") || strcmp(tok[1], cfg.token) || strcmp(tok[2], "ACK")) return;
  remoteRelay = (atoi(tok[3]) != 0);
  lastAckMs   = now;
}
#elif ROLE == ROLE_RELAY
static void handleCommand(char *line, IPAddress from, uint16_t fromPort, uint32_t now) {
  char *tok[6];
  int n = 0;
  for (char *p = strtok(line, " "); p && n < 6; p = strtok(NULL, " ")) tok[n++] = p;
  if (n < 3) return;
  if (strcmp(tok[0], "TS1") || strcmp(tok[1], cfg.token)) return;

  bool on = (strcmp(tok[2], "ON") == 0);
  if (!on && strcmp(tok[2], "OFF") != 0) return;   // не ON и не OFF — игнорируем

  if (n >= 4) remoteTemp = atof(tok[3]);

  setRelay(on);
  lastCmdMs = now;                 // именно now из loop(), иначе сторож увидит «будущее»
  strncpy(lastCmdTxt, on ? "ON" : "OFF", sizeof(lastCmdTxt) - 1);

  char ack[64];
  snprintf(ack, sizeof(ack), "TS1 %s ACK %d 0", cfg.token, relayOn ? 1 : 0);
  udp.beginPacket(from, fromPort);
  udp.write(ack);
  udp.endPacket();
}
#endif

#if ROLE == ROLE_SENSOR
// ---------------------------------------------------- внешние датчики (TS2)
static int findSensorSlot(uint32_t id) {
  for (int i = 0; i < MAX_REMOTES; i++) if (cfg.sens[i].id == id) return i;
  return -1;
}

static int ensureSensorSlot(uint32_t id) {
  int i = findSensorSlot(id);
  if (i >= 0) return i;
  for (i = 0; i < MAX_REMOTES; i++) {
    if (cfg.sens[i].id == 0) {
      cfg.sens[i].id = id;
      sensOnline[i] = false;
      char def[NAME_MAX + 1];
      snprintf(def, sizeof(def), "Датчик %04X", (unsigned)(id & 0xFFFF));
      copyStr(cfg.sens[i].name, sizeof(cfg.sens[i].name), String(def));
      logAdd(EV_REMOTE_ADD, NAN, (uint8_t)(i + 1));
      scheduleSave();
      return i;
    }
  }
  return -1;                      // таблица заполнена
}

// Обрезать имя по границе UTF-8, чтобы не разрезать русскую букву
static void copyName(char *dst, size_t n, const String &src) {
  String s = src;
  s.trim();
  if (s.length() > n - 1) {
    size_t cut = n - 1;
    while (cut > 0 && ((unsigned char)s[cut] & 0xC0) == 0x80) cut--;
    s = s.substring(0, cut);
  }
  copyStr(dst, n, s);
}

// Экранирование для JSON: кавычки, слэши и управляющие символы
static void jsonAddEscaped(String &out, const char *s) {
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '\\') { out += '\\'; out += (char)c; }
    else if (c < 0x20) out += ' ';
    else out += (char)c;
  }
}

// TS2 <токен> T <chipId hex> <температура>
static void handleRemoteTemp(char *line, uint32_t now) {
  char *tok[6];
  int n = 0;
  for (char *p = strtok(line, " "); p && n < 6; p = strtok(NULL, " ")) tok[n++] = p;
  if (n < 5) return;
  if (strcmp(tok[0], "TS2") || strcmp(tok[1], cfg.token) || strcmp(tok[2], "T")) return;

  uint32_t id = strtoul(tok[3], nullptr, 16);
  float t = atof(tok[4]);
  if (!id || t < -55.0f || t > 125.0f) return;

  int i = findSensorSlot(id);
  bool known = (i >= 0);
  if (!known) i = ensureSensorSlot(id);
  if (i < 0) return;
  if (known && !sensOnline[i])
    logAdd(EV_SENSOR_OK, t, (uint8_t)(i + 1));   // вернулся после потери/старта
  sensOnline[i] = true;
  sensT[i]    = t;
  sensLast[i] = now;
}

// Проверка потери внешних датчиков (нет пакетов 45 с) — пишем в журнал один раз
static void remoteHealthTick(uint32_t now) {
  for (int i = 0; i < MAX_REMOTES; i++) {
    if (!cfg.sens[i].id || !sensOnline[i]) continue;
    if (!sensLast[i] || timeAfter(now, sensLast[i] + REMOTE_TIMEOUT_MS)) {
      sensOnline[i] = false;
      logAdd(EV_SENSOR_LOST, NAN, (uint8_t)(i + 1));
    }
  }
}
#endif

static void udpTick(uint32_t now) {
  int size = udp.parsePacket();
  while (size > 0) {
    char buf[96];
    int n = udp.read(buf, sizeof(buf) - 1);
    if (n > 0) {
      buf[n] = 0;
#if ROLE == ROLE_SENSOR
      lastRxMs = now;
      everRx   = true;
      netRebinds = 0;        // пришёл настоящий пакет — счётчик аварий сброшен
      handleAck(buf, now);
      handleRemoteTemp(buf, now);
#elif ROLE == ROLE_RELAY
      handleCommand(buf, udp.remoteIP(), udp.remotePort(), now);
#endif
    }
    size = udp.parsePacket();
  }
}

#if ROLE == ROLE_SENSOR
// Приём умер, а отправка живёт? Значит сокеты потеряли привязку — перевязываем.
// Если и это не помогло и раньше приём был — перезагружаемся.
static void netHealthTick(uint32_t now) {
  if (WiFi.status() != WL_CONNECTED) return;

  if (!udpReady) {                       // привязка не удалась при старте — пробуем снова
    if (!netRetryAt || timeAfter(now, netRetryAt)) {
      netRetryAt = now + 5000UL;
      bindSockets();
    }
    return;
  }

  uint32_t base  = lastRxMs ? lastRxMs : bootMs;
  uint32_t quiet = now - base;
  if (quiet < 300000UL) return;          // приём есть — всё хорошо
                                         // (счётчик сбрасывается только реальным пакетом)

  if (netRebinds < 2) {
    netRebinds++;
    Serial.printf("[net] нет приёма %lu с — перепривязка %u\n", quiet / 1000UL, netRebinds);
    bindSockets();
    lastRxMs = now;                      // новый интервал ожидания
    return;
  }

  if (everRx) {                          // раньше приём был — это авария, а не «реле выключено»
    Serial.println(F("[net] приём не восстановился — перезагрузка"));
    restartAt = now + 100;
  }
}
#endif

// ------------------------------------------------------- логика датчика
#if ROLE != ROLE_RELAY
void sensorTick(uint32_t now) {
  if (convPending) {
    if (timeAfter(now, convStart + CONV_TIME_MS)) {
      convPending = false;
      if (sensors.getDeviceCount() == 0) {
        Serial.println(F("[ds] датчик не найден"));
        lastScanMs = now;
      } else {
        float t = sensors.getTempCByIndex(0);
        if (t == DEVICE_DISCONNECTED_C || t < -55.0f || t > 125.0f) {
          Serial.println(F("[ds] ошибка чтения"));
        } else {
          tempC      = t + cfg.offset;
          bool wasOk  = sensorOk;
          sensorOk   = true;
          lastGoodMs = now;
#if ROLE == ROLE_SENSOR
          if (!wasOk) logAdd(EV_SENSOR_OK, tempC);
#endif
        }
      }
    }
    return;
  }

  if (sensors.getDeviceCount() == 0) {
    if (!timeAfter(now, lastScanMs + MEASURE_PERIOD)) return;
    lastScanMs = now;
    sensors.begin();
    if (sensors.getDeviceCount() == 0) return;
  }

  if (sensorOk && !timeAfter(lastGoodMs + SENSOR_LOST_MS, now)) {
    sensorOk = false;
#if ROLE == ROLE_SENSOR
    logAdd(EV_SENSOR_LOST, NAN);
#endif
  }

  if (!timeAfter(now, measureAt + MEASURE_PERIOD)) return;
  measureAt = now;
  sensors.requestTemperatures();
  convPending = true;
  convStart   = now;
}

#endif

#if ROLE == ROLE_SENSOR
// Температура источника: выбранный внешний, иначе локальный.
// fallback = true, если выбранный внешний потерян и работаем по локальному.
static float sourceTemp(uint32_t now, bool &fallback) {
  fallback = false;
  if (cfg.srcKind == 1 && cfg.srcId) {
    int i = findSensorSlot(cfg.srcId);
    bool fresh = (i >= 0) && sensLast[i] &&
                 !timeAfter(now, sensLast[i] + REMOTE_TIMEOUT_MS);
    if (fresh) return sensT[i];
    fallback = true;
  }
  return (sensorOk && !isnan(tempC)) ? tempC : NAN;
}

// ------------------------------------------------- история и открытое окно
// Что записываем: 0 = локальный, slot+1 = внешний, 0xFFFFFFFF = нет данных
static uint32_t effectiveSource(uint32_t now) {
  if (cfg.srcKind == 1 && cfg.srcId) {
    int i = findSensorSlot(cfg.srcId);
    if (i >= 0 && sensLast[i] && !timeAfter(now, sensLast[i] + REMOTE_TIMEOUT_MS))
      return (uint32_t)i + 1;
  }
  return (sensorOk && !isnan(tempC)) ? 0 : 0xFFFFFFFF;
}

static void historyReset() {
  for (int i = 0; i < HIST_SIZE; i++) hist[i] = HIST_NONE;
  for (int i = 0; i < GRAPH_SIZE; i++) graph[i] = HIST_NONE;
  histPos = 0;
  graphPos = 0;
  graphCount = 0;
  graphAt = 0;
  graphFirstMs = 0;
  graphStart = 0;
}

static bool windowActive(uint32_t now) {
  return windowUntil && !timeAfter(now, windowUntil);
}

static void windowStart(uint32_t now, float t) {
  windowUntil = now + WINDOW_PAUSE_MS;
  logAdd(EV_WINDOW_ON, t);
  Serial.println(F("[win] резкое падение — пауза отопления"));
  if (relayOn) { setRelay(false); markSwitch(); }
}

static void windowClear() {
  if (!windowUntil) return;
  windowUntil = 0;
  logAdd(EV_WINDOW_OFF, NAN);
}

void historyTick(uint32_t now) {
  if (histAt && !timeAfter(now, histAt + HIST_STEP_MS)) return;
  histAt = now;

  uint32_t src = effectiveSource(now);
  if (src != histSrc) {           // сменился источник — рвём график, чтобы
    historyReset();               // не принять скачок за открытое окно
    histSrc = src;
  }

  bool fallback;
  float t = sourceTemp(now, fallback);
  int16_t v = (isnan(t) || src == 0xFFFFFFFF) ? HIST_NONE
                                              : (int16_t)lroundf(t * 10.0f);
  hist[histPos] = v;
  histPos = (histPos + 1) % HIST_SIZE;

  // Точки графика — только каждые 5 минут, с фиксированной первой точкой.
  // Если NTP синхронизировался позже первого отсчёта, восстанавливаем старт.
  if (!graphStart && graphCount && timeSynced()) {
    // Время синхронизировалось позже первой точки — считаем от её millis,
    // чтобы не потерять минуты, прошедшие до синхронизации.
    uint32_t nowE = (uint32_t)time(nullptr);
    uint32_t ago  = (millis() - graphFirstMs) / 1000UL;
    graphStart = (nowE > ago) ? nowE - ago : nowE;
  }
  if (graphCount == 0) {
    if (v != HIST_NONE) {            // не начинаем график с пустого отсчёта
      graph[0] = v;
      graphPos = 1;
      graphCount = 1;
      graphFirstMs = now;
      graphStart = timeSynced() ? (uint32_t)time(nullptr) : 0;
      graphAt = now + GRAPH_STEP_MS;
    }
  } else if (timeAfter(now, graphAt)) {
    graph[graphPos] = v;
    graphPos = (graphPos + 1) % GRAPH_SIZE;
    if (graphCount < GRAPH_SIZE) graphCount++;
    else if (graphStart) graphStart += GRAPH_STEP_MS / 1000UL;
    graphAt = now + GRAPH_STEP_MS;
  }

  if (windowActive(now)) return;
  int idx = (histPos + HIST_SIZE - (WINDOW_LOOKBACK_MIN + 1)) % HIST_SIZE;
  int16_t oldV = hist[idx];
  if (v != HIST_NONE && oldV != HIST_NONE &&
      (oldV - v) >= (int16_t)lroundf(WINDOW_DROP_C * 10.0f)) {
    windowStart(now, t);
  }
}

void controlTick(uint32_t now) {
  if (windowActive(now)) {        // окно открыто — не греем, таймеры не важны
    if (relayOn) { setRelay(false); markSwitch(); }
    return;
  }
  if (windowUntil) {              // пауза закончилась
    windowUntil = 0;
    logAdd(EV_WINDOW_OFF, NAN);
  }
  if (effOff) {                   // по расписанию сейчас «выключено»
    if (relayOn) { setRelay(false); markSwitch(); }
    return;
  }

  bool fallback;
  float t = sourceTemp(now, fallback);
  if (isnan(t)) {
    if (relayOn) { setRelay(false); markSwitch(); }
    return;
  }

  bool wantHeat = false;
  bool wantIdle = false;

  if (cfg.mode == MODE_HEAT) {
    wantHeat = (t <= effTarget - cfg.hysteresis * 0.5f);
    wantIdle = (t >= effTarget + cfg.hysteresis * 0.5f);
  } else {
    wantIdle = true;
  }

  uint32_t sinceSwitch = now - lastSwitchMs;

  if (relayOn) {
    if (wantIdle && sinceSwitch >= (uint32_t)cfg.minOnSec * 1000UL) { setRelay(false); markSwitch(); }
  } else {
    if (wantHeat && sinceSwitch >= (uint32_t)cfg.minOffSec * 1000UL) { setRelay(true); markSwitch(); }
  }
}

void commTick(uint32_t now) {
  if (WiFi.status() != WL_CONNECTED) return;

  // подтверждение от реле свежее и совпадает с тем, что мы хотим?
  bool ackFresh  = lastAckMs && ((uint32_t)(now - lastAckMs) < 5000UL);
  bool confirmed = ackFresh && (remoteRelay == relayOn);

  bool changed = (!sentOnce) || (sentHeat != relayOn);

  // пока реле не подтвердило — долбим раз в секунду, иначе обычный пульс
  uint32_t interval = confirmed ? HEARTBEAT_MS : 1000UL;

  if (changed || timeAfter(now, lastSendMs + interval)) sendCommand(now);
}
#elif ROLE == ROLE_REMOTE
// Раз в REMOTE_SEND_MS шлём температуру основному блоку
void remoteTick(uint32_t now) {
  if (!sensorOk) return;
  if (lastRemoteSendMs && !timeAfter(now, lastRemoteSendMs + REMOTE_SEND_MS)) return;
  char buf[64];
  snprintf(buf, sizeof(buf), "TS2 %s T %08X %.2f",
           cfg.token, (unsigned)ESP.getChipId(), tempC);
  udpSendBroadcast(buf);
  lastRemoteSendMs = now;
}
#elif ROLE == ROLE_RELAY
void relayTick(uint32_t now) {
  // сторожевой таймер: нет команд 5 минут -> обесточиваем котёл.
  // Сравнение знаковое: если lastCmdMs окажется «в будущем», это не авария.
  if (lastCmdMs && (int32_t)(now - lastCmdMs) > (int32_t)RELAY_TIMEOUT_MS && relayOn) {
    setRelay(false);
    Serial.println(F("[relay] нет связи 5 минут — выключено"));
  }
}
#endif

// ------------------------------------------------------------------ HTTP
void sendStateJson() {
  String j;
  j.reserve(420);

#if ROLE == ROLE_SENSOR
  bool fb;
  float srcT = sourceTemp(millis(), fb);
  j += F("{\"t\":");
  if (!isnan(srcT)) j += String(srcT, 2); else j += F("null");
  j += F(",\"target\":");  j += String(cfg.target, 1);
  j += F(",\"hyst\":");    j += String(cfg.hysteresis, 2);
  j += F(",\"minon\":");   j += String(cfg.minOnSec);
  j += F(",\"minoff\":");  j += String(cfg.minOffSec);
  j += F(",\"offset\":");  j += String(cfg.offset, 2);
  j += F(",\"mode\":");    j += String(cfg.mode);
  j += F(",\"etarget\":"); j += String(effTarget, 1);
  j += F(",\"sched\":");   j += String(cfg.schedEnabled ? 1 : 0);
  j += F(",\"tsync\":");   j += String(timeSynced() ? 1 : 0);
  j += F(",\"ovr\":");     j += String(cfg.ovrActive ? 1 : 0);
  j += F(",\"ovrt\":");    j += String(cfg.ovrTarget10 / 10.0f, 1);
  j += F(",\"ovruntil\":"); j += String(cfg.ovrUntil);
  j += F(",\"ovrleft\":");
  {
    uint32_t nowE = (uint32_t)time(nullptr);
    bool ok = timeSynced() && cfg.ovrActive && cfg.ovrUntil && nowE < cfg.ovrUntil;
    j += String(ok ? (long)(cfg.ovrUntil - nowE) : 0L);
  }
  j += F(",\"src\":\"");
  j += effFromOvr ? F("ovr") : (effFromSched ? F("sched") : F("manual"));
  j += '"';
  j += F(",\"schedoff\":");
  {
    bool off = false;
    int swd, sh, sm, sd, si;
    if (cfg.schedEnabled && getLocalTime(swd, sh, sm) &&
        currentSchedEvent(swd, sh * 60 + sm, sd, si)) {
      off = (cfg.schedT10[sd][si] == 0);
    }
    j += String(off ? 1 : 0);
  }
  j += F(",\"effoff\":"); j += String(effOff ? 1 : 0);
  j += F(",\"schedt\":");
  {
    float s = cfg.target;
    int swd, sh, sm, sd, si;
    if (cfg.schedEnabled && getLocalTime(swd, sh, sm) &&
        currentSchedEvent(swd, sh * 60 + sm, sd, si)) {
      uint16_t t10 = cfg.schedT10[sd][si];
      if (t10 > 0) s = t10 / 10.0f;
    }
    j += String(s, 1);
  }
  {
    int wd, hh, mm;
    if (getLocalTime(wd, hh, mm)) {
      char clk[6];
      snprintf(clk, sizeof(clk), "%02d:%02d", hh, mm);
      j += F(",\"clock\":\""); j += clk; j += '"';
      j += F(",\"wd\":");      j += String(wd);
    } else {
      j += F(",\"clock\":\"--:--\",\"wd\":-1");
    }
  }
  j += F(",\"relay\":");   j += String(relayOn ? 1 : 0);
  j += F(",\"sensor\":");  j += String(sensorOk ? 1 : 0);
  j += F(",\"remote\":");  j += String((lastAckMs && timeAfter(lastAckMs + ACK_FRESH_MS, millis())) ? 1 : 0);
  j += F(",\"age\":");     j += String(lastAckMs ? (millis() - lastAckMs) / 1000UL : 0);
  j += F(",\"localt\":");
  if (sensorOk && !isnan(tempC)) j += String(tempC, 2); else j += F("null");
  j += F(",\"srcok\":");    j += String(!isnan(srcT) ? 1 : 0);
  j += F(",\"fallback\":"); j += String(fb ? 1 : 0);
  j += F(",\"srckind\":");  j += String(cfg.srcKind);
  j += F(",\"srcid\":");    j += String(cfg.srcId);
  j += F(",\"srcname\":\"");
  if (cfg.srcKind == 1 && cfg.srcId) {
    int si = findSensorSlot(cfg.srcId);
    jsonAddEscaped(j, si >= 0 ? cfg.sens[si].name : "");
  } else {
    jsonAddEscaped(j, cfg.localName);
  }
  j += '"';

  {
    uint32_t nowM = millis();
    bool win = windowActive(nowM);
    j += F(",\"win\":"); j += String(win ? 1 : 0);
    j += F(",\"winleft\":");
    j += String(win ? (long)((windowUntil - nowM) / 1000UL) : 0L);
  }

  // Все датчики: локальный (id 0) и внешние
  j += F(",\"sensors\":[{\"id\":0,\"name\":\"");
  jsonAddEscaped(j, cfg.localName);
  j += F("\",\"t\":");
  if (sensorOk && !isnan(tempC)) j += String(tempC, 2); else j += F("null");
  j += F(",\"age\":0,\"ok\":"); j += String(sensorOk ? 1 : 0);
  j += F(",\"cur\":"); j += String(cfg.srcKind == 0 ? 1 : 0);
  j += '}';
  for (int i = 0; i < MAX_REMOTES; i++) {
    if (!cfg.sens[i].id) continue;
    bool fresh = sensLast[i] && !timeAfter(millis(), sensLast[i] + REMOTE_TIMEOUT_MS);
    j += F(",{\"id\":"); j += String(cfg.sens[i].id);
    j += F(",\"name\":\""); jsonAddEscaped(j, cfg.sens[i].name); j += '"';
    j += F(",\"t\":");
    if (sensLast[i] && !isnan(sensT[i])) j += String(sensT[i], 2); else j += F("null");
    j += F(",\"age\":");  j += String(sensLast[i] ? (millis() - sensLast[i]) / 1000UL : 0);
    j += F(",\"ok\":");   j += String(fresh ? 1 : 0);
    j += F(",\"cur\":");  j += String((cfg.srcKind == 1 && cfg.srcId == cfg.sens[i].id) ? 1 : 0);
    j += '}';
  }
  j += ']';
  {
    int used = 0;
    for (int i = 0; i < MAX_REMOTES; i++) if (cfg.sens[i].id) used++;
    j += F(",\"used\":"); j += String(used);
    j += F(",\"max\":");  j += String(MAX_REMOTES);
    j += F(",\"full\":"); j += String(used >= MAX_REMOTES ? 1 : 0);
  }
  j += F(",\"min_on_left\":");  j += String(relayOn  ? max(0L, (long)cfg.minOnSec  - (long)((millis() - lastSwitchMs) / 1000UL)) : 0);
  j += F(",\"min_off_left\":"); j += String(!relayOn ? max(0L, (long)cfg.minOffSec - (long)((millis() - lastSwitchMs) / 1000UL)) : 0);
#elif ROLE == ROLE_RELAY
  j += F("{\"relay\":");   j += String(relayOn ? 1 : 0);
  j += F(",\"cmd\":\"");   j += lastCmdTxt; j += '"';
  j += F(",\"t\":");
  if (!isnan(remoteTemp) && remoteTemp > -50) j += String(remoteTemp, 1); else j += F("null");
  j += F(",\"age\":");     j += String(lastCmdMs ? (millis() - lastCmdMs) / 1000UL : 0);
  j += F(",\"remote\":");  j += String((lastCmdMs && timeAfter(lastCmdMs + ACK_FRESH_MS, millis())) ? 1 : 0);
#elif ROLE == ROLE_REMOTE
  j += F("{\"t\":");
  if (sensorOk && !isnan(tempC)) j += String(tempC, 2); else j += F("null");
  j += F(",\"offset\":"); j += String(cfg.offset, 2);
  j += F(",\"sensor\":"); j += String(sensorOk ? 1 : 0);
  j += F(",\"id\":\"");
  {
    char idbuf[9];
    snprintf(idbuf, sizeof(idbuf), "%08X", (unsigned)ESP.getChipId());
    j += idbuf;
  }
  j += '"';
#endif

  j += F(",\"ap\":");       j += String(apStarted ? 1 : 0);
  j += F(",\"apssid\":\""); j += (apStarted ? apNameBuf : ""); j += '"';
  j += F(",\"appass\":\""); j += (apStarted ? AP_PASSWORD : ""); j += '"';
  j += F(",\"rssi\":");     j += String(WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0);
  j += F(",\"ssid\":\"");   j += (WiFi.status() == WL_CONNECTED ? WiFi.SSID() : cfg.ssid); j += '"';
  j += F(",\"ip\":\"");     j += (WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString()
                                                              : WiFi.softAPIP().toString()); j += '"';
  j += F(",\"up\":");       j += String((millis() - bootMs) / 1000UL);
  j += F(",\"ver\":\"");    j += F(FW_VERSION); j += '"';
#if ROLE == ROLE_SENSOR
  j += F(",\"role\":\"sensor\"");
#elif ROLE == ROLE_REMOTE
  j += F(",\"role\":\"remote\"");
#else
  j += F(",\"role\":\"relay\"");
#endif
  j += '}';
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

#if ROLE == ROLE_SENSOR
// Диагностика сети: видно, живы ли сокеты и давно ли был приём.
void handleDiag() {
  String j;
  j.reserve(240);
  j += F("{\"udp\":");      j += String(udpReady ? 1 : 0);
  j += F(",\"ever_rx\":");  j += String(everRx ? 1 : 0);
  j += F(",\"rx_age\":");   j += String(lastRxMs ? (millis() - lastRxMs) / 1000UL : 0);
  j += F(",\"rebinds\":");  j += String(netRebinds);
  j += F(",\"heap\":");     j += String(ESP.getFreeHeap());
  j += F(",\"reset\":\"");  j += ESP.getResetReason(); j += '"';
  j += F(",\"wifi\":");     j += String((int)WiFi.status());
  j += F(",\"rssi\":");     j += String(WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0);
  j += F(",\"ip\":\"");     j += WiFi.localIP().toString(); j += '"';
  j += F(",\"flash_real\":"); j += String(ESP.getFlashChipRealSize());
  j += F(",\"flash_cfg\":");  j += String(ESP.getFlashChipSize());
  j += '}';
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}
#endif

void handleRoot() {
  server.sendHeader("Cache-Control", "no-store, max-age=0");
  // StreamConstPtr по умолчанию имеет таймаут 1 с — на медленном Wi-Fi
  // страница 43 КБ обрывается. Даём запас на передачу.
  StreamConstPtr page(INDEX_HTML, strlen_P(INDEX_HTML));
  page.setTimeout(HTML_SEND_TIMEOUT_MS);
  server.send(200, "text/html", &page);
}

#if ROLE == ROLE_SENSOR
// Выбор источника температуры: id=0 — локальный, иначе chipId внешнего
void handleSource() {
  if (server.hasArg("id")) {
    uint8_t  oldKind = cfg.srcKind;
    uint32_t oldId   = cfg.srcId;
    uint32_t id = (uint32_t)strtoul(server.arg("id").c_str(), nullptr, 10);
    if (id == 0) {
      cfg.srcKind = 0;
      cfg.srcId   = 0;
    } else if (findSensorSlot(id) >= 0) {
      cfg.srcKind = 1;
      cfg.srcId   = id;
    }
    if (cfg.srcKind != oldKind || cfg.srcId != oldId) {
      int slot = (cfg.srcKind == 1) ? findSensorSlot(cfg.srcId) : -1;
      logAdd(EV_SOURCE, NAN, (uint8_t)(slot >= 0 ? slot + 1 : 0));
      windowClear();
      historyReset();
      histSrc = 0xFFFFFFFF;
      scheduleSave();
    }
  }
  sendStateJson();
}

// Переименование: id=0 — локальный, иначе внешний
void handleName() {
  if (server.hasArg("id") && server.hasArg("n")) {
    uint32_t id = (uint32_t)strtoul(server.arg("id").c_str(), nullptr, 10);
    if (id == 0) {
      copyName(cfg.localName, sizeof(cfg.localName), server.arg("n"));
    } else {
      int i = findSensorSlot(id);
      if (i >= 0) copyName(cfg.sens[i].name, sizeof(cfg.sens[i].name), server.arg("n"));
    }
    scheduleSave();
  }
  sendStateJson();
}

// Забыть внешний датчик: освободить слот. Если он был выбран — вернуться
// на локальный. Сам блок, если включён, снова появится в списке.
void handleDrop() {
  if (server.hasArg("id")) {
    uint32_t id = (uint32_t)strtoul(server.arg("id").c_str(), nullptr, 10);
    int i = findSensorSlot(id);
    if (id != 0 && i >= 0) {
      cfg.sens[i].id     = 0;
      cfg.sens[i].name[0] = 0;
      sensT[i]      = 0;
      sensLast[i]   = 0;
      sensOnline[i] = false;
      if (cfg.srcKind == 1 && cfg.srcId == id) {
        cfg.srcKind = 0;
        cfg.srcId   = 0;
        logAdd(EV_SOURCE, NAN, 0);
        windowClear();
        historyReset();
        histSrc = 0xFFFFFFFF;
      }
      scheduleSave();
    }
  }
  sendStateJson();
}

// Отменить паузу «окно открыто» вручную
void handleWindow() {
  if (server.hasArg("clear")) windowClear();
  sendStateJson();
}

// График за сутки: 288 фиксированных точек по 5 минут от первого измерения.
// Старые точки не сдвигаются каждую минуту; при переполнении вытесняется
// самая старая, и start увеличивается на 5 минут.
void sendHistoryJson() {
  String j;
  j.reserve(2000);
  j += F("{\"step\":300,\"n\":288,\"count\":");
  j += String(graphCount);
  j += F(",\"start\":");
  j += String(graphStart);
  j += F(",\"data\":[");
  int first = (graphCount >= GRAPH_SIZE) ? graphPos : 0;
  for (int i = 0; i < GRAPH_SIZE; i++) {
    if (i) j += ',';
    if (i < graphCount) {
      int idx = (first + i) % GRAPH_SIZE;
      if (graph[idx] == HIST_NONE) j += F("null");
      else j += String(graph[idx] / 10.0f, 1);
    } else {
      j += F("null");
    }
  }
  j += F("]}");
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

// Журнал событий, новые сверху
void sendLogJson() {
  String j;
  j.reserve(64 + evCount * 56);
  j += '[';
  for (int k = 0; k < evCount; k++) {
    int idx = (evPos + LOG_SIZE - 1 - k) % LOG_SIZE;
    EventRec &e = events[idx];
    if (k) j += ',';
    j += F("{\"age\":");  j += String((millis() - e.ms) / 1000UL);
    j += F(",\"at\":");   j += String(e.at);
    j += F(",\"code\":"); j += String(e.code);
    j += F(",\"arg\":");  j += String(e.arg);
    j += F(",\"t\":");
    if (e.t10 == HIST_NONE) j += F("null");
    else j += String(e.t10 / 10.0f, 1);
    if (e.code == EV_REMOTE_ADD || e.code == EV_SOURCE ||
        ((e.code == EV_SENSOR_LOST || e.code == EV_SENSOR_OK) && e.arg != 0)) {
      const char *nm = "";
      if (e.arg == 0) nm = cfg.localName;
      else if (e.arg <= MAX_REMOTES && cfg.sens[e.arg - 1].id) nm = cfg.sens[e.arg - 1].name;
      j += F(",\"name\":\"");
      jsonAddEscaped(j, nm);
      j += '"';
    }
    j += '}';
  }
  j += ']';
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

void handleSet() {
  if (server.hasArg("target")) {
    float v = server.arg("target").toFloat();
    // базовая уставка; расписание и оверрайд правятся своими эндпоинтами
    if (v >= TEMP_MIN && v <= TEMP_MAX) {
      cfg.target = lroundf(v * 10) / 10.0f;   // шаг 0.1 °C
      scheduleSave();
    }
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
      // «Выключено» — ручная команда, гасим сразу, не дожидаясь мин. работы
      if (cfg.mode != m && m == MODE_OFF) { setRelay(false); markSwitch(); }
      if (m == MODE_OFF) { cfg.ovrActive = 0; cfg.ovrUntil = 0; windowClear(); }  // оверрайд и окно не нужны
      cfg.mode = (uint8_t)m;
      scheduleSave();
    }
  }
  recomputeTarget();          // расписание могло измениться; тики сделает loop()
  sendStateJson();
}

// -------------------------------------------------------- оверрайд (врем.)
// Временная уставка «поверх» расписания: ± и ползунок на главной больше не
// переписывают расписание, а задают срок, после которого снова действует оно.
void handleOverride() {
  server.sendHeader("Cache-Control", "no-store");

  if (server.hasArg("clear")) {
    cfg.ovrActive = 0;
    cfg.ovrUntil  = 0;
    scheduleSave();
    recomputeTarget();
    sendStateJson();
    return;
  }

  int wd, hh, mm;
  if (!getLocalTime(wd, hh, mm)) {
    server.send(200, "application/json", "{\"ok\":0,\"err\":\"no time\"}");
    return;
  }

  float v = server.arg("target").toFloat();
  if (v < TEMP_MIN || v > TEMP_MAX) {
    server.send(200, "application/json", "{\"ok\":0,\"err\":\"bad target\"}");
    return;
  }

  uint32_t nowE = (uint32_t)time(nullptr);
  String mode = server.hasArg("mode") ? server.arg("mode") : String("keep");
  uint32_t until = 0;

  if (mode == "keep") {
    // сохраняем текущий срок (меняем только цель); просроченный/битый не берём
    if (cfg.ovrActive && (cfg.ovrUntil == 0 || cfg.ovrUntil > nowE)) {
      until = cfg.ovrUntil;
    } else {
      mode  = "event";
      until = nextEventEpoch(wd, hh, mm);
      if (!until) until = nowE + 3600UL;   // событий нет — час
    }
  } else if (mode == "minutes") {
    long mins = server.arg("min").toInt();
    if (mins < 5) mins = 5;
    if (mins > 1440) mins = 1440;
    until = nowE + (uint32_t)mins * 60UL;
  } else if (mode == "indef") {
    until = 0;                             // до смены режима
  } else if (mode == "event") {
    until = nextEventEpoch(wd, hh, mm);
    if (!until) until = nowE + 3600UL;     // событий нет — час
  } else {
    server.send(200, "application/json", "{\"ok\":0,\"err\":\"bad mode\"}");
    return;
  }

  cfg.ovrActive     = 1;
  cfg.ovrTarget10   = (int16_t)lroundf(v * 10);   // шаг 0.1 °C
  cfg.ovrUntil      = until;
  scheduleSave();

  recomputeTarget();
  sendStateJson();
}

// ------------------------------------------------------------- расписание
void sendSchedJson() {
  String j;
  j.reserve(600);
  j += F("{\"enabled\":"); j += String(cfg.schedEnabled ? 1 : 0);
  j += F(",\"days\":[");
  for (int d = 0; d < 7; d++) {
    if (d) j += ',';
    j += F("{\"e\":[");
    for (int i = 0; i < cfg.sched[d].n; i++) {
      if (i) j += ',';
      j += '[';
      j += String(cfg.sched[d].minute[i]);
      j += ',';
      uint16_t t10 = cfg.schedT10[d][i];
      if (t10 == 0) j += F("null");
      else j += String(t10 / 10.0f, 1);
      j += ']';
    }
    j += F("]}");
  }
  j += F("]}");
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

void handleSched() {
  bool changed = false;

  if (server.hasArg("enabled")) {
    cfg.schedEnabled = server.arg("enabled").toInt() ? 1 : 0;
    if (!cfg.schedEnabled) { cfg.ovrActive = 0; cfg.ovrUntil = 0; }  // без расписания оверрайд не нужен
    changed = true;
  }

  if (server.hasArg("day") && server.hasArg("list")) {
    int d = server.arg("day").toInt();
    if (d >= 0 && d < 7) {
      SchedDay nd;
      memset(&nd, 0, sizeof(nd));
      uint16_t nt[MAX_EVENTS];
      for (int i = 0; i < MAX_EVENTS; i++) nt[i] = 0;
      String list = server.arg("list");
      int pos = 0;
      while (pos <= (int)list.length() && nd.n < MAX_EVENTS) {
        int comma = list.indexOf(',', pos);
        String item = (comma < 0) ? list.substring(pos) : list.substring(pos, comma);
        item.trim();
        int colon = item.indexOf(':');
        if (colon > 0) {
          int m = item.substring(0, colon).toInt();
          String ts = item.substring(colon + 1);
          ts.trim();
          bool off = (ts == "off" || ts == "выкл" || ts == "0" || ts == "0.0");
          float t = ts.toFloat();
          if (m >= 0 && m < 1440 &&
              (off || (t >= TEMP_MIN && t <= TEMP_MAX))) {
            nd.minute[nd.n] = (uint16_t)m;
            uint16_t t10 = off ? 0 : (uint16_t)lroundf(t * 10);
            nt[nd.n] = t10;
            nd.tempHalf[nd.n] = off ? 0 : (uint8_t)lroundf(t * 2);
            nd.n++;
          }
        }
        if (comma < 0) break;
        pos = comma + 1;
      }
      // сортируем по времени — так проще искать текущий период
      for (int i = 1; i < nd.n; i++) {
        for (int k = i; k > 0 && nd.minute[k] < nd.minute[k - 1]; k--) {
          uint16_t tm = nd.minute[k];  nd.minute[k]   = nd.minute[k - 1]; nd.minute[k - 1] = tm;
          uint8_t  tt = nd.tempHalf[k]; nd.tempHalf[k] = nd.tempHalf[k - 1]; nd.tempHalf[k - 1] = tt;
          uint16_t t10 = nt[k];         nt[k]          = nt[k - 1];         nt[k - 1] = t10;
        }
      }
      cfg.sched[d] = nd;
      for (int i = 0; i < MAX_EVENTS; i++) cfg.schedT10[d][i] = nt[i];
      changed = true;
    }
  }

  if (changed) {
    scheduleSave();
    recomputeTarget();
  }
  sendSchedJson();
}
#elif ROLE == ROLE_REMOTE
// Дополнительный датчик: со страницы правится только коррекция
void handleRemoteSet() {
  if (server.hasArg("offset")) {
    float v = server.arg("offset").toFloat();
    if (v >= OFFSET_MIN && v <= OFFSET_MAX) { cfg.offset = v; scheduleSave(); }
  }
  sendStateJson();
}
#endif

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

  WiFi.disconnect();
  WiFi.begin(cfg.ssid, cfg.pass);
  lastWifiTry = millis();
  wifiTrialAt = millis() + 25000UL;

  server.send(200, "application/json", "{\"ok\":1}");
}

void handleScan() {
  int n = WiFi.scanNetworks();
  String j = "[";
  bool first = true;
  for (int i = 0; i < n && i < 12; i++) {
    String s = WiFi.SSID(i);
    s.replace("\"", "'");
    if (s.length() == 0) continue;
    if (!first) j += ',';
    first = false;
    j += F("{\"n\":\""); j += s;
    j += F("\",\"r\":"); j += String(WiFi.RSSI(i));
    j += F(",\"e\":");   j += String(WiFi.encryptionType(i) == ENC_TYPE_NONE ? 0 : 1);
    j += '}';
  }
  j += ']';
  WiFi.scanDelete();
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

void handleApMode() {
  char name[33];
  makeApName(name, sizeof(name));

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
  if (apStarted) {
    server.sendHeader("Location", "/", true);
    server.send(302, "text/plain", "");
    return;
  }
  server.send(404, "text/plain", "Not found");
}

// ------------------------------------------------------------------- setup
void setup() {
#if ROLE == ROLE_RELAY
  // без команды реле должно быть в состоянии «не греть»
  pinMode(PIN_RELAY, OUTPUT);
  digitalWrite(PIN_RELAY, !RELAY_ON_LEVEL);
#else
  // плата реле в блоке датчика есть, но не используется:
  // держим катушку обесточенной. «Нагрев» (RELAY_ON_LEVEL) = обесточено,
  // поэтому оставляем именно этот уровень и больше пин не трогаем.
  pinMode(PIN_RELAY, OUTPUT);
  digitalWrite(PIN_RELAY, RELAY_ON_LEVEL);
#endif

  Serial.begin(115200);
  Serial.println();
#if ROLE == ROLE_SENSOR
  Serial.printf("\nТермостат v%s — блок ДАТЧИКА\n", FW_VERSION);
#elif ROLE == ROLE_REMOTE
  Serial.printf("\nТермостат v%s — ДОПОЛНИТЕЛЬНЫЙ ДАТЧИК\n", FW_VERSION);
#else
  Serial.printf("\nТермостат v%s — блок РЕЛЕ\n", FW_VERSION);
#endif

  bootMs       = millis();
  lastWifiTry  = bootMs;

  loadSettings();

  Serial.printf("[cfg] токен: %s\n", cfg.token);

#if ROLE != ROLE_RELAY
  sensors.begin();
  sensors.setWaitForConversion(false);
  sensors.setResolution(11);
  lastScanMs = millis();
  Serial.printf("[ds] найдено датчиков: %d\n", sensors.getDeviceCount());
#if ROLE == ROLE_SENSOR
  lastSwitchMs = bootMs;
  recomputeTarget();
  historyReset();
  histSrc = 0xFFFFFFFF;
  logAdd(EV_REBOOT, NAN);
#endif
#endif

  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  WiFi.mode(WIFI_STA);
  // Без modem sleep: меньше задержки и выше скорость отдачи HTTP-страниц.
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
#if ROLE == ROLE_REMOTE
  // у каждого дополнительного датчика свой mDNS/OTA-хост
  snprintf(devHost, sizeof(devHost), "datchik-%04X", (unsigned)(ESP.getChipId() & 0xFFFF));
#else
  strncpy(devHost, DEVICE_HOSTNAME, sizeof(devHost) - 1);
#endif
  WiFi.hostname(devHost);
  WiFi.begin(cfg.ssid, cfg.pass);

  server.on("/",             HTTP_GET, handleRoot);
  server.on("/api/state",    HTTP_GET, sendStateJson);
#if ROLE == ROLE_SENSOR
  server.on("/api/set",      HTTP_GET, handleSet);
  server.on("/api/override", HTTP_GET, handleOverride);
  server.on("/api/sched",    HTTP_GET, handleSched);
  server.on("/api/diag",     HTTP_GET, handleDiag);
  server.on("/api/source",   HTTP_GET, handleSource);
  server.on("/api/name",     HTTP_GET, handleName);
  server.on("/api/drop",     HTTP_GET, handleDrop);
  server.on("/api/history",  HTTP_GET, sendHistoryJson);
  server.on("/api/log",      HTTP_GET, sendLogJson);
  server.on("/api/window",   HTTP_GET, handleWindow);
#elif ROLE == ROLE_REMOTE
  server.on("/api/set",      HTTP_GET, handleRemoteSet);
#endif
  server.on("/api/wifi",     HTTP_GET, handleWifi);
  server.on("/api/scan",     HTTP_GET, handleScan);
  server.on("/api/apmode",   HTTP_GET, handleApMode);
  server.on("/api/forget",   HTTP_GET, handleForgetWifi);
  server.on("/api/reboot",   HTTP_GET, handleReboot);
  server.onNotFound(handleNotFound);
  server.begin();

#if ROLE != ROLE_RELAY
  bindSockets();
  Serial.printf("[sys] reset: %s, flash %u/%u, heap %u\n",
                ESP.getResetReason().c_str(), ESP.getFlashChipRealSize(),
                ESP.getFlashChipSize(), ESP.getFreeHeap());
#else
  udp.begin(UDP_PORT);
#endif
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

  udpTick(now);

#if ROLE == ROLE_SENSOR
  logBackfillTime();
  static uint32_t schedAt = 0;
  if (timeAfter(now, schedAt + 1000UL)) { schedAt = now; recomputeTarget(); }
  sensorTick(now);
  remoteHealthTick(now);
  historyTick(now);
  controlTick(now);
  commTick(now);
#elif ROLE == ROLE_REMOTE
  sensorTick(now);
  remoteTick(now);
#else
  relayTick(now);
#endif

  netTick(now);
#if ROLE == ROLE_SENSOR
  netHealthTick(now);
#endif

  static uint32_t lastLog = 0;
  if (timeAfter(now, lastLog + 300000UL)) {
    lastLog = now;
#if ROLE == ROLE_SENSOR
    bool fbs;
    float st = sourceTemp(now, fbs);
    Serial.printf("[stat] T=%.1f (локально %.1f) уставка=%.1f реле=%d связь=%luс\n",
                  isnan(st) ? -99.0f : st, sensorOk ? tempC : -99.0f, cfg.target,
                  relayOn, lastAckMs ? (millis() - lastAckMs) / 1000UL : 99999UL);
#elif ROLE == ROLE_REMOTE
    Serial.printf("[stat] T=%.1f датчик=%d\n",
                  sensorOk ? tempC : -99.0f, sensorOk ? 1 : 0);
#else
    Serial.printf("[stat] реле=%d команда %luс назад T=%.1f\n",
                  relayOn, lastCmdMs ? (millis() - lastCmdMs) / 1000UL : 99999UL,
                  isnan(remoteTemp) ? -99.0f : remoteTemp);
#endif
  }

  yield();
}
