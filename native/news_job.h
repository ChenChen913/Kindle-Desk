#ifndef KINDLE_NEWS_JOB_H
#define KINDLE_NEWS_JOB_H
#include "news.h"
#include <sys/prctl.h>

typedef struct {
    NewsReply feeds[2];
    long long next[2],detail_next[5],blocked,deadline;
    int tab,article,qr,page,more,status,fd;
    pid_t pid;
} NewsView;
static NewsView news={.article=-1,.fd=-1};

static NewsReply *news_feed(void) { return &news.feeds[news.tab]; }

static void news_stop(void)
{
    if (news.fd>=0) close(news.fd);
    news.fd=-1;
    if (news.pid>0) {
        int status;
        pid_t done;
        do { done=waitpid(news.pid,&status,WNOHANG); } while (done<0 && errno==EINTR);
        if (!done) {
            kill(news.pid,SIGKILL);
            while (waitpid(news.pid,&status,0)<0 && errno==EINTR) {}
        }
        news.pid=0;
    }
    if (news.status==WX_PENDING) news.status=WX_IDLE;
}

static int news_worker(NewsReply *reply)
{
    if (storage_active() || property("battLevel",-1,100)<=10 ||
        property("state",-1,1)!=POWER_ACTIVE) return WX_POWER;
    int radio=property("wirelessEnable",-1,1);
    if (radio<0) radio=property("wirelessEnableInt",-1,1);
    if (radio==0) return WX_RADIO;
    if (radio!=1 || property("activeInterface",-1,1)!=1) return WX_OFFLINE;
#ifdef CLOCK_HOST_TEST
    (void)reply;
    return WX_OFFLINE; /* Rendering fixtures cannot contact the service. */
#else
    NewsReply *feed=news_feed();
    if (news.article>=0) return news_fetch(N_STORY,feed->entries[news.article].id,"",reply);
    return news_fetch(news.tab,NULL,feed->tag,reply);
#endif
}

static void news_start(int manual)
{
    NewsReply *feed=news_feed();
    int i=news.article;
    if (news.pid) return;
    news.status=WX_IDLE;
    long long now=monotonic_ms();
    if (i>=0 && (news.tab==N_DAILY || feed->entries[i].text[0])) return;
    if (i<0 && feed->count && !manual && now<news.next[news.tab]) return;
    long long *due=i<0?&news.next[news.tab]:&news.detail_next[i];
    if (now<news.blocked || now<*due) {
        news.status=N_RATE;
        return;
    }
    int pair[2];
    news.status=WX_WORKER;
    if (socketpair(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0,pair)) return;
    pid_t parent=getpid(),pid=fork();
    if (!pid) {
        if (prctl(PR_SET_PDEATHSIG,SIGKILL) || getppid()!=parent) _exit(1);
        alarm(20);
        close(pair[0]);
        close(xcb_get_file_descriptor(g.conn));
        if (power_fd>=0) close(power_fd);
        NewsReply reply={0};
        reply.status=news_worker(&reply);
        _exit(write(pair[1],&reply,sizeof reply)==sizeof reply?0:1);
    }
    close(pair[1]);
    if (pid<0) { close(pair[0]);return; }
    news.pid=pid;
    news.fd=pair[0];
    news.deadline=now+20000;
    news.status=WX_PENDING;
    *due=now+60000;
}

static int news_service(long long now,int active)
{
    if (!news.pid) return 0;
    NewsReply reply={0};
    ssize_t n=recv(news.fd,&reply,sizeof reply,MSG_DONTWAIT);
    if (n<0 && (errno==EAGAIN || errno==EINTR) && active && now<news.deadline) return 0;
    news_stop();
    news.status=!active?WX_OFFLINE:n==sizeof reply?reply.status:now>=news.deadline?WX_TIMEOUT:WX_WORKER;
    printf("news=%d status=%d items=%d\n",news.article<0?news.tab:N_STORY,news.status,reply.count);
    NewsReply *feed=news_feed();
    long long *due=news.article<0?&news.next[news.tab]:&news.detail_next[news.article];
    if (active && (news.status==WX_OFFLINE || news.status==WX_RADIO || news.status==WX_POWER)) *due=0;
    if (news.status==N_RATE) news.blocked=now+1000LL*reply.wait;
    if (reply.wait>0 && now+1000LL*reply.wait>*due) *due=now+1000LL*reply.wait;
    if (news.article<0 && news.status!=WX_OK && news.status!=N_SAME)
        memset(feed,0,sizeof *feed);
    if (news.status==WX_OK && news.article>=0) {
        NewsItem *it=&feed->entries[news.article];
        memcpy(it->text,reply.entries[0].text,sizeof it->text);
    } else if (news.status==WX_OK) {
        if (news.tab==N_HOT) {
            long long saved[5]={0};
            for (int i=0;i<reply.count;i++) for (int j=0;j<feed->count;j++)
                if (!strcmp(reply.entries[i].id,feed->entries[j].id)) saved[i]=news.detail_next[j];
            memcpy(news.detail_next,saved,sizeof saved);
        }
        *feed=reply;
    }
    if ((news.status==WX_OK || news.status==N_SAME) && news.article<0 && news.tab==N_DAILY) {
        time_t wall=time(NULL);
        /* 08:00 Beijing is midnight UTC. Avoid fetching a published issue twice. */
        struct tm day;
        char date[16];
        if (gmtime_r(&wall,&day) && strftime(date,sizeof date,"%Y-%m-%d",&day)) {
            long long wait=!strcmp(feed->date,date)?86400-wall%86400:3600;
            if (now+wait*1000>*due) *due=now+wait*1000;
        }
    }
    return 1;
}
#endif
