#include "../native/clock.h"
#include <stdio.h>
#include <assert.h>
#include <limits.h>
#ifdef NDEBUG
#error Tests require assertions
#endif
static void rotations(void) {
    unsigned count=0;
    for (int r=PORTRAIT;r<=CW270;r++) {
        Display d={1072,1448,(Rotation)r};
        Point wh=logical_size(d), p, q;
        assert(wh.x==(r==PORTRAIT?1072:1448) && wh.y==(r==PORTRAIT?1448:1072));
        assert(!to_panel(d,(Point){wh.x,0},&p) && !to_panel(d,(Point){-1,0},&p));
        assert(!to_logical(d,(Point){0,d.h},&p) && !to_logical(d,(Point){0,-1},&p));
        assert(to_panel(d,(Point){0,0},&p));
        assert(p.x==(r==CW90?1071:0) && p.y==(r==CW270?1447:0));
        for (int y=0;y<wh.y;y++) for(int x=0;x<wh.x;x++) {
            assert(to_panel(d,(Point){x,y},&p));
            assert(to_logical(d,p,&q));
            assert(q.x==x && q.y==y);
            count++;
        }
    }
    printf("Rotation: %u logical -> panel -> touch round trips OK\n",count);
}
int main(void) {
    rotations();
    Session s={.foreground=true};
    assert(hold_request(IN_CLOCK,s)==REQUEST_HOLD);
    assert(hold_request(ON_CHARGER,s)==RELEASE_OWN_HOLD);
    s.external_power=true;
    assert(hold_request(ON_CHARGER,s)==REQUEST_HOLD);
    assert(hold_request(FOLLOW_SYSTEM,s)==RELEASE_OWN_HOLD);
    s.usb_storage=true; assert(hold_request(IN_CLOCK,s)==RELEASE_OWN_HOLD);
    s.usb_storage=false; s.manual_sleep=true;
    assert(hold_request(IN_CLOCK,s)==RELEASE_OWN_HOLD);
    s.manual_sleep=false; s.external_power=false; s.low_battery=true;
    assert(hold_request(IN_CLOCK,s)==RELEASE_OWN_HOLD);
    s.low_battery=false; s.legacy_flag=true;
    assert(hold_request(FOLLOW_SYSTEM,s)==LEGACY_CONFLICT);
    s.foreground=false; assert(hold_request(IN_CLOCK,s)==RELEASE_OWN_HOLD);
    assert(light_step(0,-1,24)==0 && light_step(24,1,24)==24);
    assert(light_step(-1,1,24)==-1 && light_step(6,INT_MAX,24)==24);
    assert(light_step(1,INT_MIN,24)==0 && light_step(0,1,24)==1);
    assert(restore_allowed(0,6,6) && !restore_allowed(9,6,5));
    assert(!restore_allowed(7,-1,-1) && !restore_allowed(-1,7,7));
    puts("Light bounds, conditional restore and keep-awake policy OK");
    assert(weather_view(true,true,2699)==SHOW_CURRENT);
    assert(weather_view(true,true,2700)==SHOW_CACHED);
    assert(weather_view(true,true,10799)==SHOW_CACHED);
    assert(weather_view(true,true,10800)==SHOW_DAYLIGHT);
    assert(weather_view(true,false,1)==SHOW_DAYLIGHT);
    assert(weather_view(true,true,-61)==SHOW_DAYLIGHT);
    assert(weather_view(false,true,1)==SHOW_DAYLIGHT);
    for(unsigned i=0;i<32;i++)
        assert(may_fetch(i&1,i&2,i&4,i&8,i&16)==(i==23));
    unsigned backoff[]={20,5,10,20,40,40};
    for(unsigned i=0;i<6;i++) assert(retry_minutes(i)==backoff[i]);
    puts("Wi-Fi gate (32 combinations), weather age and backoff OK");
    assert(changed_digits(-1,0)==15 && changed_digits(599,600)==15);
    assert(changed_digits(567,568)==8 && changed_digits(1439,0)==15);
    unsigned total=0;
    for(int m=0;m<1440;m++) {
        assert(changed_digits(m,m)==0);
        unsigned mask=changed_digits(m,(m+1)%1440);
        assert(mask & 8u);
        for(;mask;mask>>=1) total+=mask&1u;
    }
    assert(total==1611);
    printf("1440 minute transitions, %u changed digit slots (logical only) OK\n",total);
    return 0;
}
