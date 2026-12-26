/* AIHOT JSON is read only inside the single-use TLS worker. No HTML,
 * redirects, cookies, third-party URLs or response bodies in logs. */
#include "news.h"
#include <zlib.h>
#include <stdlib.h>
#define NEWS_SERVER "aihot.news"

static const char *news_str(yyjson_val *obj,const char *name)
{
    yyjson_val *v=field(obj,name);
    const char *s=yyjson_get_str(v);
    return s && yyjson_get_len(v)==strlen(s)?s:"";
}

static int story_id(const char *s)
{
    if (!s || strlen(s)!=36) return 0;
    for (int i=0;i<36;i++) {
        if (i==8 || i==13 || i==18 || i==23) { if (s[i]!='-') return 0; }
        else if (!strchr("0123456789abcdef",s[i])) return 0;
    }
    return 1;
}

static void news_text(char *dst,size_t cap,const char *src)
{
    size_t n=strlen(src);
    if (n>=cap) {
        n=cap-4;
        while (n && (src[n]&0xc0)==0x80) n--;
        memcpy(dst,src,n);
        memcpy(dst+n,"...",4);
    } else memcpy(dst,src,n+1);
}
#define N_TEXT(dest,src) news_text(dest,sizeof(dest),src)

static int news_link(char *out,size_t cap,const char *s,int site)
{
    if (strncmp(s,"https://",8) || !s[8] || strlen(s)>=cap ||
        (site && strncmp(s,"https://aihot.news/",19))) return 0;
    size_t n=strcspn(s+8,"/?#");
    if (!n || strspn(s+8,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.")<n) return 0;
    for (const unsigned char *p=(const unsigned char *)s;*p;p++)
        if (*p<=32 || *p==127 || *p=='\\') return 0;
    strcpy(out,s);
    return 1;
}

static int news_entry(NewsItem *item,yyjson_val *v,int hot)
{
    const char *id=news_str(v,hot?"storyPublicId":"id"),*title=news_str(v,"title");
    yyjson_val *links=field(v,"links");
    if (!*title || !*id || strlen(id)>=sizeof item->id || (hot && !story_id(id))) return 0;
    if (!news_link(item->canonical,sizeof item->canonical,news_str(links,"aihot"),1)) return 0;
    news_link(item->original,sizeof item->original,news_str(links,"original"),0);
    N_TEXT(item->title,title);
    N_TEXT(item->id,id);
    N_TEXT(item->source,news_str(field(v,"source"),"name"));
    if (!hot) N_TEXT(item->text,news_str(v,"summary"));
    return 1;
}

static void news_add(NewsReply *out,yyjson_val *list)
{
    size_t i,n;
    yyjson_val *v;
    yyjson_arr_foreach(list,i,n,v) {
        if (out->count==5) return;
        NewsItem item={0};
        if (!news_entry(&item,v,0)) continue;
        int j=0;
        while (j<out->count && strcmp(out->entries[j].id,item.id)) j++;
        if (j==out->count) out->entries[out->count++]=item;
    }
}

static int news_parse(yyjson_val *obj,int kind,const char *id,NewsReply *out)
{
    if (integer(field(obj,"schemaVersion"))!=1) return 0;
    size_t i,n;
    yyjson_val *v;
    if (kind==N_HOT) {
        yyjson_val *list=field(obj,"items");
        yyjson_arr_foreach(list,i,n,v) {
            long long rank=integer(field(v,"rank"));
            if (rank<1 || rank>5) continue;
            NewsItem *item=out->entries+rank-1;
            if (item->id[0] || !news_entry(item,v,1)) return 0;
            for (int k=0;k<5;k++)
                if (k!=rank-1 && !strcmp(out->entries[k].id,item->id)) return 0;
            out->count++;
        }
        return out->count==5;
    }
    if (kind==N_STORY) {
        yyjson_val *story=field(obj,"story");
        if (strcmp(news_str(story,"publicId"),id)) return 0;
        const char *s=news_str(story,"digest");
        if (!*s) s=news_str(field(story,"digest"),"text");
        if (!*s) s=news_str(field(story,"latest"),"summary");
        if (!*s) s=news_str(yyjson_arr_get_first(field(story,"reports")),"summary");
        if (!*s) return 0;
        N_TEXT(out->entries[0].text,s);
        out->count=1;
        return 1;
    }
    yyjson_val *report=field(obj,"report"),*sections=field(report,"sections");
    const char *issue=news_str(report,"date");
    if (strlen(issue)!=10 || issue[4]!='-' || issue[7]!='-' || strspn(issue,"0123456789-")!=10) return 0;
    N_TEXT(out->date,issue);
    news_add(out,field(report,"highlights"));
    yyjson_arr_foreach(sections,i,n,v) news_add(out,field(v,"items"));
    news_add(out,field(report,"flashes"));
    return out->count>0;
}

/* Compact chunks in place. Reject truncated framing, extensions and trailers. */
static int news_chunks(char *body,size_t *n)
{
    size_t pos=0,used=0;
    for (;;) {
        size_t count=0,start=pos;
        while (pos<*n && body[pos]!='\r') {
            int c=body[pos++];
            int digit=c>='0' && c<='9'?c-'0':c>='a' && c<='f'?c-'a'+10:c>='A' && c<='F'?c-'A'+10:-1;
            if (digit<0 || count>N_LIMIT/16) return 0;
            count=count*16+digit;
        }
        if (pos==start || pos+4+count>*n || memcmp(body+pos,"\r\n",2) ||
            memcmp(body+pos+2+count,"\r\n",2)) return 0;
        if (!count) {
            if (pos+4!=*n) return 0;
            *n=used;
            return 1;
        }
        memmove(body+used,body+pos+2,count);
        used+=count;
        pos+=4+count;
    }
}

typedef struct { int kind; const char *id,*tag; NewsReply *out; } NewsQuery;
static int news_response(char *buf,size_t len,void *arg)
{
    NewsQuery *q=arg;
    NewsReply *out=q->out;
    char *end=strstr(buf,"\r\n\r\n");
    int status=0,chunked=0,gzip=0,json=0,retry=0,no_store=0;
    long expected=-1;
    if (!end || end-buf>16384 || sscanf(buf,"HTTP/1.%*1[01] %3d",&status)!=1) return WX_HTTP;
    char *body=end+4;
    size_t n=len-(size_t)(body-buf);
    for (char *p=strstr(buf,"\r\n")+2;p<end;) {
        char *next=strstr(p,"\r\n");
        *next=0;
        char *val=strchr(p,':');
        if (!val) return WX_HTTP;
        *val++=0;
        val+=strspn(val," \t");
        if (!strcasecmp(p,"Content-Length")) {
            if (expected!=-1 || !*val || val[strspn(val,"0123456789")]) return WX_HTTP;
            expected=strtol(val,NULL,10);
        } else if (!strcasecmp(p,"Transfer-Encoding")) {
            if (chunked++ || strcasecmp(val,"chunked")) return WX_HTTP;
        } else if (!strcasecmp(p,"Content-Encoding")) {
            if (gzip++ || strcasecmp(val,"gzip")) return WX_HTTP;
        } else if (!strcasecmp(p,"Content-Type")) {
            json=!strncasecmp(val,"application/json",16) && (!val[16] || val[16]==';');
        } else if (!strcasecmp(p,"Retry-After")) {
            long wait=strtol(val,NULL,10);
            retry=wait>0 && wait<=86400?(int)wait:86400;
        } else if (!strcasecmp(p,"ETag") && strlen(val)<sizeof out->tag && !strpbrk(val,"\r\n")) {
            N_TEXT(out->tag,val);
        } else if (!strcasecmp(p,"Cache-Control")) {
            char *age=strstr(val,"max-age=");
            long seconds=age?strtol(age+8,NULL,10):0;
            if (seconds>out->wait && seconds<=86400) out->wait=(int)seconds;
            if (strstr(val,"no-store")) no_store=1;
        }
        p=next+2;
    }
    if (no_store) out->tag[0]=0;
    if (status==304 && q->tag && *q->tag) return N_SAME;
    if (status==429 || status==503 || status==403 || status==566 || status==567) {
        if (!retry || (status!=429 && status!=503 && retry<3600)) retry=3600;
        out->wait=retry;
        return N_RATE;
    }
    if (status==404 || status==410) return N_MISSING;
    if (status!=200 || !json || (expected>=0 && (chunked || (size_t)expected!=n)) ||
        (chunked && !news_chunks(body,&n)) || !n || n>N_LIMIT) return WX_HTTP;
    char *plain=NULL;
    if (gzip) {
        plain=malloc(N_LIMIT+1);
        if (!plain) return WX_SETUP;
        z_stream stream={0};
        stream.next_in=(Bytef *)body;
        stream.avail_in=(uInt)n;
        stream.next_out=(Bytef *)plain;
        stream.avail_out=N_LIMIT+1;
        if (inflateInit2(&stream,31)!=Z_OK) { free(plain);return WX_SETUP; }
        int result=inflate(&stream,Z_FINISH);
        inflateEnd(&stream);
        if (result!=Z_STREAM_END || stream.avail_in || stream.total_out>N_LIMIT) {
            free(plain);
            return WX_HTTP;
        }
        body=plain;
        n=stream.total_out;
    }
    yyjson_doc *doc=yyjson_read(body,n,0);
    int ok=doc && news_parse(yyjson_doc_get_root(doc),q->kind,q->id,out);
    yyjson_doc_free(doc);
    free(plain);
    return ok?WX_OK:WX_DATA;
}

static int news_request(const char *host,int port,int kind,const char *id,const char *tag,NewsReply *out)
{
    char request[512];
    if (kind<N_HOT || kind>N_STORY || (kind==N_STORY && !story_id(id)) || !tag || strpbrk(tag,"\r\n"))
        return WX_CONFIG;
    int length=snprintf(request,sizeof request,
        "GET /api/v1/%s%s HTTP/1.1\r\nHost: " NEWS_SERVER "\r\n"
        "User-Agent: Kindle-Desk/35 (personal reader)\r\nAccept: application/json\r\n"
        "Accept-Encoding: gzip\r\nConnection: close\r\n%s%s%s\r\n",
        kind==N_HOT?"hot-topics":kind==N_DAILY?"dailies/latest":"stories/",
        kind==N_STORY?id:"",*tag?"If-None-Match: ":"",tag,*tag?"\r\n":"");
    if (length<1 || (size_t)length>=sizeof request) return WX_CONFIG;
    NewsQuery query={kind,id,tag,out};
    return tls_exchange(host,port,"",NEWS_SERVER,request,length,N_WIRE,news_response,&query);
}

int news_fetch(int kind,const char *id,const char *tag,NewsReply *reply)
{
    return news_request(NEWS_SERVER,443,kind,id,tag,reply);
}
