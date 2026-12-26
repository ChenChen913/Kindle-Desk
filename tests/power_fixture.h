/* Keep the same helper process, socket, command timeouts and parser as the
 * device build. The fake command below can never call a real power service. */
#include <sys/mman.h>
typedef struct {
    int level,writes,fail,legacy;
    int inhibit,charging,online,usb,inactive,battery,pulses;
    int alarms,rtc_seconds,wakes;
    int wireless,wifi,weather_calls,weather_status,radio_unreadable,typed_reads;
} Fixture;
static Fixture *fixture;
static const char *tool(int set)
{
    if (!fixture || (fixture->fail==5 && set)) return NULL;
    return "fixture";
}
static int legacy_flag(void) { return fixture?fixture->legacy:-1; }
static void command_child(const char *path,const char *key,int target)
{
    (void)path;
    if (!strcmp(key,"rtcWakeup")) {
        if (fixture->inactive!=3 || fixture->fail==7) _exit(1);
        ++fixture->alarms; fixture->rtc_seconds=target;
        _exit(0);
    }
    if (!strcmp(key,"wakeUp")) {
        if (target!=1 || fixture->fail==8) _exit(1);
        ++fixture->wakes;
        _exit(0);
    }
    if (!strcmp(key,"touchScreenSaverTimeout")) {
        if (fixture->fail==6 || target!=1) _exit(1);
        ++fixture->pulses;
        _exit(0);
    }
    if (target>=0) {
        if (fixture->fail==3) _exit(2);
        ++fixture->writes;
        fixture->level=target;
        _exit(0);
    }
    if (!strcmp(key,"flIntensity")) {
        if (fixture->fail==1) { puts("oops 8"); _exit(0); }
        if (fixture->fail==2) sleep(4);
        printf("%d\n",fixture->level);
    } else if (!strcmp(key,"wirelessEnable")) {
        if (fixture->radio_unreadable) _exit(1);
        printf("%d\n",fixture->wireless);
    } else if (!strcmp(key,"wirelessEnableInt")) {
        fixture->typed_reads++;
        if (fixture->radio_unreadable==2) _exit(1);
        printf("%d\n",fixture->wireless);
    } else if (!strcmp(key,"activeInterface")) puts(fixture->wifi==2?" WiFi  ":fixture->wifi?"wifi":"none");
    else if (!strcmp(key,"flMaxIntensity")) puts("25");
    else if (!strcmp(key,"battLevel")) printf("%d\n",fixture->battery);
    else if (!strcmp(key,"isCharging")) printf("%d\n",fixture->charging);
    else if (!strcmp(key,"preventScreenSaver")) printf("%d\n",fixture->inhibit);
    else if (!strcmp(key,"state")) puts(fixture->inactive==1?"screenSaver":
        fixture->inactive==3?"readyToSuspend":fixture->inactive?"?":"active");
    else _exit(1);
    _exit(0);
}
