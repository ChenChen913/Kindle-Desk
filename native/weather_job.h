#ifndef DESK_WEATHER_JOB_H
#define DESK_WEATHER_JOB_H
#include "weather_store.h"
#include <sys/prctl.h>

typedef struct { int result; Weather value; unsigned city; CityResults found; } WeatherReply;
static CityResults city_results;
static char city_term[31];
static int lookup_status;
typedef struct {
    Weather data;
    WeatherView view;
    int enabled, status, fd, cooling;
    pid_t pid;
    unsigned failures;
    long long deadline, due, manual_after, last_wall;
} WeatherState;
static WeatherState wx={.fd=-1};
static int place_error;
static int place_commit(unsigned id,long long wall,int located);
#define GEO_PREF TIMING_PATH "auto-city-v1.cfg"
static int geo_enabled,geo_busy,geo_status;
static long long geo_due;

static int geo_read(void)
{
    char data[7];
    int rc=read_record(GEO_PREF,data,6);
    if (rc!=1) return rc;
    if (!memcmp(data,"IP1 1\n",6)) return 1;
    return memcmp(data,"IP1 0\n",6)?-1:0;
}

static void weather_load(long long wall)
{
    int enabled=weather_pref();
    wx=(WeatherState){.enabled=enabled>0,.fd=-1,.status=enabled<0?WX_CONFIG:WX_IDLE};
    if (!place_error && wx.enabled && weather_read(&wx.data,wall)) {
        wx.view=weather_age(&wx.data,wall);
        wx.due=wx.data.fetched+retry_minutes(0)*60;
    }
    printf("weather-start=%d cache=%d\n",enabled,wx.view);
}

static int weather_full(void)
{
    return !choice.lite && (choice.face==CALENDAR || choice.face==HANDS);
}

static int weather_worker(Weather *out,unsigned *city,CityResults *found)
{
    if (storage_active() || property("battLevel",-1,100)<=10 ||
        property("state",-1,1)!=POWER_ACTIVE) return WX_POWER;
    int radio=property("wirelessEnable",-1,1);
    if (radio<0) {
        /* Try an explicitly typed read if the untyped query failed.
         * A confirmed zero is final. Never toggle the system radio. */
        radio=property("wirelessEnableInt",-1,1);
        printf("weather-radio-recheck=%d\n",radio);
    }
    if (radio!=1) return radio<0?WX_RADIO_UNKNOWN:WX_RADIO;
    int connected=property("activeInterface",-1,1);
    printf("weather-stage=wifi radio=%d active=%d\n",radio,connected);
    if (found) {
        if (covered || connected!=1) return WX_OFFLINE;
#ifdef CLOCK_HOST_TEST
        if (fixture->weather_status) return fixture->weather_status;
        found->count=1;
        found->hits[0]=(CityHit){6414660,-2194260,"Reykjavik","IS","Atlantic/Reykjavik"};
        return WX_OK;
#else
        return search_cities(city_term,found);
#endif
    }
    if (city) {
        if (!geo_enabled || geo_read()!=1 || covered || connected!=1) return WX_OFFLINE;
#ifdef CLOCK_HOST_TEST
        if (fixture->weather_status) return fixture->weather_status;
        *city=1;
        return WX_OK;
#else
        return locate_city(city);
#endif
    }
    if (!may_fetch(wx.enabled,weather_full(),!covered,radio!=1,connected==1)) return WX_OFFLINE;
#ifdef CLOCK_HOST_TEST
    ++fixture->weather_calls;
    if (fixture->weather_status==WX_WORKER) _exit(23);
    if (fixture->weather_status==WX_TIMEOUT) sleep(30);
    if (fixture->weather_status) return fixture->weather_status;
    long long wall=time(NULL);
    *out=(Weather){wall,wall,61,73,15,123};
    int result=WX_OK;
#else
    int result=weather_fetch(out);
#endif
    if (result!=WX_OK) return result;
    if (weather_age(out,time(NULL))==SHOW_DAYLIGHT) return WX_DATA;
    puts("weather-stage=cache");
    return weather_write(*out)?WX_OK:WX_UNSAVED;
}

