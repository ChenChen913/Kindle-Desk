#ifndef DESK_SHARE_IO_H
#define DESK_SHARE_IO_H
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include "../build/share_page.h"

#include "share_access.h"

/* Browsers open speculative connections. Never let an idle connection
 * prevent a real request on a second socket, or block the UI on a write. */
enum { SHARE_NOTES=1, SHARE_POINT, SHARE_MAX=2048, SHARE_HEADERS=6144, SHARE_PEERS=3 };
typedef struct {
    int fd,used,reply,sent,length;
    long long until;
    char raw[SHARE_HEADERS+SHARE_MAX+1],head[512];
} SharePeer;
typedef struct {
    int server,mode,stage;
    long long expires;
    ShareAccess access;
    SharePeer peers[SHARE_PEERS];
    char host[32],token[33],url[80];
} Share;
static Share share={.server=-1};

static void share_drop(SharePeer *p)
{
    if (p->fd>=0) close(p->fd);
    memset(p,0,sizeof *p);
    p->fd=-1;
}

static void share_stop(void)
{
    if (share.server>=0) {
        close(share.server);
        for (int i=0;i<SHARE_PEERS;i++) share_drop(&share.peers[i]);
        share_revoke(&share.access);
        puts("share=stopped");
    }
    memset(&share,0,sizeof share);
    share.server=-1;
    for (int i=0;i<SHARE_PEERS;i++) share.peers[i].fd=-1;
}

static int share_address(struct in_addr *out)
{
#ifdef CLOCK_HOST_TEST
    if (!share_subnet(&share.access,"wlan0",0xc0a80102u,0xffffff00u)) return 0;
    return inet_pton(AF_INET,"127.0.0.1",out)==1;
#else
    struct ifaddrs *list;
    if (getifaddrs(&list)) return 0;
    int ok=0;
    for (struct ifaddrs *p=list;p;p=p->ifa_next) {
        if (!p->ifa_addr || p->ifa_addr->sa_family!=AF_INET || !(p->ifa_flags&IFF_UP) ||
            (strncmp(p->ifa_name,"wlan",4) && strncmp(p->ifa_name,"wifi",4) &&
             strcmp(p->ifa_name,"eth0"))) continue;
        struct in_addr ip=((struct sockaddr_in *)p->ifa_addr)->sin_addr;
        unsigned v=ntohl(ip.s_addr);
        if (v>>24!=10 && v>>20!=0xac1 && v>>16!=0xc0a8) continue;
        *out=ip;
        ok=1;
        if (!strcmp(p->ifa_name,"eth0")) continue;
        if (p->ifa_netmask && p->ifa_netmask->sa_family==AF_INET)
            share_subnet(&share.access,p->ifa_name,v,
                         ntohl(((struct sockaddr_in *)p->ifa_netmask)->sin_addr.s_addr));
        break;
    }
    freeifaddrs(list);
    return ok;
#endif
}

static int share_begin(int mode,long long now)
{
    share_stop();
    struct sockaddr_in addr={.sin_family=AF_INET};
    if (now<0 || !share_address(&addr.sin_addr)) return 0;
    unsigned char bytes[16];
    int fd=open("/dev/urandom",O_RDONLY|O_CLOEXEC);
    if (fd<0) return 0;
    ssize_t n=read(fd,bytes,sizeof bytes);
    close(fd);
    if (n!=sizeof bytes) return 0;
    socklen_t len=sizeof addr;
    fd=socket(AF_INET,SOCK_STREAM|SOCK_NONBLOCK|SOCK_CLOEXEC,0);
    if (fd<0) return 0;
    if (bind(fd,(struct sockaddr *)&addr,len) || getsockname(fd,(struct sockaddr *)&addr,&len) ||
        listen(fd,3)) { close(fd);return 0; }
    share.server=fd;
    snprintf(share.access.port,sizeof share.access.port,"%u",ntohs(addr.sin_port));
    puts("share=listening");
    share.mode=mode;
    share.expires=now+180000;
    for (int i=0;i<16;i++) snprintf(share.token+2*i,3,"%02x",bytes[i]);
    snprintf(share.host,sizeof share.host,"%s:%u",inet_ntoa(addr.sin_addr),ntohs(addr.sin_port));
    snprintf(share.url,sizeof share.url,"http://%s/#%c%s",share.host,mode==SHARE_NOTES?'n':'p',share.token);
    return 1;
}

/* Return 0 for a partial request. Only a framed, same-origin POST can
 * reach the validator. Never reflect input or log contents and tokens. */
