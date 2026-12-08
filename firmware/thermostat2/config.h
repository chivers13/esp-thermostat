#pragma once

// ============================================================================
//  Термостат v2 — два блока
//
//  ROLE_SENSOR (1) — комната: DS18B20 + вся логика + основная страница
//  ROLE_RELAY  (2) — у котла: только реле + сторожевой таймер + страница статуса
//
//  Роль выбирается здесь ИЛИ ключом сборки -DROLE=2 (тогда этот define не нужен).
// ============================================================================

#define ROLE_SENSOR 1
#define ROLE_RELAY  2

#ifndef ROLE
  #define ROLE ROLE_SENSOR
#endif

// ---------------------------------------------------------------- железо ---
#define PIN_RELAY       0       // GPIO0 — затвор 2N7002 на плате реле
#define RELAY_ON_LEVEL  HIGH    // высокий уровень = нагрев: катушка обесточена, COM–NC замкнут
#define PIN_ONEWIRE     2       // GPIO2 — DS18B20 (только в роли датчика)

// ------------------------------------------------------------- устройство ---
#if ROLE == ROLE_RELAY
  #define FW_VERSION      "2.0"           // версия блока реле
  #define DEVICE_HOSTNAME "rele"          // http://rele.local
#else
  #define FW_VERSION      "2.3"           // версия блока датчика
  #define DEVICE_HOSTNAME "termostat"     // http://termostat.local
#endif

#define OTA_PASSWORD    ""              // пусто = без пароля
#define AP_PASSWORD     "12345678"      // пароль аварийной точки доступа

// ---------------------------------------------------------- связь с реле ---
#define UDP_PORT          4210
#define TS_TOKEN          "tsm-7f3a"    // ОДИН И ТОТ ЖЕ на обеих платах
#define HEARTBEAT_MS      15000UL       // как часто датчик повторяет команду
#define RELAY_TIMEOUT_MS  300000UL      // 5 минут без команд -> реле выключается
#define ACK_FRESH_MS      60000UL       // сколько считаем «реле на связи» после ответа

// ------------------------------------------------- домашняя сеть по умолч. ---
#define WIFI_SSID       "MyWiFi"
#define WIFI_PASS       "password"

// ---------------------------------------------------------- время и расписание
#define TZ_OFFSET_SEC   (3 * 3600)      // Москва, UTC+3 (без перехода на летнее)
#define NTP_SERVER1     "pool.ntp.org"
#define NTP_SERVER2     "time.google.com"
#define MAX_EVENTS      6               // событий в день максимум

// -------------------------------------------------- значения по умолчанию ---
#define DEF_TARGET      21.0f
#define DEF_HYST         0.4f
#define DEF_MIN_ON_SEC   120
#define DEF_MIN_OFF_SEC  300
#define DEF_OFFSET       0.0f

// --------------------------------------------------------------- границы ---
#define TEMP_MIN   5.0f
#define TEMP_MAX  30.0f
#define HYST_MIN   0.1f
#define HYST_MAX   3.0f
#define OFFSET_MIN (-10.0f)
#define OFFSET_MAX  (10.0f)
#define MIN_ON_MAX  1800
#define MIN_OFF_MAX 3600
