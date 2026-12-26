#ifndef KINDLE_NEWS_UI_H
#define KINDLE_NEWS_UI_H
#include "news_job.h"
#include "qrcodegen.h"

enum { NEWS_BACK, NEWS_REFRESH, NEWS_TAB_HOT, NEWS_TAB_DAILY, NEWS_PREV, NEWS_NEXT, NEWS_QR, NEWS_ROW };
static Box news_box(Point s,int id)
{
    double w=s.x-104,rh=(s.y-334)/5;
    switch (id) {
        case NEWS_BACK: return (Box){52,40,180,86};
        case NEWS_REFRESH: return (Box){s.x-232,40,180,86};
        case NEWS_TAB_HOT: return (Box){52,148,210,88};
        case NEWS_TAB_DAILY: return (Box){296,148,184,88};
        case NEWS_PREV: return (Box){52,s.y-140,210,92};
        case NEWS_NEXT: return (Box){s.x-262,s.y-140,210,92};
        case NEWS_QR: return (Box){s.x/2-162,s.y-140,324,92};
        default: return (Box){52,236+(id-NEWS_ROW)*rh,w,rh};
    }
}

/* JSON strings have already passed yyjson UTF-8 validation. Decode without
 * depending on the reader's locale or splitting a multibyte character. */
static void news_wide(wchar_t *dst,size_t cap,const char *text)
{
    const unsigned char *p=(const unsigned char *)text;
    size_t used=0;
    while (*p && used+1<cap) {
        unsigned c=*p++;
        if (c>=128) {
            int extra=c>=240?3:c>=224?2:1;
            c&=127u>>(extra+1);
            while (extra-- && (*p&192)==128) c=c*64+(*p++&63);
        }
        if (c<33 || c==0x3000 || c==0xa0) {
            if (used && dst[used-1]!=' ') dst[used++]=L' ';
        } else if (label_glyph((wchar_t)c)) dst[used++]=(wchar_t)c;
        else if (c>=0xff01 && c<=0xff5e && label_glyph((wchar_t)(c-0xfee0)))
            dst[used++]=(wchar_t)(c-0xfee0);
        else if (c<0x200b || c>0x200f) dst[used++]=L'?';
    }
    dst[used]=0;
}

static void news_left(Obj c,const wchar_t *s,double x,double y,double em)
{
    label(c,s,x+label_width(s,em)*.5,y,em);
}

static const wchar_t *news_line(const wchar_t *src,wchar_t *row,double width,double em)
{
    while (*src==L' ') src++;
    size_t n=0;
    double x=0;
    while (src[n] && n<124) {
        const Glyph *glyph=label_glyph(src[n]);
        double dx=(28+(glyph?glyph->advance:320))*em/1000;
        if (x+dx>width) break;
        x+=dx;
        n++;
    }
    if (n>1 && src[n] && wcschr(L"，。！？；：、）》」】,.!?:;",src[n])) n--;
    if (n>1 && src[n] && src[n]<128 && src[n-1]<128 && src[n]!=' ') {
        size_t k=n;
        while (k>0 && src[k-1]<128 && src[k-1]!=' ') k--;
        if (k>n/2) n=k;
    }
    wmemcpy(row,src,n);
    row[n]=0;
    return src+n;
}

static const wchar_t *news_hint(void)
{
    switch (news.status) {
        case WX_PENDING: return L"正在读取…";
        case WX_POWER: return L"请断开数据线并检查电量";
        case WX_RADIO: case WX_OFFLINE: return L"请连接 Wi-Fi 后刷新";
        case N_RATE: return L"请求间隔未到，请稍后再试";
        case WX_TLS: return L"请检查系统日期和网络";
        case WX_DATA: return L"内容不完整，请稍后刷新";
        case N_MISSING: return L"内容已下线";
        case N_SAME: return L"暂无更新";
        case WX_OK: case WX_IDLE: return L"";
        default: return L"读取失败，请稍后再试";
    }
}

static void news_list(Obj c,Point s)
{
    NewsReply *feed=news_feed();
    caption(c,news_box(s,NEWS_BACK),L"工具",0,38);
    caption(c,news_box(s,NEWS_REFRESH),L"刷新",0,38);
    label(c,L"每日 AI 资讯",s.x*.5,82,56);
    for (int i=0;i<2;i++) {
        Box b=news_box(s,NEWS_TAB_HOT+i);
        label(c,i?L"AI 日报":L"当前热点",b.x+b.w*.5,190,42);
        if (i==news.tab) line(c,b.x,233,b.x+b.w,233,7);
    }
    line(c,52,236,s.x-52,236,2);
    if (!feed->count) {
        label(c,news_hint(),s.x*.5,s.y*.49,42);
        return;
    }
    for (int i=0;i<feed->count;i++) {
        Box b=news_box(s,NEWS_ROW+i);
        wchar_t num[8],title[769],rows[3][128];
        news_wide(title,769,feed->entries[i].title);
        swprintf(num,8,L"%02d",i+1);
        double mid=b.y+b.h*.5,em=43,avail=b.w-175;
        int count=0;
        const wchar_t *p;
        for (;;) {
            p=title;
            count=0;
            while (*p && count<2) p=news_line(p,rows[count++],avail,em);
            if (!*p || em<=35) break;
            em-=4;
        }
        if (*p && count) {
            wchar_t *last=rows[count-1];
            size_t len=wcslen(last);
            while (len && label_width(last,em)+em*1.1>avail) last[--len]=0;
            wcscat(last,L"…");
        }
        news_left(c,num,58,mid,54);
        for (int j=0;j<count;j++) news_left(c,rows[j],166,mid+(j-(count-1)*.5)*em*1.39,em);
        line(c,s.x-86,mid-14,s.x-72,mid,3);
        line(c,s.x-72,mid,s.x-86,mid+14,3);
        if (i+1<feed->count) line(c,52,b.y+b.h,s.x-52,b.y+b.h,1.4);
    }
    const wchar_t *status=news_hint();
    wchar_t date[16];
    news_wide(date,16,feed->date);
    news_left(c,*status?status:date,54,s.y-54,31);
    label(c,L"AIHOT",s.x-107,s.y-54,31);
}