/* One request at a time. The only IPC payload is a bounded parsed reply.
 * The parent owns the watchdog even if the resolver stalls. */
enum { NET_WEATHER, NET_AUTO, NET_SEARCH };
static int network_spawn(long long now,int geo)
{
    int pair[2];
    if (socketpair(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0,pair)) return 0;
    pid_t parent=getpid(),pid=fork();
    if (!pid) {
        if (prctl(PR_SET_PDEATHSIG,SIGKILL) || getppid()!=parent) _exit(1);
        alarm(15);
        close(pair[0]);
        close(xcb_get_file_descriptor(g.conn));
        if (power_fd>=0) close(power_fd);
        puts(geo?"city-stage=power":"weather-stage=power");
        WeatherReply reply={0};
        reply.result=weather_worker(&reply.value,geo==NET_AUTO?&reply.city:NULL,
                                    geo==NET_SEARCH?&reply.found:NULL);
        _exit(write(pair[1],&reply,sizeof reply)==sizeof reply?0:1);
    }
    close(pair[1]);
    if (pid<0) { close(pair[0]); return 0; }
    wx.pid=pid;
    wx.fd=pair[0];
    wx.deadline=now+15000;
    if (geo==NET_SEARCH) { geo_busy=geo; lookup_status=WX_PENDING; return 1; }
    if (geo==NET_AUTO) { geo_busy=geo; geo_status=WX_PENDING; return 1; }
    wx.manual_after=now+30000;
    wx.status=WX_PENDING;
    return 1;
}

static int weather_spawn(long long now) { return network_spawn(now,0); }

/* A closed socket before the watchdog fires can be an abnormal exit.
 * Record that separately from a timed out network request. */
static int stop_worker(void)
{
    int status=0;
    if (wx.fd>=0) close(wx.fd);
    wx.fd=-1;
    if (wx.pid>0) {
        pid_t done;
        do { done=waitpid(wx.pid,&status,WNOHANG); } while (done<0 && errno==EINTR);
        if (!done) {
            kill(wx.pid,SIGKILL);
            while (waitpid(wx.pid,&status,0)<0 && errno==EINTR) {}
        }
    }
    wx.pid=0;
    if (wx.status==WX_PENDING) wx.status=WX_IDLE;
    return status;
}

static int weather_stop(void)
{
    if (geo_busy==NET_SEARCH) lookup_status=WX_IDLE;
    else if (geo_busy) geo_status=WX_IDLE;
    geo_busy=0;
    return stop_worker();
}

/* A new weather preference is never consent to a location lookup. */
static int geo_set(int on)
{
    if (!on && geo_busy) weather_stop();
    if (!on) geo_enabled=0;
    if (storage_active() || geo_read()<0 ||
        !write_record(GEO_PREF,on?"IP1 1\n":"IP1 0\n",6) || geo_read()!=on) {
        geo_status=WX_CONFIG;
        return 0;
    }
    geo_enabled=on;
    geo_status=WX_IDLE;
    geo_due=0;
    return 1;
}

