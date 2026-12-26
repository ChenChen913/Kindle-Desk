#ifndef DESK_WEATHER_STORE_H
#define DESK_WEATHER_STORE_H
#include "weather.h"
#include "weather_site.h"
#include "timer_store.h"

#define WEATHER_PREF TIMING_PATH "weather-v1.cfg"
enum { WX_BYTES=61 };
static int weather_pref(void)
{
    char buf[7];
    int n=read_record(WEATHER_PREF,buf,6);
    if (n!=1) return n;
    if (!memcmp(buf,"DWN 0\n",6)) return 0;
    return !memcmp(buf,"DWN 1\n",6)?1:-1;
}

static int weather_set(int enabled)
{
    return !storage_active() && weather_pref()>=0 &&
        write_record(WEATHER_PREF,enabled?"DWN 1\n":"DWN 0\n",6) && weather_pref()==enabled;
}

/* Every city has its own cache. Leave the unscoped legacy file untouched. */
static const char *weather_path(char path[96])
{
    snprintf(path,96,TIMING_PATH "weather-%s.dat",here()->key);
    return path;
}
static int weather_pack(char buf[WX_BYTES+1],Weather w)
{
    return snprintf(buf,WX_BYTES+1,"DW1 %s %010lld %010lld %02d %04d %04d %04d\n",
        here()->key,w.observed,w.fetched,w.code,w.temp+1000,w.low+1000,w.high+1000)==WX_BYTES;
}

static int weather_read(Weather *out,long long wall)
{
    char b[WX_BYTES+1],canonical[WX_BYTES+1];
    char path[96];
    if (!active_place || read_record(weather_path(path),b,WX_BYTES)!=1) return 0;
    Weather w={timer_decimal(b+21,10),timer_decimal(b+32,10),(int)timer_decimal(b+43,2),
        (int)timer_decimal(b+46,4)-1000,(int)timer_decimal(b+51,4)-1000,(int)timer_decimal(b+56,4)-1000};
    if (weather_age(&w,wall)==SHOW_DAYLIGHT || !weather_pack(canonical,w) ||
        memcmp(b,canonical,WX_BYTES)) return 0;
    *out=w;
    return 1;
}

static int weather_write(Weather w)
{
    char buf[WX_BYTES+1],path[96];
    return active_place && !storage_active() && weather_age(&w,w.fetched)!=SHOW_DAYLIGHT &&
        weather_pack(buf,w) && write_record(weather_path(path),buf,WX_BYTES);
}
#endif
