#include <assert.h>
#include "../native/weather.c"
static NewsReply r;
static int probe(int kind,const char *id,const char *body)
{
    memset(&r,0,sizeof r);
    char buf[8192];
    int n=snprintf(buf,sizeof buf,"HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: %zu\r\n\r\n%s",strlen(body),body);
    NewsQuery q={kind,id,"",&r};
    return news_response(buf,n,&q);
}
#define ROW(n) "{\"rank\":" #n ",\"storyPublicId\":\"0000000" #n "-0000-0000-0000-000000000000\",\"title\":\"rank " #n "\",\"links\":{\"aihot\":\"https://aihot.news/a\",\"original\":\"javascript:x\"}}"
#define TOP "{\"schemaVersion\":1,\"items\":["
#define ITEM "{\"id\":\"12\",\"title\":\"mock\",\"links\":{\"aihot\":\"https://aihot.news/x\"}}"
int main(int argc,char **argv)
{
    if (argc==3) {
        int kind=atoi(argv[1]);
        const char *id=getenv("TEST_NEWS_ID");
        int status=news_request("127.0.0.1",atoi(argv[2]),kind,id,"",&r);
        printf("http-result=%d items=%d digest-bytes=%zu\n",status,r.count,strlen(r.entries[0].text));
        if (status!=WX_OK || r.count<1 || (kind==N_HOT && r.count!=5)) return 1;
        if (kind==N_HOT) fprintf(stderr,"test-story=%s\n",r.entries[0].id);
        return 0;
    }
    assert(probe(N_HOT,"",TOP ROW(3) "," ROW(2) "," ROW(6) "," ROW(1) "," ROW(5) "," ROW(4) "]}")==WX_OK);
    assert(r.count==5 && !strcmp(r.entries[0].title,"rank 1") && !r.entries[0].original[0]);
    assert(probe(N_HOT,"",TOP ROW(1) "," ROW(2) "," ROW(3) "," ROW(4) "," ROW(6) "]}")==WX_DATA);
    assert(probe(N_HOT,"",TOP ROW(1) "," ROW(2) "," ROW(3) "," ROW(4) "," ROW(4) "]}")==WX_DATA);
    assert(probe(N_DAILY,"","{\"schemaVersion\":1,\"report\":{\"date\":\"2026-12-26\",\"highlights\":[" ITEM "," ITEM "]}}")==WX_OK && r.count==1);
    assert(probe(N_STORY,"id","{\"schemaVersion\":1,\"story\":{\"publicId\":\"x\",\"digest\":\"y\"}}")==WX_DATA);
    assert(probe(N_STORY,"id","{\"schemaVersion\":1,\"story\":{\"publicId\":\"id\",\"digest\":{\"text\":\"verified\"}}}")==WX_OK);
    assert(!strcmp(r.entries[0].text,"verified"));
    assert(!story_id("../a") && news_fetch(N_STORY,"bad","",&r)==WX_CONFIG);
    char chunks[]="3\r\nabc\r\n2\r\nde\r\n0\r\n\r\n";
    size_t len=strlen(chunks);
    assert(news_chunks(chunks,&len) && len==5 && !memcmp(chunks,"abcde",5));
    len=5;
    assert(!news_chunks(chunks,&len));
    char limited[]="HTTP/1.1 429 Wait\r\nRetry-After: 180\r\n\r\n";
    char same[]="HTTP/1.1 304 Not Modified\r\nETag: abc\r\n\r\n";
    NewsQuery q={N_HOT,"","abc",&r};
    assert(news_response(limited,strlen(limited),&q)==N_RATE && r.wait==180);
    assert(news_response(same,strlen(same),&q)==N_SAME);
    char invalid[]="HTTP/1.1 200 OK\r\nContent-Encoding: gzip\r\nContent-Type: application/json\r\n\r\nbad";
    assert(news_response(invalid,strlen(invalid),&q)==WX_HTTP);
    puts("Top five, rank gaps, deduplication, URL, digest, HTTP framing, gzip rejection, 304 and 429 OK");
    return 0;
}