static void weather_complete(WeatherReply reply,long long wall)
{
    if (geo_busy==NET_SEARCH) {
        weather_stop();
        lookup_status=reply.result;
        city_results=reply.found;
        if (lookup_status!=WX_OK || city_results.count<1 || city_results.count>HIT_LIMIT)
            city_results.count=0;
        return;
    }
    if (geo_busy) {
        weather_stop();
        geo_status=reply.result;
        if (geo_status==WX_OK && (!geo_enabled || geo_read()!=1 ||
            !place_commit(reply.city,wall,1))) geo_status=WX_UNSAVED;
        geo_due=wall+(geo_status==WX_OK?21600:geo_status==WX_RADIO ||
            geo_status==WX_OFFLINE?300:1800);
        printf("city-result=%d\n",geo_status);
        return;
    }
    weather_stop();
    int ok=reply.result==WX_OK || reply.result==WX_UNSAVED;
    if (ok && weather_age(&reply.value,wall)==SHOW_DAYLIGHT) {
        reply.result=WX_DATA;
        ok=0;
    }
    if (ok) { wx.data=reply.value; wx.failures=0; }
    else if (wx.failures<4) ++wx.failures;
    wx.status=reply.result;
    /* An offline check did not contact a server. Allow a manual retry
     * after the local check, keeping the normal automatic backoff. */
    if (wx.status==WX_RADIO || wx.status==WX_RADIO_UNKNOWN || wx.status==WX_OFFLINE)
        wx.manual_after=0;
    wx.due=wall+retry_minutes(wx.failures)*60;
    printf("weather-result=%d retry-min=%u\n",wx.status,retry_minutes(wx.failures));
}

static int weather_service(long long now,long long wall,int visible)
{
    WeatherView before=wx.view;
    int status=wx.status,cooling=wx.cooling;
    int last_geo=geo_status,last_lookup=lookup_status;
    unsigned last_place=active_place;
    int allowed=active_place && !place_error && wx.enabled && visible && weather_full() && countdown.state!=TIMER_FINISHED;
    int locate=geo_enabled && !place_error && visible && (!menu || menu==GEO_PAGE) &&
        countdown.state!=TIMER_FINISHED && !notes_mode;
    if (wx.last_wall && wall<wx.last_wall) { wx.due=0; geo_due=0; }
    wx.last_wall=wall;
    int searching=visible && menu==PLACE_LIST && countdown.state!=TIMER_FINISHED;
    if (wx.pid && (geo_busy==NET_SEARCH?!searching:geo_busy?!locate:!allowed)) weather_stop();
    if (wx.pid) {
        WeatherReply reply={0};
        ssize_t n=recv(wx.fd,&reply,sizeof reply,MSG_DONTWAIT);
        if (n==sizeof reply) weather_complete(reply,wall);
        else if (now>=wx.deadline || n==0) {
            int status=stop_worker();
            int sig=WIFSIGNALED(status)?WTERMSIG(status):0;
            int expired=now>=wx.deadline || sig==SIGALRM;
            printf("weather-stop=worker elapsed-ms=%lld signal=%d exit=%d\n",
                   now-wx.deadline+15000,sig,WIFEXITED(status)?WEXITSTATUS(status):-1);
            weather_complete((WeatherReply){.result=expired?WX_TIMEOUT:WX_WORKER},wall);
        }
        else if (n>0 || (errno!=EAGAIN && errno!=EINTR))
            weather_complete((WeatherReply){.result=WX_NETWORK},wall);
    }
    if (locate && !wx.pid && wall>=geo_due && !storage_active()) {
        if (geo_read()!=1) { geo_enabled=0; geo_status=WX_CONFIG; }
        else if (!network_spawn(now,1)) { geo_status=WX_NETWORK; geo_due=wall+1800; }
    }
    if (allowed && (!menu || menu==WEATHER_PAGE) && !wx.pid && wall>=wx.due &&
        now>=wx.manual_after && !storage_active() && !weather_spawn(now))
        weather_complete((WeatherReply){.result=WX_NETWORK},wall);
    wx.view=wx.enabled?weather_age(&wx.data,wall):SHOW_DAYLIGHT;
    wx.cooling=now<wx.manual_after;
    return last_place!=active_place || last_lookup!=lookup_status || (menu==GEO_PAGE && last_geo!=geo_status) ||
           (menu==WEATHER_PAGE && (before!=wx.view || status!=wx.status || wx.cooling!=cooling)) ||
           (!menu && weather_full() && (before!=wx.view || (status==WX_PENDING &&
             (wx.status==WX_OK || wx.status==WX_UNSAVED))));
}
#endif
