#ifndef DESK_TIMER_STORE_H
#define DESK_TIMER_STORE_H
#include "countdown.h"

#ifdef CLOCK_HOST_TEST
#define TIMING_PATH "build/test-"
#else
#define TIMING_PATH "/mnt/us/DeskClock/"
#endif

#define OLD_TIMER_FILE TIMING_PATH "timer-v1.cfg"
#define DT2_FILE TIMING_PATH "timer-v2.cfg"
#define DT3_FILE TIMING_PATH "timer-v3.cfg"
#define DT4_FILE TIMING_PATH "timer-v4.cfg"
#define TIMER_FILE TIMING_PATH "timer-v5.cfg"
#define TIMER_ORIENT_FILE TIMING_PATH "timer-orientation.cfg"
static int focus_up, plain_up;
static int short_minutes=5, pending_round=1;

/* DT4 adds elapsed segments and the user's focus display direction. */
enum { OLD_TIMER_BYTES=31, DT2_BYTES=34, DT3_BYTES=41, DT4_BYTES=50, TIMER_BYTES=54 };
static int read_record(const char *path,char *buf,int length)
{
    int fd=open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if (fd<0) return errno==ENOENT?0:-1;
    struct stat st;
    int ok=!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_size==length &&
        read(fd,buf,length+1)==length;
    close(fd);
    return ok?1:-1;
}

static int write_record(const char *path,const char *buf,int length)
{
    char name[128];
    int n=snprintf(name,sizeof name,"%s.XXXXXX",path);
    if (n<=0 || n>=(int)sizeof name) return 0;
    int fd=mkstemp(name);
    if (fd<0) return 0;
    int ok=write(fd,buf,length)==length && fsync(fd)==0;
    if (close(fd) || !ok || rename(name,path)) { unlink(name); return 0; }
    return 1;
}
static long long timer_decimal(const char *p,int length)
{
    long long value=0;
    for (int i=0;i<length;i++) {
        if (p[i]<'0' || p[i]>'9') return -1;
        value=value*10+p[i]-'0';
    }
    return value;
}

static int timer_valid(Countdown t,FocusPlan plan)
{
    for (int i=0;i<FOCUS_FIELDS;i++)
        if (plan.minutes[i]<1 || plan.minutes[i]>TIMER_MAX_MINUTES) return 0;
    return t.state>=TIMER_READY && t.state<=TIMER_FINISHED &&
        t.minutes>=1 && t.minutes<=TIMER_MAX_MINUTES &&
        t.round>=0 && t.round<=4 && (t.rest==0 || t.rest==1) &&
        (t.round ? t.minutes==plan_length(plan,t.round,t.rest) : !t.rest) &&
        !(t.rest && t.state==TIMER_READY) &&
        (t.state==TIMER_RUNNING ? t.due_utc>0 && t.due_utc<=9999999999999LL : t.due_utc==0) &&
        (t.watch ? t.watch==1 && !t.round && t.paused_ms>=0 && t.paused_ms<=9999999999999LL &&
            (t.state!=TIMER_READY || t.paused_ms==0) :
            (t.state==TIMER_PAUSED ? t.paused_ms>0 && t.paused_ms<=t.minutes*ONE_MINUTE : t.paused_ms==0));
}

static int read_timer_plan(Countdown *out,FocusPlan *settings)
{
    char b[TIMER_BYTES+1];
    const char *paths[]={TIMER_FILE,DT4_FILE,DT3_FILE,DT2_FILE,OLD_TIMER_FILE};
    const char *prefix[]={"DT5 ","DT4 ","DT3 ","DT2 ","DT1 "};
    const int lengths[]={TIMER_BYTES,DT4_BYTES,DT3_BYTES,DT2_BYTES,OLD_TIMER_BYTES};
    int i=0;
    for (;i<5;i++) {
        int status=read_record(paths[i],b,lengths[i]);
        if (status<0) return -1;
        if (status>0) break;
    }
    if (i==5) return 0;
    int legacy=i==4, extra=i<2?6:0;
    if (memcmp(b,prefix[i],4) || b[5]!=' ' || b[8]!=' ' || b[22]!=' ' ||
        b[lengths[i]-1]!='\n' || (!legacy && b[30+extra]!=' ') ||
        (i<3 && b[33+extra]!=' ') || (i<2 && b[46]!=' ')) return -1;
    FocusPlan plan=focus_defaults;
    if (i<3) for (int k=0;k<FOCUS_FIELDS;k++)
        plan.minutes[k]=(int)timer_decimal(b+34+extra+2*k,2);
    Countdown t={.state=(int)timer_decimal(b+4,1),.minutes=(int)timer_decimal(b+6,2),
        .due_utc=timer_decimal(b+9,13),.paused_ms=timer_decimal(b+23,7+extra),
        .round=legacy?0:(int)timer_decimal(b+31+extra,1),
        .rest=legacy?0:(int)timer_decimal(b+32+extra,1),
        .watch=i>1?0:(int)timer_decimal(b+47,1)};
    int up=i>1?0:(int)timer_decimal(b+48,1);
    if (up<0 || up>1 || !timer_valid(t,plan)) return -1;
    int plain=i?0:(int)timer_decimal(b+49,1);
    int saved_minutes=i?(t.round?5:t.minutes):(int)timer_decimal(b+50,2);
    int saved_round=i?(t.round?t.round:1):(int)timer_decimal(b+52,1);
    if (plain<0 || plain>1 || saved_minutes<1 || saved_minutes>99 ||
        saved_round<1 || saved_round>4) return -1;
    if (settings) {
        *settings=plan;
        focus_up=up; plain_up=plain;
        short_minutes=saved_minutes; pending_round=saved_round;
    }
    *out=t;
    return 1;
}

static int timer_read(Countdown *out) { return read_timer_plan(out,NULL); }

static int timer_write(Countdown t)
{
    Countdown old;
    if (!timer_valid(t,focus_plan) || timer_read(&old)<0) return 0;
    char buf[TIMER_BYTES+1];
    int n=snprintf(buf,sizeof buf,"DT5 %d %02d %013lld %013lld %d%d %02d%02d%02d %d%d%d%02d%d\n",
                   t.state,t.minutes,t.due_utc,t.paused_ms,t.round,t.rest,
                   focus_plan.minutes[0],focus_plan.minutes[1],focus_plan.minutes[2],t.watch,focus_up,plain_up,
                   t.round?short_minutes:t.minutes,t.round?t.round:pending_round);
    return n==TIMER_BYTES && write_record(TIMER_FILE,buf,n);
}
#endif
