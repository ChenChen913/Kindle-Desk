#ifndef DESK_GUIDE_HANDOFF_H
#define DESK_GUIDE_HANDOFF_H

/* The script launcher may restore Home when it reaps its child. Dispatch only
 * after the study process is gone. Never retry a start, even on timeout. */
#define GUIDE_BOOK "/mnt/us/documents/使用指南.mobi"
enum GuideState { G_WAIT, G_HOME, G_READER, G_OTHER, G_UNKNOWN };
enum GuideOp { G_APP, G_VIEW, G_POWER, G_START };

#ifdef CLOCK_HOST_TEST
#include "../tests/guide_fixture.h"
#else
static int guide_available(void)
{
    struct stat st;
    return !storage_active() && tool(0) && tool(1) && !lstat(GUIDE_BOOK,&st) &&
           S_ISREG(st.st_mode) && st.st_size>0;
}

static void guide_pause(unsigned ms) { usleep(ms*1000); }

static long long guide_now(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_BOOTTIME,&ts)) return -1;
    return ts.tv_sec*1000LL+ts.tv_nsec/1000000;
}

/* Bound every call, never pass an externally supplied path, and never record
 * raw property values (the active context may contain personal data). */
static int guide_call(enum GuideOp op,char *buf,size_t size)
{
    const char *path=tool(op==G_START);
    int fd[2];
    if (!path || pipe2(fd,O_CLOEXEC)) return 0;
    pid_t pid=fork();
    if (!pid) {
        close(fd[0]);
        if (dup2(fd[1],STDOUT_FILENO)<0) _exit(127);
        close(fd[1]);
        const char *service="com.lab126.appmgrd";
        if (op==G_START) execl(path,path,service,"start","file://" GUIDE_BOOK,(char *)NULL);
        else if (op==G_POWER) execl(path,path,"com.lab126.powerd","state",(char *)NULL);
        else execl(path,path,service,op==G_APP?"activeApp":"activeView",(char *)NULL);
        _exit(127);
    }
    close(fd[1]);
    if (pid<0) { close(fd[0]);return 0; }
    int status,ok=0;
    pid_t done=0;
    for (int i=0;i<(op==G_START?150:40);i++) {
        done=waitpid(pid,&status,WNOHANG);
        if (done==pid || (done<0 && errno!=EINTR)) break;
        usleep(10000);
    }
    if (!done || (done<0 && errno==EINTR)) {
        kill(pid,SIGKILL);
        while (waitpid(pid,NULL,0)<0 && errno==EINTR) {}
    } else if (done==pid && WIFEXITED(status) && WEXITSTATUS(status)==0) {
        if (op==G_START) ok=1;
        else if (!fcntl(fd[0],F_SETFL,O_NONBLOCK)) {
            ssize_t n=read(fd[0],buf,size);
            if (n>0 && (size_t)n<size) {
                while (n && !buf[n-1]) --n;
                if (!memchr(buf,0,n)) {
                    buf[n]=0;
                    char *start=buf+strspn(buf," \t\r\n");
                    size_t len=strcspn(start," \t\r\n");
                    if (len && !start[len+strspn(start+len," \t\r\n")]) {
                        memmove(buf,start,len);
                        buf[len]=0;
                        ok=1;
                    }
                }
            }
        }
    }
    close(fd[0]);
    return ok;
}
#endif

/* An unreadable activeApp must not hide a valid activeView. Never read
 * activeContext, which can include a book URI or a search query. */
static enum GuideState guide_foreground(int *source)
{
    char value[128];
    *source=0;
    if (guide_call(G_APP,value,sizeof value)) {
        *source=1;
        if (!strcmp(value,"tech.hackerdude.shell_integration.launcher")) return G_WAIT;
        if (!strcmp(value,"com.lab126.booklet.home") || !strcmp(value,"com.lab126.booklet.library"))
            return G_HOME;
        if (!strcmp(value,"com.lab126.booklet.reader") || !strcmp(value,"com.lab126.kppReader"))
            return G_READER;
        if (strcmp(value,"com.lab126.KPPMainApp")) return G_OTHER;
    }
    if (!guide_call(G_VIEW,value,sizeof value)) return G_UNKNOWN;
    *source|=2;
    if (!strcmp(value,"KPP_HOME") || !strcmp(value,"KPP_LIBRARY")) return G_HOME;
    if (!strcmp(value,"KPP_READER")) return G_READER;
    return G_OTHER;
}

static const char *guide_state_name(enum GuideState state)
{
    static const char *names[]={"launcher","home","reader","other","unknown"};
    return names[state];
}

static void guide_dispatch(void)
{
    enum GuideState state=G_UNKNOWN;
    const char *sources[]={"none","app","view","both"};
    int stable=0,source=0,unreadable=0,launcher=0;
    enum GuideState last=G_UNKNOWN;
    long long begin=guide_now();
    guide_pause(450);
    for (int i=0;i<12;i++) {
        if (i) guide_pause(180);
        state=guide_foreground(&source);
        if (!i || state!=last)
            printf("guide=probe source=%s foreground=%s sample=%d\n",sources[source],guide_state_name(state),i+1);
        last=state;
        if (state==G_WAIT) launcher=1;
        if (state==G_OTHER || state==G_READER) break;
        stable=state==G_HOME?stable+1:0;
        if (stable==2) break;
        /* On PW3 the launcher can still be visible at the first sample.
         * Count consecutive missing readings AFTER it goes away, not just
         * within the first three samples of the entire handoff. */
        unreadable=state==G_UNKNOWN?unreadable+1:0;
        if (unreadable==3) break;
    }
    if (unreadable==3) {
        char power[32];
        int awake=guide_call(G_POWER,power,sizeof power) &&
                  (!strcmp(power,"active") || !strcmp(power,"Active"));
        long long now=guide_now();
        if (!awake || begin<0 || now<begin || now-begin>(launcher?4200:1800)) {
            printf("guide=cancelled reason=%s\n",awake?"stale":"inactive");
            return;
        }
    } else if (stable!=2) {
        printf("guide=cancelled foreground=%s\n",guide_state_name(state));
        return;
    }
    if (!guide_available()) { puts("guide=unavailable");return; }
    if (!guide_call(G_START,NULL,0)) { puts("guide=rejected");return; }
    puts(unreadable!=3?"guide=requested after=home":launcher?
         "guide=requested after=launcher-left":"guide=requested after=awake-fallback");
    /* Observe only. Never reopen a book the user may have just closed. */
    for (int i=0;i<3;i++) {
        guide_pause(600);
        state=guide_foreground(&source);
        printf("guide=observed sample=%d foreground=%s source=%s\n",i+1,guide_state_name(state),sources[source]);
        if (state==G_OTHER) break;
    }
}

#ifndef CLOCK_HOST_TEST
static void guide_after_close(int owner)
{
    pid_t parent=getpid(),worker=fork();
    if (worker<0) { puts("guide=worker-unavailable");return; }
    if (worker) { puts("guide=queued");return; }
    close(owner);
    /* Short-lived helper. No window, power lease, personal data or retries. */
    alarm(9);
    if (setsid()<0) { puts("guide=worker-unavailable"); _exit(1); }
    for (int i=0;i<50 && getppid()==parent;i++) usleep(10000);
    if (getppid()!=parent) guide_dispatch();
    else puts("guide=parent-busy");
    _exit(0);
}
#endif
#endif