static int share_request(SharePeer *peer,int (*accept_body)(int,const char *,int))
{
    char *raw=peer->raw;
    if (memchr(raw,0,peer->used)) return 400;
    raw[peer->used]=0;
    char *end=strstr(raw,"\r\n\r\n");
    if (!end) return peer->used>=SHARE_HEADERS?413:0;
    int length=(int)(end-raw)+4;
    if (length>SHARE_HEADERS) return 413;
    char head[SHARE_HEADERS+1],origin[48];
    memcpy(head,raw,length);
    head[length]=0;
    snprintf(origin,sizeof origin,"http://%s",share.host);
    char *line=strstr(head,"\r\n");
    *line=0;
    int get=!strcmp(head,"GET / HTTP/1.1");
    if (!get && strcmp(head,share.mode==SHARE_POINT?"POST /place HTTP/1.1":"POST /notes HTTP/1.1")) return 404;
    int host=0,key=0,source=0,size=-1;
    while (line[2]) {
        char *name=line+2;
        line=strstr(name,"\r\n");
        if (!line) return 400;
        *line=0;
        if (!*name) break;
        char *value=strchr(name,':');
        if (!value || value==name) return 400;
        *value++=0;
        if (strpbrk(name," \t\r\n")) return 400;
        value+=strspn(value," \t");
        if (!strcasecmp(name,"Host")) { if (host++ || strcmp(value,share.host)) return 403; }
        else if (!strcasecmp(name,"Origin")) { if (source++ || strcmp(value,origin)) return 403; }
        else if (!strcasecmp(name,"X-Session")) { if (key++ || strcmp(value,share.token)) return 403; }
        else if (!strcasecmp(name,"Transfer-Encoding")) return 400;
        else if (!strcasecmp(name,"Content-Length")) {
            if (size>=0 || !*value || strspn(value,"0123456789")!=strlen(value)) return 400;
            if (strlen(value)>4 || (size=atoi(value))>SHARE_MAX) return 413;
        }
    }
    if (!host) return 403;
    if (get) return 200;
    if (!source || !key) return 403;
    if (size<=0 || peer->used>length+size) return 400;
    if (peer->used<length+size) return 0;
    return accept_body(share.mode,raw+length,size)?204:422;
}

static void share_poll(struct pollfd *input)
{
    int available=0;
    for (int i=0;i<SHARE_PEERS;i++) {
        SharePeer *p=&share.peers[i];
        input[i+1]=(struct pollfd){share.server<0?-1:p->fd,p->reply?POLLOUT:POLLIN,0};
        if (p->fd<0) available=1;
    }
    input[0]=(struct pollfd){available?share.server:-1,POLLIN,0};
}

static void share_reply(SharePeer *p,int code)
{
    p->reply=code;
    p->length=snprintf(p->head,sizeof p->head,
        "HTTP/1.1 %d %s\r\nConnection: close\r\nCache-Control: no-store\r\n"
        "Content-Type: text/html; charset=utf-8\r\nReferrer-Policy: no-referrer\r\n"
        "Content-Security-Policy: default-src 'none'; connect-src 'self'; style-src 'unsafe-inline'; "
        "script-src 'unsafe-inline'; frame-ancestors 'none'; base-uri 'none'\r\n"
        "Content-Length: %zu\r\n\r\n",code,code==200?"OK":code==204?"No Content":"Rejected",
        code==200?sizeof share_page-1:0);
    if (p->length<=0 || (size_t)p->length>=sizeof p->head) { share_drop(p);return; }
}

static void share_flush(SharePeer *p)
{
    if (p->fd<0) return;
    int total=p->length+(p->reply==200?(int)sizeof share_page-1:0);
    while (p->sent<total) {
        int header=p->sent<p->length;
        const char *data=header?p->head:(const char *)share_page;
        int offset=p->sent-(header?0:p->length);
        int n=send(p->fd,data+offset,(header?p->length:total)-p->sent,MSG_NOSIGNAL);
        if (n<0 && (errno==EAGAIN || errno==EINTR)) return;
        if (n<=0) { share_drop(p);return; }
        p->sent+=n;
    }
    if (p->reply==200 && share.stage<2) {
        share.stage=2;
        puts("share=page-sent");
    }
    share_drop(p);
}

/* One accepted submission ends the entire session before local review. */
static int share_pump(long long now,int (*accept_body)(int,const char *,int))
{
    if (now<0 || now>=share.expires) { puts("share=expired");share_stop();return -1; }
    for (int i=0;i<SHARE_PEERS;i++) {
        SharePeer *p=&share.peers[i];
        if (p->fd>=0 && now>=p->until) share_drop(p);
        if (p->fd<0) {
            p->fd=accept4(share.server,NULL,NULL,SOCK_NONBLOCK|SOCK_CLOEXEC);
            if (p->fd<0) {
                if (errno==EAGAIN || errno==EINTR || errno==ECONNABORTED) continue;
                share_stop();return -1;
            }
            if (!share.stage) { share.stage=1;puts("share=connected"); }
            p->until=now+2500;
        }
        if (p->reply) { share_flush(p);continue; }
        ssize_t n=recv(p->fd,p->raw+p->used,sizeof p->raw-1-p->used,0);
        if (n<0 && (errno==EAGAIN || errno==EINTR)) continue;
        if (n<=0) { share_drop(p);continue; }
        p->used+=(int)n;
        int code=share_request(p,accept_body);
        if (!code) continue;
        share_reply(p,code);
        share_flush(p);
        if (code==204) { puts("share=received");share_stop();return 1; }
    }
    return 0;
}
#endif
