#pragma once
// [lux18] Погода з Open-Meteo (https://open-meteo.com, CC BY 4.0, лише некомерційне використання).
// Замінює погодний режим JAAM: у data_service_v1 погоди немає, а weather_statuses_v1 не оновлюється з вересня 2026.
// Один HTTPS-запит на всі регіони (координати через кому), відповідь - JSON-масив у тому ж порядку.

#include <Arduino.h>
#include <ArduinoJson.h>
#include <math.h>

struct WeatherPoint {
    uint16_t region_id;   // ID адміністративної одиниці (як у ADMIN_UNITS)
    float lat;
    float lon;
};

// Порядок і ID збігаються з ADMIN_UNITS у JaamConfig.cpp (області, обласні центри Запоріжжя/Харків, м. Київ, АР Крим)
static const WeatherPoint WEATHER_POINTS[] = {
    {9999, 44.95f, 34.10f},  // АР Крим (Сімферополь)
    {3,    49.42f, 26.99f},  // Хмельницька обл.
    {4,    49.23f, 28.47f},  // Вінницька обл.
    {5,    50.62f, 26.25f},  // Рівненська обл.
    {8,    50.75f, 25.34f},  // Волинська обл.
    {9,    48.46f, 35.05f},  // Дніпропетровська обл.
    {10,   50.25f, 28.66f},  // Житомирська обл.
    {11,   48.62f, 22.29f},  // Закарпатська обл.
    {12,   47.60f, 35.40f},  // Запорізька обл.
    {564,  47.84f, 35.14f},  // м. Запоріжжя
    {13,   48.92f, 24.71f},  // Івано-Франківська обл.
    {14,   50.15f, 30.20f},  // Київська обл.
    {31,   50.45f, 30.52f},  // м. Київ
    {15,   48.51f, 32.26f},  // Кіровоградська обл.
    {16,   48.57f, 39.31f},  // Луганська обл.
    {17,   46.97f, 31.99f},  // Миколаївська обл.
    {18,   46.48f, 30.73f},  // Одеська обл.
    {19,   49.59f, 34.55f},  // Полтавська обл.
    {20,   50.91f, 34.80f},  // Сумська обл.
    {21,   49.55f, 25.59f},  // Тернопільська обл.
    {22,   49.60f, 36.30f},  // Харківська обл.
    {1293, 49.99f, 36.23f},  // м. Харків
    {23,   46.64f, 32.62f},  // Херсонська обл.
    {24,   49.44f, 32.06f},  // Черкаська обл.
    {25,   51.50f, 31.29f},  // Чернігівська обл.
    {26,   48.29f, 25.94f},  // Чернівецька обл.
    {27,   49.84f, 24.03f},  // Львівська обл.
    {28,   48.00f, 37.80f},  // Донецька обл.
};
static constexpr size_t WEATHER_POINTS_COUNT = sizeof(WEATHER_POINTS) / sizeof(WEATHER_POINTS[0]);

// Температура -> байт формату JAAM: 7 біт модуль + біт знака 0x80. "-0" (0x80) зарезервовано як TEMP_NO_DATA,
// тому значення, що округлюється до нуля, кодується як +0.
static inline uint8_t weatherEncodeTemperature(float t) {
    long r = lroundf(t);
    if (r > 99) r = 99;
    if (r < -99) r = -99;
    if (r >= 0) return (uint8_t)r;
    return (uint8_t)(0x80 | (uint8_t)(-r));
}

// URL запиту: усі точки в одному виклику (довжина ~ 28 * 14 * 2 + службова частина).
static inline void weatherBuildUrl(char* out, size_t outSize) {
    char lat[300], lon[300];
    size_t la = 0, lo = 0;
    lat[0] = lon[0] = '\0';
    for (size_t i = 0; i < WEATHER_POINTS_COUNT; ++i) {
        int a = snprintf(lat + la, sizeof(lat) - la, "%s%.2f", i ? "," : "", (double)WEATHER_POINTS[i].lat);
        int b = snprintf(lon + lo, sizeof(lon) - lo, "%s%.2f", i ? "," : "", (double)WEATHER_POINTS[i].lon);
        if (a < 0 || b < 0 || (size_t)a >= sizeof(lat) - la || (size_t)b >= sizeof(lon) - lo) break;
        la += a;
        lo += b;
    }
    snprintf(out, outSize,
             "https://api.open-meteo.com/v1/forecast?latitude=%s&longitude=%s&current=temperature_2m&timezone=GMT",
             lat, lon);
}

// Розбір відповіді: масив об'єктів, у кожному current.temperature_2m. Фільтр залишає в пам'яті лише температуру.
// Повертає кількість отриманих значень (out[i] = NAN, якщо для точки значення немає) або -1 при помилці/невірній довжині.
template <typename TInput>
static int weatherParse(TInput& in, float* out, size_t n) {
    JsonDocument filter;
    filter[0]["current"]["temperature_2m"] = true;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, in, DeserializationOption::Filter(filter));
    if (err) return -1;
    JsonArray arr = doc.as<JsonArray>();
    if (arr.isNull() || arr.size() != n) return -1;
    int ok = 0;
    size_t i = 0;
    for (JsonObject o : arr) {
        JsonVariant v = o["current"]["temperature_2m"];
        if (!v.isNull() && v.is<float>()) {
            out[i] = v.as<float>();
            ok++;
        } else {
            out[i] = NAN;
        }
        i++;
    }
    return ok;
}