static void news_code(Obj c,Point s,NewsItem *item)
{
    uint8_t code[qrcodegen_BUFFER_LEN_FOR_VERSION(20)],temp[sizeof code];
    const char *url=item->original[0]?item->original:item->canonical;
    caption(c,news_box(s,NEWS_BACK),L"返回",0,38);
    if (!qrcodegen_encodeText(url,temp,code,qrcodegen_Ecc_MEDIUM,1,20,qrcodegen_Mask_AUTO,true)) {
        label(c,L"链接暂不可用",s.x*.5,s.y*.5,44);
        return;
    }
    int n=qrcodegen_getSize(code),unit=(int)(s.y*.60/(n+8)),edge=(n+8)*unit;
    int x=(int)(s.x-edge)/2,y=(int)(s.y-edge)/2;
    cairo_set_source_rgb(c,1,1,1);
    plutovg_canvas_rect(c,x,y,edge,edge);cairo_fill(c);
    cairo_set_source_rgb(c,0,0,0);
    for (int j=0;j<n;j++) {
        for (int i=0;i<n;i++) if (qrcodegen_getModule(code,i,j))
            plutovg_canvas_rect(c,x+(4+i)*unit,y+(4+j)*unit,unit,unit);
        cairo_fill(c);
    }
    ink(c,0);
    char host[128]={0};
    size_t len=strcspn(url+8,"/?#");
    if (len<sizeof host) memcpy(host,url+8,len);
    wchar_t domain[128];
    news_wide(domain,128,host);
    label(c,domain,s.x*.5,s.y*.86,fit_em(domain,37,s.x-100));
}

static void news_face(Obj c,Point s)
{
    if (news.article<0) { news_list(c,s);return; }
    NewsReply *feed=news_feed();
    NewsItem *it=&feed->entries[news.article];
    if (news.qr) { news_code(c,s,it);return; }
    caption(c,news_box(s,NEWS_BACK),L"列表",0,38);
    wchar_t text[6145],row[128],source[160];
    double y=202,limit=s.y-235;
    int page=0;
    news.more=0;
    for (int part=0;part<2;part++) {
        double em=part?39:49,leading=part?66:69;
        news_wide(text,6145,part?it->text:it->title);
        const wchar_t *p=text;
        if (part && !*p) p=*news_hint()?news_hint():L"请扫码查看原文";
        while (*p) {
            if (y>limit) { y=201;page++; }
            if (page>news.page) { news.more=1;break; }
            p=news_line(p,row,s.x-128,em);
            if (page==news.page) news_left(c,row,64,y,em);
            y+=leading;
        }
        if (news.more) break;
        y+=35;
    }
    news_wide(source,160,it->source[0]?it->source:"AIHOT");
    news_left(c,source,64,s.y-195,fit_em(source,32,s.x-128));
    if (news.page || news.article) caption(c,news_box(s,NEWS_PREV),news.page?L"上一页":L"上一篇",0,36);
    if (news.more || news.article+1<feed->count)
        caption(c,news_box(s,NEWS_NEXT),news.more?L"下一页":L"下一篇",0,36);
    caption(c,news_box(s,NEWS_QR),it->original[0]?L"原文二维码":L"站内二维码",0,36);
}

static int news_input(Point s,Point p)
{
    if (inside_box(p,news_box(s,NEWS_BACK))) {
        if (news.qr) { news.qr=0;return 1; }
        news_stop();
        if (news.article<0) study.view=S_HOME;
        news.article=-1;
        news.status=news_feed()->count?WX_IDLE:WX_OFFLINE;
        return 1;
    }
    if (news.qr) return 0;
    if (news.article>=0) {
        if (inside_box(p,news_box(s,NEWS_QR))) { news.qr=1;return 1; }
        int step=inside_box(p,news_box(s,NEWS_PREV))?-1:inside_box(p,news_box(s,NEWS_NEXT))?1:0;
        if (!step) return 0;
        if (step<0?news.page>0:news.more) { news.page+=step;return 1; }
        int index=news.article+step;
        if (index<0 || index>=news_feed()->count) return 0;
        news_stop();
        news.article=index;
        news.page=0;
        news_start(0);
        return 1;
    }
    for (int k=0;k<2;k++) if (inside_box(p,news_box(s,NEWS_TAB_HOT+k))) {
        if (news.tab==k) return 0;
        news_stop();
        news.tab=k;
        news_start(0);
        return 1;
    }
    if (news.pid) return 0;
    if (inside_box(p,news_box(s,NEWS_REFRESH))) { news_start(1);return 1; }
    for (int i=0;i<news_feed()->count;i++) if (inside_box(p,news_box(s,NEWS_ROW+i))) {
        news.article=i;
        news.page=news.more=0;
        news_start(0);
        return 1;
    }
    return 0;
}
#endif
