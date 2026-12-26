#ifndef DESK_TRAVEL_H
#define DESK_TRAVEL_H
#include <wchar.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "place_time.h"

typedef struct {
    const wchar_t *name;
    unsigned zone;
    const char *key,*coords;
    unsigned region;
    const char *iso;
    double lat,lon;
    const char *pinyin,*initials,*english;
} Place;
#include "travel_catalog.h"

enum { PLACE_COUNT=sizeof places/sizeof *places, REGIONS=sizeof region_names/sizeof *region_names };
/* The weather child inherits this selection at fork. A place change first
 * closes the former child's private socket and waits for it to stop. */
enum { SAVED_CITY=PLACE_COUNT, PREVIEW_CITY, ZONE_COUNT=sizeof zone_spans/sizeof *zone_spans };
/* No pointers or remote text markup cross the worker boundary. */
typedef struct {
    int32_t latitude,longitude; /* degrees times 100000 */
    char name[25],iso[3],zone[36];
} CityHit;
enum { HIT_LIMIT=5 };
typedef struct { int count; CityHit hits[HIT_LIMIT]; } CityResults;
typedef struct {
    Place place;
    wchar_t label[26];
    char key[17],coords[80],iso[3];
} CustomCity;
extern unsigned active_place;
extern CustomCity custom_city[2];
static inline const Place *place_at(unsigned id)
{
    return id<PLACE_COUNT?places+id:&custom_city[id-SAVED_CITY].place;
}
static inline const Place *here(void) { return place_at(active_place); }
static inline int city_zone(const char *name)
{
    for (int i=0;i<ZONE_COUNT;i++) if (!strcmp(name,zone_spans[i].name)) return i;
    return -1;
}
static inline int custom_prepare(CustomCity *out,const CityHit *hit)
{
    if (hit->name[24] || hit->zone[35] || hit->iso[2] || !hit->name[0] ||
        hit->latitude < -9000000 || hit->latitude>9000000 ||
        hit->longitude < -18000000 || hit->longitude>18000000) return 0;
    for (int i=0;i<2;i++) if (hit->iso[i]<'A' || hit->iso[i]>'Z') return 0;
    int zone=city_zone(hit->zone);
    if (zone<0) return 0;
    *out=(CustomCity){0};
    for (int i=0;hit->name[i];i++) {
        if (!strchr("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -.",hit->name[i])) return 0;
        out->label[i]=hit->name[i];
    }
    memcpy(out->iso,hit->iso,3);
    double lat=hit->latitude/100000.,lon=hit->longitude/100000.;
    unsigned long long site=((unsigned long long)zone<<51)|
        ((unsigned long long)(hit->latitude+9000000)<<26)|(unsigned)(hit->longitude+18000000);
    snprintf(out->key,sizeof out->key,"U%015llx",site);
    snprintf(out->coords,sizeof out->coords,"latitude=%.5f&longitude=%.5f",lat,lon);
    out->place=(Place){out->label,(unsigned)zone,out->key,out->coords,REGIONS,out->iso,lat,lon,"","",""};
    return 1;
}
int search_cities(const char *term,CityResults *results);

/* CITY or CITY,CC. A country filter must not be interpreted as a province. */
static inline int city_query(const char *term,const char **country)
{
    *country=NULL;
    if (!term || strlen(term)>30) return 0;
    int letters=0;
    for (;*term && *term!=',';term++) {
        if (*term>='A' && *term<='Z') letters++;
        else if (*term!=' ' && *term!='-') return 0;
    }
    if (letters<2) return 0;
    if (*term) {
        term++;
        while (*term==' ') term++;
        if (strlen(term)!=2 || term[0]<'A' || term[0]>'Z' || term[1]<'A' || term[1]>'Z') return 0;
        *country=term;
    }
    return 1;
}

