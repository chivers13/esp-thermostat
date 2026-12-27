#pragma once

// ============================================================================
//  Термостат v2 — несколько блоков
//
//  ROLE_SENSOR (1) — основной: DS18B20 + логика + страница + выбор источника
//  ROLE_RELAY  (2) — у котла: только реле + сторожевой таймер + страница статуса
//  ROLE_REMOTE (3) — дополнительный датчик: DS18B20, шлёт температуру основному
//
//  Роль выбирается здесь ИЛИ ключом сборки: -DROLE=2 (реле), -DROLE=3 (датчик).
// ============================================================================

#define ROLE_SENSOR 1
#define ROLE_RELAY  2
#define ROLE_REMOTE 3

#ifndef ROLE
  #define ROLE ROLE_SENSOR
#endif

// ---------------------------------------------------------------- железо ---
#define PIN_RELAY       0       // GPIO0 — затвор 2N7002 на плате реле
#define RELAY_ON_LEVEL  HIGH    // высокий уровень = нагрев: катушка обесточена, COM–NC замкнут
#define PIN_ONEWIRE     2       // GPIO2 — DS18B20 (SENSOR и REMOTE)

// ------------------------------------------------------------- устройство ---
#if ROLE == ROLE_RELAY
  #define FW_VERSION      "2.0"           // версия блока реле
  #define DEVICE_HOSTNAME "rele"          // http://rele.local
#elif ROLE == ROLE_REMOTE
  #define FW_VERSION      "1.0"           // версия дополнительного датчика
  #define DEVICE_HOSTNAME "datchik"       // http://datchik-XXXX.local (суффикс по chipId)
#else
  #define FW_VERSION      "2.7.6"         // версия основного блока
  #define DEVICE_HOSTNAME "termostat"     // http://termostat.local
#endif

#define OTA_PASSWORD    ""              // пусто = без пароля
#define AP_PASSWORD     "12345678"      // пароль аварийной точки доступа
#define HTML_SEND_TIMEOUT_MS 30000UL    // таймаут отдачи HTML-страницы (медленный Wi-Fi)

// ---------------------------------------------------------- связь с реле ---
#define UDP_PORT          4210
#define TS_TOKEN          "tsm-7f3a"    // ОДИН И ТОТ ЖЕ на всех платах
#define HEARTBEAT_MS      15000UL       // целевой период; фактически ~5 с (ACK_FRESH_MS)
#define RELAY_TIMEOUT_MS  300000UL      // 5 минут без команд -> реле выключается
#define ACK_FRESH_MS      60000UL       // сколько считаем «реле на связи» после ответа

// ------------------------------------------------- внешние датчики (TS2) ---
#define MAX_REMOTES        6            // сколько дополнительных датчиков помним
#define REMOTE_SEND_MS     10000UL      // как часто внешний датчик шлёт температуру
#define REMOTE_TIMEOUT_MS  45000UL      // нет пакетов дольше -> датчик потерян
#define NAME_MAX           24           // байт под имя (UTF-8), основной и внешние

// ------------------------------------------------- история и открытое окно ---
#define HIST_SIZE          1440         // минут в сутках (1 точка = 1 минута)
#define HIST_STEP_MS       60000UL      // шаг истории
#define GRAPH_SIZE         288          // точек на графике
#define GRAPH_STEP_MS      (5UL * 60000UL) // шаг точки графика: 5 минут
#define WINDOW_LOOKBACK_MIN 10          // сравниваем с температурой N минут назад
#define WINDOW_DROP_C       1.0f        // падение на столько °C за N минут = окно
#define WINDOW_PAUSE_MS     (15UL * 60000UL)   // пауза отопления
#define LOG_SIZE           200          // событий в журнале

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
