/* Exercise the native receiver on loopback. No device or personal files. */
#define _GNU_SOURCE
#undef NDEBUG
#define CLOCK_HOST_TEST
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#define SHARE_ACCESS_FIXTURE
static volatile int *rules;
static int share_rule_fixture(int add)
{
    if (add && rules[2]) return 0;
    rules[add?0:1]++;
    return 1;
}
#include "../native/share_io.h"

static int submissions;
static int receive_test(int mode,const char *data,int len)
{
    const char *expected=mode==SHARE_NOTES?"明天读书":"-33.86,151.21";
    if (len!=(int)strlen(expected) || memcmp(data,expected,len)) return 0;
    submissions++;
    return 1;
}

static void exchange(int mode,const char *method,const char *path,const char *data,
                     const char *token,const char *origin,int expected)
{
    int fd=socket(AF_INET,SOCK_STREAM,0);
    struct sockaddr_in addr={0};
    socklen_t len=sizeof addr;
    assert(fd>=0 && !getsockname(share.server,(struct sockaddr *)&addr,&len));
    assert(ntohl(addr.sin_addr.s_addr)==INADDR_LOOPBACK);
    assert(!connect(fd,(struct sockaddr *)&addr,len));
    char request[4096];
    int n=snprintf(request,sizeof request,"%s %s HTTP/1.1\r\nHost: %s\r\nOrigin: http://%s\r\n"
            "X-Session: %s\r\nContent-Length: %zu\r\n\r\n%s",
            method,path,share.host,origin,token,strlen(data),data);
    int split=n/2;
    assert(send(fd,request,split,0)==split);
    assert(!share_pump(1000,receive_test));
    assert(send(fd,request+split,n-split,0)==n-split);
    struct pollfd peers[SHARE_PEERS+1];
    share_poll(peers);
    assert(poll(peers,SHARE_PEERS+1,1000)>0);
    assert(share_pump(1001,receive_test)==(expected==204));
    char reply[16384]={0};
    ssize_t size=recv(fd,reply,sizeof reply-1,MSG_WAITALL);
    assert(size>20 && atoi(reply+9)==expected);
    if (expected==200) assert(strstr(reply,"发送到 Kindle") && !strstr(reply,share.token));
    assert(share.mode==(expected==204?0:mode));
    close(fd);
}

static int preconnect(void)
{
    int fd=socket(AF_INET,SOCK_STREAM,0);
    struct sockaddr_in addr={0};
    socklen_t len=sizeof addr;
    assert(fd>=0 && !getsockname(share.server,(struct sockaddr *)&addr,&len));
    assert(!connect(fd,(struct sockaddr *)&addr,len));
    assert(!share_pump(999,receive_test));
    return fd;
}

static void guard_test(void)
{
    ShareAccess a={0};
    assert(!share_subnet(&a,"eth0",0xc0a80005,0xffffff00));
    assert(!share_subnet(&a,"wlan0",0x08080808,0xffffff00));
    assert(!share_subnet(&a,"wlan0",0x0a000001,0xff000000));
    assert(!share_subnet(&a,"wlan0",0x0a000001,0xfffffe10));
    assert(share_subnet(&a,"wlan0",0xc0a80185,0xffffff80));
    assert(!strcmp(a.source,"192.168.1.128/25") && !strcmp(a.dest,"192.168.1.133"));
    strcpy(a.port,"41001");
    rules=mmap(NULL,3*sizeof(int),PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANONYMOUS,-1,0);
    assert(rules!=MAP_FAILED);
    assert(!share_permit(&a,180001) && !share_permit(&a,0));
    rules[2]=1;
    assert(!share_permit(&a,3000) && !a.guard && !rules[0] && !rules[1]);
    rules[2]=0;
    assert(share_permit(&a,3000) && !share_permit(&a,3000));
    assert(share_revoke(&a) && rules[0]==1 && rules[1]==1);
    assert(share_permit(&a,1000));
    usleep(1300000);
    assert(rules[1]==2 && share_revoke(&a));
    /* Closing the owner end without explicit teardown simulates UI death. */
    assert(share_permit(&a,3000));
    close(a.control);
    int status;
    assert(waitpid(a.guard,&status,0)==a.guard && !status && rules[1]==3);
}

int main(void)
{
    guard_test();
    alarm(30);
    for (int m=1;m<=2;m++) {
        assert(share_begin(m,0));
        char old[33];
        strcpy(old,share.token);
        assert(share_pump(180000,receive_test)==-1 && share.server<0);
        assert(share_begin(m,0) && strcmp(old,share.token));
        const char *path=m==1?"/notes":"/place";
        assert(!share.access.guard && share_permit(&share.access,4000));
        int idle=preconnect(),second=preconnect();
        assert(share.stage==1);
        exchange(m,"GET","/","",share.token,share.host,200);
        assert(share.stage==2);
        close(idle);close(second);
        assert(!share_pump(1001,receive_test));
        exchange(m,"POST",path,"x",old,share.host,403);
        exchange(m,"POST",path,"x",share.token,"localhost",403);
        exchange(m,"POST",m==1?"/place":"/notes","x",share.token,share.host,404);
        exchange(m,"POST",path,"x",share.token,share.host,422);
        assert(submissions==m-1);
        exchange(m,"POST",path,m==1?"明天读书":"-33.86,151.21",share.token,share.host,204);
        assert(submissions==m && share.peers[0].fd<0 && share.server<0 && !*share.token);
        assert(share_begin(m,0));
        assert(!share.access.guard && rules[0]==rules[1]);
        assert(share_permit(&share.access,3000));
        share_stop();
        assert(!share.access.guard && rules[0]==rules[1]);
        assert(!share.mode && share.server<0);
    }
    puts("share=ok loopback, split requests, origin, stale session, mode, validation, close, expiry, idle preconnects, guarded mock access");
    return 0;
}
