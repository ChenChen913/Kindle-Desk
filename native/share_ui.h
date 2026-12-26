#ifndef DESK_SHARE_UI_H
#define DESK_SHARE_UI_H
#include "qrcodegen.h"

enum { PHONE_READY, PHONE_WAIT, PHONE_NETWORK, PHONE_EXPIRED };
static struct {
    int mode,state,permit;
    uint8_t code[qrcodegen_BUFFER_LEN_FOR_VERSION(7)];
} phone;

static void phone_open(int mode)
{
    share_stop();
    phone.mode=mode;
    phone.state=PHONE_READY;
}

static void phone_close(void)
{
    share_stop();
    memset(&phone,0,sizeof phone);
}

static int phone_encode(const char *url)
{
    uint8_t temp[sizeof phone.code];
    return qrcodegen_encodeText(url,temp,phone.code,qrcodegen_Ecc_MEDIUM,1,7,
                                qrcodegen_Mask_AUTO,true);
}

static void phone_receive(void)
{
    phone.permit=0;
    phone.state=PHONE_NETWORK;
    if (storage_active() || property("battLevel",-1,100)<=10 ||
        property("state",-1,1)!=POWER_ACTIVE) return;
    int on=property("wirelessEnable",-1,1);
    if (on<0) on=property("wirelessEnableInt",-1,1);
    if (on!=1 || property("activeInterface",-1,1)!=1) return;
    if (!share_begin(phone.mode,goal_timebase(timer_now()))) return;
    if (!phone_encode(share.url)) { share_stop();return; }
    phone.state=PHONE_WAIT;
}

/* The initial explicit action and the fallback button share the same
 * one-shot permission. Never infer permission from a previous session. */
static void phone_allow(void)
{
    if (phone.state!=PHONE_WAIT || phone.permit || share.server<0) return;
    long long now=goal_timebase(timer_now());
    phone.permit=now>=0 && !storage_active() && share_permit(&share.access,share.expires-now)?1:-1;
    if (phone.permit<0) puts("share=permit-unavailable");
}

static int phone_accept(int mode,const char *data,int n)
{
    if (storage_active() || mode!=phone.mode || n<1 || n>SHARE_MAX || memchr(data,0,n)) return 0;
    if (mode==SHARE_POINT) return point_received(data,n);
    if (note_status<0 || !notes_mode || notes_settings!=1) return 0;
    memset(&batch,0,sizeof batch);
    batch.day=book_day;
    batch.mobile=1;
    memcpy(batch.raw,data,n);
    batch.size=n;
    batch.state=import_parse();
    if (batch.state!=B_READY && batch.state!=B_REPEAT) {
        memset(&batch,0,sizeof batch);
        return 0;
    }
    memset(batch.raw,0,sizeof batch.raw);
    notes_settings=writing=show_recent=0;
    menu=NOTES_ADD;
    return 1;
}

static int phone_service(int visible)
{
    if ((phone.mode==SHARE_POINT && (menu!=PLACE_LIST || picker_mode!=PICK_COORD)) ||
        (phone.mode==SHARE_NOTES && (menu!=NOTES_DAY || notes_settings!=1))) {
        phone_close();return 1;
    }
    if (phone.state!=PHONE_WAIT) return 0;
    if (!visible || storage_active()) { phone_close();return 1; }
    int stage=share.stage;
    int result=share_pump(goal_timebase(timer_now()),phone_accept);
    if (!result) return share.stage!=stage;
    if (result>0) phone_close();
    else phone.state=PHONE_EXPIRED;
    dismiss_at=monotonic_ms()+45000;
    return 1;
}

static Box phone_action(Point s,int stop)
{
    return (Box){s.x*(stop?.516:.095),s.y*.843,s.x*.389,s.y*.103};
}

static void phone_face(Obj c,Point s)
{
    int location=phone.mode==SHARE_POINT;
    double x=s.x*.5,h=s.y;
    header(c,s,location?L"手机发地点":L"手机直传");
    if (phone.state==PHONE_WAIT) {
        int count=qrcodegen_getSize(phone.code),block=(int)(h*.453/(count+8));
        int edge=(count+8)*block,top=(int)(h*.177),left=(s.x-edge)/2;
        cairo_set_source_rgb(c,1,1,1);
        plutovg_canvas_rect(c,left,top,edge,edge);cairo_fill(c);
        cairo_set_source_rgb(c,0,0,0);
        for (int y=0;y<count;y++) {
            for (int i=0;i<count;i++)
                if (qrcodegen_getModule(phone.code,i,y))
                    plutovg_canvas_rect(c,left+(4+i)*block,top+(4+y)*block,block,block);
            cairo_fill(c);
        }
        ink(c,0);
        const wchar_t *status=share.stage==2?L"网页已发送   ·   请在手机填写":
            share.stage==1?L"已收到连接   ·   请用系统浏览器打开":L"等待连接   ·   用手机相机扫码";
        label(c,status,x,h*.662,42);
        const wchar_t *tip=share.stage==2?L"若手机页面未显示，请用系统浏览器重新扫码":
            phone.permit<0?L"无法放行，请检查家庭网络或改用电脑":
            phone.permit?L"已允许同网连接   ·   结束后自动撤销":L"一直打不开？点临时放行后再扫码";
        label(c,tip,x,h*.742,35);
        caption(c,phone_action(s,0),phone.permit>0?L"本次已放行":
                phone.permit<0?L"放行不可用":L"临时放行",phone.permit>0,40);
        caption(c,phone_action(s,1),L"停止接收",0,40);
        return;
    }
    const wchar_t *title=phone.state==PHONE_NETWORK?L"请检查无线网络和电量":
        phone.state==PHONE_EXPIRED?L"接收已结束":location?L"从手机发送坐标":L"从手机填写待办";
    label(c,title,x,h*.273,53);
    label(c,L"手机与 Kindle 连接同一可信家庭 Wi-Fi",x,h*.39,38);
    label(c,L"放行仅限本次同网接收，最长三分钟",x,h*.475,36);
    label(c,L"明文传输，请勿填写敏感内容",x,h*.56,35);
    line(c,s.x*.12,h*.657,s.x*.88,h*.657,2);
    wchar_t tip[58];
    if (location) wcscpy(tip,L"从地图复制坐标，确认后用于天气和日照");
    else {
        struct tm day=day_parts(book_day);
        swprintf(tip,58,L"接收至 %d 月 %d 日   ·   还可加 %d 项",
                 day.tm_mon+1,day.tm_mday,NOTE_SLOTS-sheet.count);
    }
    label(c,tip,x,h*.735,35);
    caption(c,item_box(s,RESTORE_BUTTON,0),L"放行并接收",1,40);
    caption(c,item_box(s,RETRY_BUTTON,0),L"普通接收",0,40);
}

static int phone_input(Point s,Point p)
{
    if (inside_box(p,item_box(s,DONE,0)) ||
        (phone.state==PHONE_WAIT && inside_box(p,phone_action(s,1)))) {
        phone_close();return 1;
    }
    if (phone.state==PHONE_WAIT) {
        if (!phone.permit && inside_box(p,phone_action(s,0))) { phone_allow();return 1; }
        return 0;
    }
    int allow=inside_box(p,item_box(s,RESTORE_BUTTON,0));
    if (allow || inside_box(p,item_box(s,RETRY_BUTTON,0))) {
        phone_receive();
        if (allow) phone_allow();
        return 1;
    }
    return 0;
}
#endif
