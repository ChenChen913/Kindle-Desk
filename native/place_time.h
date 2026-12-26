#ifndef DESK_PLACE_TIME_H
#define DESK_PLACE_TIME_H
#include <time.h>
#include <stdint.h>

/* UTC never changes when the selected place changes. */
struct ZoneChange { uint32_t start; int16_t minutes; };
struct ZoneSpan { const char *name; unsigned first, length; };
#include "zone_table.h"

typedef struct {
    struct tm local;
    int offset_minutes;
    long long local_day;
} PlaceClock;

static inline int place_time(unsigned zone,long long utc,PlaceClock *out)
{
    if (!out || zone>=sizeof zone_spans/sizeof *zone_spans || utc<ZONE_BEGIN || utc>=ZONE_END)
        return 0;
    struct ZoneSpan span=zone_spans[zone];
    unsigned low=span.first,high=low+span.length;
    while (low+1<high) {
        unsigned mid=(low+high)/2;
        if (zone_steps[mid].start<=utc) low=mid;
        else high=mid;
    }
    int offset=zone_steps[low].minutes;
    long long seconds=utc+offset*60LL;
    time_t stamp=(time_t)seconds;
    if ((long long)stamp!=seconds || !gmtime_r(&stamp,&out->local)) return 0;
    out->offset_minutes=offset;
    out->local_day=seconds/86400;
    return 1;
}

/* Check location identity even if two cities share one timezone. Existing
 * freshness and expiry checks must still run after this location check. */
static inline int place_matches(unsigned active,unsigned source,unsigned zone,long long now,long long observed)
{
    PlaceClock a,b;
    return active==source && place_time(zone,now,&a) && place_time(zone,observed,&b) &&
           a.local_day==b.local_day;
}
#endif
