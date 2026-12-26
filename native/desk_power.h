#ifndef DESK_POWER_H
#define DESK_POWER_H
#include <sys/socket.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <signal.h>
#include <unistd.h>

/* A short-lived helper owns the temporary brightness change. The UI end of
 * the socket closes on exit, including abnormal termination of the UI. */
enum { READ_POWER=40, RESET_LIGHT, MAX_LIGHT=24 };
enum { POWER_OK, POWER_MISSING, POWER_EXTERNAL, POWER_ERROR };
typedef struct {
    int level,limit,before,last,battery,charging,legacy,inhibit,issue;
} Power;
static const Power unknown_power={-1,MAX_LIGHT,-1,-1,-1,-1,-1,-1,POWER_MISSING};
static Power power;
static int power_fd=-1;
static pid_t power_pid=-1;

static int number(const char *s,int max)
{
    int n=0;
    while (*s==' ' || *s=='\t') ++s;
    if (*s<'0' || *s>'9') return -1;
    while (*s>='0' && *s<='9') {
        n=n*10+*s++-'0';
        if (n>max) return -1;
    }
    while (*s==' ' || *s=='\t' || *s=='\r' || *s=='\n') ++s;
    return *s ? -1:n;
}

#ifdef CLOCK_HOST_TEST
#include "../tests/power_fixture.h"
#else
static const char *tool(int set)
{
    static const char *paths[][2]={
        {"/usr/bin/lipc-get-prop","/usr/bin/lipc-set-prop"},
        {"/bin/lipc-get-prop","/bin/lipc-set-prop"},
        {"/usr/sbin/lipc-get-prop","/usr/sbin/lipc-set-prop"},
        {"/sbin/lipc-get-prop","/sbin/lipc-set-prop"}};
    for (size_t i=0;i<sizeof paths/sizeof paths[0];i++)
        if (!access(paths[i][set],X_OK)) return paths[i][set];
    return NULL;
}

static int legacy_flag(void)
{
    struct stat st;
    if (lstat("/mnt/us/TESTD_PREVENT_SCREENSAVER",&st)) return errno==ENOENT?0:-1;
    return S_ISREG(st.st_mode)?1:-1;
}

static void command_child(const char *path,const char *key,int target)
{
    const char *service="com.lab126.powerd";
    if (!strcmp(key,"wirelessEnable") || !strcmp(key,"activeInterface") ||
        !strcmp(key,"wirelessEnableInt")) {
        if (target>=0) _exit(127);
        service="com.lab126.cmd";
        if (!strcmp(key,"wirelessEnableInt")) {
            execl(path,path,"-i",service,"wirelessEnable",(char *)NULL);
            _exit(127);
        }
    }
    if (target<0) execl(path,path,service,key,(char *)NULL);
    else {
        char value[8];
        snprintf(value,sizeof value,"%d",target);
        execl(path,path,"-i",service,key,value,(char *)NULL);
    }
    _exit(127);
}
#endif

enum { POWER_SLEEPING, POWER_ACTIVE, POWER_SUSPENDING };
static int active_state(char *s)
{
    while (*s==' ' || *s=='\t') ++s;
    s[strcspn(s,"\r\n")]=0;
    if (!strcmp(s,"active") || !strcmp(s,"Active")) return POWER_ACTIVE;
    if (!strcmp(s,"screenSaver") || !strcmp(s,"suspended")) return POWER_SLEEPING;
    if (!strcmp(s,"readyToSuspend")) return POWER_SUSPENDING;
    return -1;
}

static int power_command(const char *key,int target,int max)
{
    int writing=target>=0;
    const char *path=tool(writing);
    if (!path) return -1;
    int fd[2];
    if (pipe(fd)) return -1;
    pid_t pid=fork();
    if (!pid) {
        close(fd[0]);
        if (dup2(fd[1],STDOUT_FILENO)<0) _exit(127);
        close(fd[1]);
        command_child(path,key,target);
        _exit(127);
    }
    close(fd[1]);
    if (pid<0) { close(fd[0]); return -1; }
    int status=0,result=-1;
    pid_t done=0;
    for (int i=0;i<80;i++) {
        done=waitpid(pid,&status,WNOHANG);
        if (done) break;
        usleep(10000);
    }
    if (done==0 || (done<0 && errno==EINTR)) {
        kill(pid,SIGKILL);
        while (waitpid(pid,NULL,0)<0 && errno==EINTR) {}
    } else if (done==pid && WIFEXITED(status) && WEXITSTATUS(status)==0) {
        if (writing) result=target;
        else if (!fcntl(fd[0],F_SETFL,O_NONBLOCK)) {
            char buf[40]={0};
            ssize_t n=read(fd[0],buf,sizeof buf);
            if (n>0 && (size_t)n<sizeof buf && !memchr(buf,0,n)) {
                if (!strcmp(key,"activeInterface")) {
                    char *s=buf+strspn(buf," \t");
                    size_t end=strcspn(s," \t\r\n");
                    result=end==4 && !strncasecmp(s,"wifi",4) &&
                        !s[end+strspn(s+end," \t\r\n")];
                } else result=!strcmp(key,"state")?active_state(buf):number(buf,max);
            }
        }
    }
    close(fd[0]);
    return result;
}

