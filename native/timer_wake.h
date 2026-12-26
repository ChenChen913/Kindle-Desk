#ifndef DESK_TIMER_WAKE_H
#define DESK_TIMER_WAKE_H
#include <sys/prctl.h>

/* Kindle powerd accepts a relative rtcWakeup only while readyToSuspend.
 * RTC resumes the CPU. wakeUp is a separate, single request for the screen.
 * Never touch the system's wakealarm file, power button or passcode. */
static struct {
    int fd, armed, attempted, sleeping, wake_sent;
    pid_t pid;
    long long deadline, check_at;
    char line[192];
    size_t used;
} wake={.fd=-1};

static void wake_disconnect(void)
{
    if (wake.fd>=0) close(wake.fd);
    wake.fd=-1;
    if (wake.pid>0) {
        kill(wake.pid,SIGKILL);
        while (waitpid(wake.pid,NULL,0)<0 && errno==EINTR) {}
    }
    wake.pid=0;
    wake.used=0;
}

static int wake_listen(void)
{
#ifdef CLOCK_HOST_TEST
    return 0;
#else
    const char *paths[]={"/usr/bin/lipc-wait-event","/bin/lipc-wait-event",
                         "/usr/sbin/lipc-wait-event","/sbin/lipc-wait-event"};
    const char *path=NULL;
    for (unsigned i=0;i<sizeof paths/sizeof *paths;i++)
        if (!access(paths[i],X_OK)) { path=paths[i]; break; }
    int pair[2];
    if (!path || pipe2(pair,O_CLOEXEC)) return 0;
    if (fcntl(pair[0],F_SETFL,O_NONBLOCK)<0) { close(pair[0]); close(pair[1]); return 0; }
    pid_t parent=getpid();
    pid_t child=fork();
    if (!child) {
        if (prctl(PR_SET_PDEATHSIG,SIGKILL) || getppid()!=parent) _exit(1);
        close(pair[0]);
        close(xcb_get_file_descriptor(g.conn));
        if (power_fd>=0) close(power_fd);
        if (dup2(pair[1],STDOUT_FILENO)<0) _exit(1);
        close(pair[1]);
        execl(path,path,"-m","com.lab126.powerd",
              "readyToSuspend,wakeupFromSuspend,goingToScreenSaver,outOfScreenSaver",(char *)NULL);
        _exit(127);
    }
    close(pair[1]);
    if (child<0) { close(pair[0]); return 0; }
    wake.pid=child;
    wake.fd=pair[0];
    return 1;
#endif
}

static void wake_sync(void)
{
    int hold=countdown.state!=TIMER_READY;
    if (timer_hold!=hold) {
        timer_hold=hold;
        next_idle_check=0;
        printf("timer-hold=%d\n",hold);
    }
    long long due=countdown.state==TIMER_RUNNING && !countdown.watch?countdown.due_utc:0;
    if (due==wake.deadline) return;
    wake_disconnect();
    wake.deadline=due;
    wake.armed=wake.attempted=wake.sleeping=wake.wake_sent=0;
    wake.check_at=0;
    if (due) printf("timer-listener=%s\n",wake_listen()?"started":"poll");
}

static int wake_allowed(void)
{
    if (countdown.watch || countdown.state!=TIMER_RUNNING || storage_active()) return 0;
    int level=property("battLevel",-1,100);
    return level>10 || (level>=0 && external_supply(property("isCharging",-1,1))==1);
}

static void wake_schedule(void)
{
    if (wake.armed || wake.attempted || !wake_allowed()) return;
    long long left=timer_remaining(countdown,timer_now());
    if (!left) return;
    int seconds=(int)((left+999)/1000);
    if (seconds<1 || seconds>60*TIMER_MAX_MINUTES) return;
    wake.attempted=1;
    wake.armed=power_command("rtcWakeup",seconds,seconds)==seconds;
    printf("timer-rtc=%s seconds=%d\n",wake.armed?"accepted":"failed",seconds);
}

static void wake_event(const char *event)
{
    if (strstr(event,"readyToSuspend")) {
        wake.sleeping=1;
        wake_schedule();
    } else if (strstr(event,"wakeupFromSuspend")) {
        puts("timer-resume=1");
        wake.armed=wake.attempted=0;
        wake.check_at=0;
    } else if (strstr(event,"outOfScreenSaver")) {
        wake.sleeping=wake.armed=wake.attempted=0;
    } else if (strstr(event,"goingToScreenSaver")) {
        wake.sleeping=1; wake.check_at=0;
    }
}

static void wake_events(void)
{
    char chunk[256];
    for (int i=0;wake.fd>=0 && i<4;i++) {
        ssize_t n=read(wake.fd,chunk,sizeof chunk);
        if (n<0 && (errno==EINTR || errno==EAGAIN)) break;
        if (n<=0) { wake_disconnect(); puts("timer-listener=poll"); break; }
        for (ssize_t j=0;j<n;j++) {
            if (chunk[j]=='\n') {
                wake.line[wake.used]=0;
                wake_event(wake.line);
                wake.used=0;
            } else if (wake.used+1<sizeof wake.line) wake.line[wake.used++]=chunk[j];
        }
    }
}

static void wake_service(long long now)
{
    wake_sync();
    if (!wake.deadline) return;
    wake_events();
    if (!timer_remaining(countdown,timer_now())) {
        if (wake.wake_sent) return;
        wake.wake_sent=1;
        int state=property("state",-1,1);
        if (state==POWER_SLEEPING || state==POWER_SUSPENDING) {
            int sent=wake_allowed() && power_command("wakeUp",1,1)==1;
            printf("timer-wake=%s state=%d\n",sent?"accepted":"unavailable",state);
        } else printf("timer-wake=%s\n",state==POWER_ACTIVE?"already-active":"unknown");
        return;
    }
    /* Some firmwares lack the event tool or buffer its output. Only probe
     * during lock, and stop polling the property once an alarm was armed. */
    if ((covered || wake.sleeping) && !wake.armed && now>=wake.check_at) {
        wake.check_at=now+2000;
        int state=property("state",-1,1);
        if (state==POWER_SUSPENDING) wake_schedule();
        else if (state==POWER_SLEEPING || state==POWER_ACTIVE) wake.attempted=0;
    }
}

static int wake_delay(long long now,int delay)
{
    if (!wake.deadline || wake.wake_sent) return delay;
    if ((covered || wake.sleeping) && !wake.armed && wake.check_at-now<delay)
        delay=wake.check_at<=now?1:(int)(wake.check_at-now);
    return timer_delay(timer_remaining(countdown,timer_now()),0,delay);
}
#endif
