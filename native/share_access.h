#ifndef DESK_SHARE_ACCESS_H
#define DESK_SHARE_ACCESS_H
#include <signal.h>
#include <dirent.h>
#include <sys/wait.h>
#include <time.h>

/* Optional per-session IPv4 exception. Use only the currently bound
 * private WLAN address, its subnet and one ephemeral destination port. */
typedef struct {
    char device[IF_NAMESIZE],source[24],dest[INET_ADDRSTRLEN],port[6];
    pid_t guard;
    int control;
} ShareAccess;

static int share_subnet(ShareAccess *a,const char *name,unsigned ip,unsigned mask)
{
    if (!name || (strncmp(name,"wlan",4) && strncmp(name,"wifi",4)) ||
        strlen(name)>=sizeof a->device || strspn(name+4,"0123456789")!=strlen(name+4) ||
        !(ip>>24==10 || ip>>20==0xac1 || ip>>16==0xc0a8) ||
        mask<0xffff0000u || mask>0xfffffffcu || (~mask & (~mask+1u)) ||
        (ip&mask)==ip || (ip|mask)==0xffffffffu) return 0;
    struct in_addr src={htonl(ip&mask)},dst={htonl(ip)};
    char net[INET_ADDRSTRLEN];
    if (!inet_ntop(AF_INET,&src,net,sizeof net) ||
        !inet_ntop(AF_INET,&dst,a->dest,sizeof a->dest)) return 0;
    strcpy(a->device,name);
    snprintf(a->source,sizeof a->source,"%s/%d",net,__builtin_popcount(mask));
    return 1;
}

static long long share_clock(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_BOOTTIME,&ts)) return -1;
    return (long long)ts.tv_sec*1000+ts.tv_nsec/1000000;
}

static int share_rule(const ShareAccess *a,int add)
{
#ifdef CLOCK_HOST_TEST
    /* Test builds never execute system commands. */
    (void)a;
#ifdef SHARE_ACCESS_FIXTURE
    return share_rule_fixture(add);
#else
    (void)add;
    return 0;
#endif
#else
    const char *paths[]={"/usr/sbin/iptables","/sbin/iptables","/usr/bin/iptables"};
    const char *exe=NULL;
    for (unsigned i=0;i<sizeof paths/sizeof paths[0];i++)
        if (!access(paths[i],X_OK)) { exe=paths[i];break; }
    if (!exe) return 0;
    pid_t pid=fork();
    if (pid<0) return 0;
    if (!pid) {
        int nil=open("/dev/null",O_WRONLY);
        if (nil>=0) { dup2(nil,1);dup2(nil,2); }
        alarm(2);
        execl(exe,"iptables",add?"-I":"-D","INPUT","-i",a->device,
              "-p","tcp","-s",a->source,"-d",a->dest,"--dport",a->port,"-j","ACCEPT",(char *)NULL);
        _exit(127);
    }
    int status;
    pid_t done;
    do { done=waitpid(pid,&status,0); } while (done<0 && errno==EINTR);
    return done==pid && WIFEXITED(status) && WEXITSTATUS(status)==0;
#endif
}

/* The watchdog owns the exact inverse rule. EOF covers an unexpected UI
 * exit. A separate deadline also covers a stalled UI. Never save rules. */
static void share_watch(const ShareAccess *a,int fd,long long deadline)
{
    if (setsid()<0) _exit(1);
    DIR *dir=opendir("/proc/self/fd");
    if (!dir) _exit(1);
    struct dirent *ent;
    while ((ent=readdir(dir))) {
        if (ent->d_name[0]=='.') continue;
        int i=atoi(ent->d_name);
        if (i!=fd && i!=dirfd(dir)) close(i);
    }
    closedir(dir);
    long long now=share_clock();
    if (now<0 || now>=deadline || !share_rule(a,1)) _exit(1);
    if (send(fd,"1",1,MSG_NOSIGNAL)==1) {
        struct pollfd p={fd,POLLIN,0};
        while ((now=share_clock())>=0 && now<deadline) {
            int ready=poll(&p,1,deadline-now>1000?1000:(int)(deadline-now));
            if (ready>0 || (ready<0 && errno!=EINTR)) break;
        }
    }
    for (int i=0;i<3;i++) {
        if (share_rule(a,0)) _exit(0);
        usleep(70000);
    }
    _exit(2);
}

static int share_revoke(ShareAccess *a)
{
    if (!a->guard) return 1;
    close(a->control);
    int status=0;
    pid_t done;
    do { done=waitpid(a->guard,&status,0); } while (done<0 && errno==EINTR);
    a->guard=0;
    int ok=done>0 && WIFEXITED(status) && WEXITSTATUS(status)!=2;
    puts(!ok?"share=cleanup-failed":WEXITSTATUS(status)==0?"share=revoked":"share=unavailable");
    return ok;
}

static int share_permit(ShareAccess *a,long long remaining)
{
    int pair[2];
    long long now=share_clock();
    if (!*a->device || atoi(a->port)<1024 || a->guard || now<0 || remaining<1000 ||
        remaining>180000 || socketpair(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0,pair)) return 0;
    pid_t child=fork();
    if (!child) share_watch(a,pair[1],now+remaining);
    close(pair[1]);
    if (child<0) {close(pair[0]);return 0;}
    a->guard=child;
    a->control=pair[0];
    struct pollfd p={pair[0],POLLIN,0};
    char ready;
    if (poll(&p,1,3000)>0 && recv(pair[0],&ready,1,0)==1 && ready=='1') {
        puts("share=permitted");
        return 1;
    }
    share_revoke(a);
    return 0;
}
#endif