/* Keep wake requests separate from the brightness and idle controls. */
static int property(const char *key,int target,int max)
{
    if (target>MAX_LIGHT || (target>=0 && strcmp(key,"flIntensity") &&
        (strcmp(key,"touchScreenSaverTimeout") || target!=1))) return -1;
    return power_command(key,target,max);
}

static void power_action(Power *p,int target)
{
    int scan=target==READ_POWER;
    if (scan) {
        p->legacy=legacy_flag();
        p->battery=property("battLevel",-1,100);
        p->charging=property("isCharging",-1,1);
        p->inhibit=property("preventScreenSaver",-1,1);
        int cap=property("flMaxIntensity",-1,255);
        p->limit=cap>0 && cap<MAX_LIGHT?cap:MAX_LIGHT;
        printf("power battery=%d charging=%d hold=%d global=%d max=%d\n",
               p->battery,p->charging,p->inhibit,p->legacy,cap);
    }
    int now=property("flIntensity",-1,p->limit);
    p->level=now;
    if (now<0 || !tool(1)) { p->issue=POWER_MISSING; return; }
    int expected=p->last>=0?p->last:p->before;
    if (expected>=0 && expected!=now) {
        p->before=now; p->last=-1;
        p->issue=POWER_EXTERNAL;
        return;
    }
    if (p->before<0) p->before=now;
    p->issue=POWER_OK;
    if (scan) return;
    if (target==RESET_LIGHT) {
        if (!restore_allowed(p->before,p->last,now)) return;
        target=p->before;
    }
    if (target==now || target<0 || target>p->limit) return;
    int result=property("flIntensity",target,MAX_LIGHT);
    int check=property("flIntensity",-1,p->limit);
    p->level=check;
    if (check==target && result==target) {
        p->last=target==p->before?-1:target;
    } else {
        /* Avoid claiming another actor's value. A confirmed write with a
         * failed read can be restored only after a matching fresh read. */
        if (result==target && check<0) p->last=target;
        p->issue=POWER_ERROR;
    }
}

static void manage_power(int fd)
{
    Power p=unknown_power;
    unsigned char action;
    while (read(fd,&action,1)==1) {
        if (action>MAX_LIGHT && action!=READ_POWER && action!=RESET_LIGHT) break;
        power_action(&p,action);
        printf("frontlight action=%d level=%d initial=%d issue=%d\n",
               action,p.level,p.before,p.issue);
        if (write(fd,&p,sizeof p)!=sizeof p) break;
    }
    if (p.last>=0) {
        power_action(&p,RESET_LIGHT);
        printf("light-exit=%s level=%d\n",p.issue==POWER_EXTERNAL?"external":
               p.issue==POWER_OK && p.level==p.before?"restored":"unconfirmed",p.level);
    } else puts("light-exit=unchanged");
    close(fd);
    _exit(0);
}

static void end_power(void)
{
    if (power_fd>=0) { close(power_fd); power_fd=-1; }
    if (power_pid>0) {
        while (waitpid(power_pid,NULL,0)<0 && errno==EINTR) {}
        power_pid=-1;
    }
}

static int start_power(void)
{
    int fds[2];
    if (socketpair(AF_UNIX,SOCK_SEQPACKET,0,fds)) return 0;
    struct timeval timeout={6,0};
    if (setsockopt(fds[0],SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof timeout) ||
        fcntl(fds[0],F_SETFD,FD_CLOEXEC) || fcntl(fds[1],F_SETFD,FD_CLOEXEC)) {
        close(fds[0]); close(fds[1]); return 0;
    }
    power_pid=fork();
    if (!power_pid) {
        close(fds[0]);
        close(xcb_get_file_descriptor(g.conn));
        signal(SIGCHLD,SIG_DFL);
        manage_power(fds[1]);
    }
    close(fds[1]);
    if (power_pid<0) { close(fds[0]); return 0; }
    power_fd=fds[0];
    return 1;
}

static void request_power(int action)
{
    unsigned char msg=(unsigned char)action;
    Power reply;
    if ((power_fd<0 && (action!=READ_POWER || !start_power())) ||
        write(power_fd,&msg,1)!=1 || read(power_fd,&reply,sizeof reply)!=sizeof reply) {
        power=unknown_power;
        end_power();
        puts("power=unavailable");
    } else power=reply;
}
#endif