static inline int local_clock(unsigned id,long long utc,PlaceClock *out)
{
    if (id>PREVIEW_CITY || !place_at(id)->name) return 0;
    if (place_time(place_at(id)->zone,utc,out)) return 1;
    if (place_at(id)->zone!=0) return 0;
    time_t shifted=(time_t)(utc+28800);
    out->offset_minutes=480;
    out->local_day=shifted/86400;
    return gmtime_r(&shifted,&out->local)!=NULL;
}

static inline long long local_day(long long utc)
{
    PlaceClock t;
    return local_clock(active_place,utc,&t)?t.local_day:-1;
}

static inline int local_offset(long long utc)
{
    PlaceClock t;
    return local_clock(active_place,utc,&t)?t.offset_minutes:480;
}

static inline void zone_label(wchar_t buf[16],int minutes)
{
    int a=minutes<0?-minutes:minutes;
    swprintf(buf,16,a%60?L"UTC%lc%02d:%02d":L"UTC%lc%02d",
             (wint_t)(minutes<0?L'-':L'+'),a/60,a%60);
}

/* Calendar day with 1970-01-01 as day zero. Use the offset at each event,
 * not the current offset, on the two days when the clocks change. */
static inline long long civil_day(const struct tm *t)
{
    int y=t->tm_year+1899;
    return (y-1969)*365LL+y/4-y/100+y/400-477+t->tm_yday;
}

/* Evaluate only the selected city. Same two iterations as daily_data.sun,
 * without a 731-day array for every city in the catalogue. */
static inline int sun_minutes(const Place *p,int row,int sign,int *result)
{
    const double rad=3.141592653589793/180.,phi=p->lat*rad;
    double minute=720+sign*360;
    int days=row<365?365:366,day=row<365?row:row-365;
    for (int pass=0;pass<2;pass++) {
        double g=360*rad*(day+minute/1440-.5)/days;
        double e=229.18*(.000075+.001868*cos(g)-.032077*sin(g)-.014615*cos(2*g)-.040849*sin(2*g));
        double v=.006918-.399912*cos(g)+.070257*sin(g)-.006758*cos(2*g)+
                 .000907*sin(2*g)-.002697*cos(3*g)+.00148*sin(3*g);
        double x=cos(90.833*rad)/(cos(phi)*cos(v))-tan(phi)*tan(v);
        if (x < -1 || x > 1) return x < -1 ? -2 : -3;
        minute=720-4*p->lon-e+sign*4*acos(x)/rad;
    }
    *result=(int)floor(minute+.5);
    return 1;
}

/* Do not turn a lone crossing on the edge of the polar season into
 * a fictitious sunrise or a whole day of continuous light. */
static inline int polar_day(const Place *p,int row)
{
    int unused;
    int a=sun_minutes(p,row,-1,&unused),b=sun_minutes(p,row,1,&unused);
    return a==b && a<0?a:-1;
}

static inline const wchar_t *solar_notice(int state)
{
    return state==-2?L"极昼   ·   太阳全天在地平线上方":
           state==-3?L"极夜   ·   今天没有日出":L"当天日照数据不可用";
}

static inline int travel_sun(unsigned id,const struct tm *t,int row,int *rise,int *set)
{
    if (!id || id>PREVIEW_CITY || row<0 || row>=731) return 0;
    long long day=civil_day(t);
    int result[2];
    for (int i=0;i<2;i++) {
        int minutes;
        if (sun_minutes(place_at(id),row,i?1:-1,&minutes)!=1) return 0;
        PlaceClock event;
        long long instant=day*86400+minutes*60;
        if (!local_clock(id,instant,&event)) return 0;
        if (event.local_day!=day && (!local_clock(id,instant+(day-event.local_day)*86400,&event) ||
            day!=event.local_day)) return 0;
        result[i]=event.local.tm_hour*60+event.local.tm_min;
    }
    *rise=result[0]; *set=result[1];
    return *rise<*set;
}
#endif
