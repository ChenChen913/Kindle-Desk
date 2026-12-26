#include <assert.h>
#include <stdio.h>
#include "../native/place_time.h"

#ifdef NDEBUG
#error Run with assertions
#endif
int main(void)
{
    unsigned zone;
    int offset,y,m,d,h,min,sec,n=0;
    long long utc;
    PlaceClock t;
    while (scanf("%u %lld %d %d %d %d %d %d %d",&zone,&utc,&offset,&y,&m,&d,&h,&min,&sec)==9) {
        assert(place_time(zone,utc,&t) && t.offset_minutes==offset);
        assert(t.local.tm_year+1900==y && t.local.tm_mon+1==m && t.local.tm_mday==d);
        assert(t.local.tm_hour==h && t.local.tm_min==min && t.local.tm_sec==sec);
        n++;
    }
    assert(feof(stdin) && n>63000);
    assert(!place_time(sizeof zone_spans/sizeof *zone_spans,ZONE_BEGIN,&t) && !place_time(1,ZONE_END,&t));
    assert(!place_time(0,ZONE_BEGIN-1,&t) && !place_time(0,ZONE_BEGIN,NULL));
    assert(place_time(4,ZONE_BEGIN,&t) && t.offset_minutes==345);
    assert(place_time(3,ZONE_BEGIN,&t) && t.local.tm_year+1900==1998);
    assert(place_matches(1,1,0,ZONE_BEGIN+60,ZONE_BEGIN));
    assert(!place_matches(1,2,0,ZONE_BEGIN+60,ZONE_BEGIN));
    assert(!place_matches(1,1,0,ZONE_BEGIN+16*3600,ZONE_BEGIN+16*3600-1));
    printf("place-time=ok samples=%d transitions=%zu invalid-zone=ok city-key=ok midnight=ok\n",
           n,sizeof zone_steps/sizeof *zone_steps);
    return 0;
}
