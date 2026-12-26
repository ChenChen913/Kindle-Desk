#ifndef DESK_WEATHER_H
#define DESK_WEATHER_H
#include "clock.h"
#include <stddef.h>

enum { CLEAR, PARTLY, CLOUD, RAIN, DOWNPOUR, SNOW, THUNDER, FOG, CONDITIONS };
enum { WX_IDLE, WX_PENDING, WX_OK, WX_RADIO, WX_OFFLINE, WX_POWER, WX_NETWORK,
       WX_TLS, WX_HTTP, WX_DATA, WX_TIMEOUT, WX_UNSAVED, WX_CONFIG,
       WX_RADIO_UNKNOWN, WX_DNS, WX_CONNECT, WX_HANDSHAKE_TIMEOUT,
       WX_READ_TIMEOUT, WX_WORKER, WX_RANDOM, WX_ROOTS, WX_SETUP };
typedef struct {
    long long observed, fetched;
    int code, temp, low, high; /* tenths of a degree Celsius */
} Weather;
int weather_kind(int code);
WeatherView weather_age(const Weather *w,long long now);
int weather_decode(const char *data,size_t length,long long now,Weather *out);
int weather_fetch(Weather *out);
int locate_city(unsigned *id);
#endif
