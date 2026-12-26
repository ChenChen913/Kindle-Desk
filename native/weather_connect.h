#ifndef DESK_WEATHER_CONNECT_H
#define DESK_WEATHER_CONNECT_H
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

/* The optional build-time address is from a verified connection to the same
 * API. It never changes the TLS hostname, trust roots or HTTP Host header. */
#ifndef WEATHER_ROUTE
#define WEATHER_ROUTE ""
#define WEATHER_ROUTE_AT 0LL
#endif

static const char *recent_route(long long now,long long checked,const char *route)
{
    return checked>0 && now>=checked && now-checked<72*3600?route:"";
}

enum { WX_DNS_LIMIT=3, WX_LOOKUP_MS=2600, WX_DIAL_MS=3600 };
typedef struct { int count; struct in_addr ip[WX_DNS_LIMIT+1]; } WeatherAddresses;

static void add_address(WeatherAddresses *list,struct in_addr addr)
{
    if (list->count>=WX_DNS_LIMIT+1) return;
    for (int i=0;i<list->count;i++) if (list->ip[i].s_addr==addr.s_addr) return;
    list->ip[list->count++]=addr;
}

/* Query only A records on the PW3. A slow/missing AAAA response must not
 * hold up an otherwise usable IPv4 result on the device's wireless network. */
static WeatherAddresses weather_lookup(const char *host,int limit)
{
    WeatherAddresses list={0};
    struct in_addr literal;
    if (inet_pton(AF_INET,host,&literal)==1) { add_address(&list,literal); return list; }
    int pair[2];
    if (pipe(pair)) return list;
    pid_t parent=getpid(),pid=fork();
    if (!pid) {
        if (prctl(PR_SET_PDEATHSIG,SIGKILL) || getppid()!=parent) _exit(1);
        close(pair[0]);
#ifdef WEATHER_TRANSPORT_TEST
        if (!strcmp(host,"slow.test")) sleep(5);
#endif
        struct addrinfo hint={.ai_family=AF_INET,.ai_socktype=SOCK_STREAM};
        struct addrinfo *answers=NULL;
        if (!getaddrinfo(host,NULL,&hint,&answers)) {
            for (struct addrinfo *a=answers;a && list.count<WX_DNS_LIMIT;a=a->ai_next)
                if (a->ai_family==AF_INET && a->ai_addrlen>=sizeof(struct sockaddr_in))
                    add_address(&list,((struct sockaddr_in *)a->ai_addr)->sin_addr);
            freeaddrinfo(answers);
        }
        _exit(write(pair[1],&list,sizeof list)==sizeof list?0:1);
    }
    close(pair[1]);
    if (pid>0) {
        struct pollfd task={pair[0],POLLIN,0};
        int ready=poll(&task,1,limit);
        if (ready<=0 || read(pair[0],&list,sizeof list)!=sizeof list) {
            kill(pid,SIGKILL);
            list.count=0;
        }
        while (waitpid(pid,NULL,0)<0 && errno==EINTR) {}
        printf("weather-dns=%s count=%d\n",!ready?"timeout":list.count?"ok":"failed",list.count);
    }
    close(pair[0]);
    return list;
}

static long long network_ms(void)
{
    struct timespec t;
    return clock_gettime(CLOCK_MONOTONIC,&t)?-1:t.tv_sec*1000LL+t.tv_nsec/1000000;
}

/* Give the system result a head start. A second candidate gets a chance
 * even if the first TCP connection has not finished. One TLS request only. */
static int weather_connect(mbedtls_net_context *net,WeatherAddresses list,int resolved,int port)
{
    if (!list.count) return WX_DNS;
    struct pollfd sockets[WX_DNS_LIMIT+1];
    for (int i=0;i<list.count;i++) sockets[i]=(struct pollfd){-1,POLLOUT,0};
    int next=0,active=0,winner=-1,err=0;
    long long start=network_ms(),launch=start;
    for (;;) {
        long long now=network_ms();
        if (now<0 || now-start>=WX_DIAL_MS) break;
        if (next<list.count && (!active || now>=launch)) {
            int i=next++;
            struct sockaddr_in address={.sin_family=AF_INET,.sin_port=htons(port),.sin_addr=list.ip[i]};
            int fd=socket(AF_INET,SOCK_STREAM,0);
            if (fd<0 || fcntl(fd,F_SETFL,O_NONBLOCK)<0) {
                err=errno;
                if (fd>=0) close(fd);
                continue;
            }
            sockets[i].fd=fd;
            if (!connect(fd,(struct sockaddr *)&address,sizeof address)) { winner=i; break; }
            if (errno!=EINPROGRESS) {
                err=errno;
                close(fd);
                sockets[i].fd=-1;
                continue;
            }
            ++active;
            launch=now+550;
        }
        if (!active && next==list.count) break;
        int delay=(int)(start+WX_DIAL_MS-now);
        if (next<list.count && launch-now<delay) delay=(int)(launch-now);
        if (poll(sockets,next,delay)<0 && errno!=EINTR) { err=errno; break; }
        for (int i=0;i<next;i++) {
            if (sockets[i].fd<0 || !sockets[i].revents) continue;
            socklen_t size=sizeof err;
            if (getsockopt(sockets[i].fd,SOL_SOCKET,SO_ERROR,&err,&size)<0) err=errno;
            if (!err) { winner=i; break; }
            close(sockets[i].fd);
            sockets[i].fd=-1;
            --active;
        }
        if (winner>=0) break;
    }
    for (int i=0;i<next;i++) if (i!=winner && sockets[i].fd>=0) close(sockets[i].fd);
    if (winner<0) {
        printf("weather-tcp=failed pending=%d errno=%d\n",active,err);
        return active?WX_CONNECT:WX_NETWORK;
    }
    net->fd=sockets[winner].fd;
    if (fcntl(net->fd,F_SETFL,0)<0) return WX_NETWORK;
    printf("weather-tcp=ok route=%s elapsed-ms=%lld\n",winner<resolved?"system":"recent",network_ms()-start);
    return WX_OK;
}
#endif
