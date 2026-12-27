#ifndef DESK_WEATHER_UI_H
#define DESK_WEATHER_UI_H
#include "weather_job.h"

static const wchar_t *sky_name(int code)
{
    switch (code) {
        case 1: return L"少云";
        case 56: case 57: case 66: case 67: return L"冻雨";
        case 63: return L"中雨";
        case 80: case 81: case 82: return L"阵雨";
        case 85: case 86: return L"阵雪";
        default: return conditions[weather_kind(code)];
    }
}

static int degrees(int v) { return (v+(v<0?-5:5))/10; }

static void weather_stamp(wchar_t *text,size_t n,long long when)
{
    struct tm t;
    if (!civil_time((time_t)when,&t)) { text[0]=0; return; }
    int hour=t.tm_hour;
    swprintf(text,n,L"%ls%02d:%02d",period(hour),shown_hour(hour),t.tm_min);
}

/* The dial shows one weather cue. The detail page always spells out
 * the condition, including distinctions that share a symbol. */
static void weather_lines(wchar_t *main,wchar_t *detail,int dial)
{
    const Weather *w=&wx.data;
    const wchar_t *city=dial && here()->zone?L"":here()->name;
    const wchar_t *sky=dial && choice.icons?L"":sky_name(w->code);
    swprintf(main,48,L"%ls%ls%d °C%ls%ls",city,*city?L"   ":L"",degrees(w->temp),
             *sky?L"   ":L"",sky);
    if (wx.view==SHOW_CACHED) {
        wchar_t stamp[16];
        weather_stamp(stamp,16,w->observed);
        swprintf(detail,48,L"缓存 %ls",stamp);
    } else if (dial) detail[0]=0;
    else swprintf(detail,48,L"最低 %d °C   最高 %d °C",degrees(w->low),degrees(w->high));
}

typedef struct {
    double icon_x,icon_size,main_x,main_em,detail_x,detail_em;
} WeatherRow;

static WeatherRow weather_row(int w,int wide,int icons,const wchar_t *main,const wchar_t *detail)
{
    double icon=icons?(wide?62:70):0;
    double before=icons?icon+(wide?18:24):0;
    double em=wide?46:51,small=wide?34:38,gap=*detail?(wide?27:38):0;
    double a=label_width(main,em),b=label_width(detail,small);
    double width=before+a+gap+b;
    double limit=w*(wide?.34:.85),scale=width>limit?limit/width:1;
    double left=w*(wide?.232:.5)-width*scale/2;
    return (WeatherRow){left+icon*scale/2,icon*scale,
        left+(before+a/2)*scale,em*scale,left+(width-b/2)*scale,small*scale};
}

#ifdef CLOCK_WEATHER_ART
static int weather_band(int wide)
{
    if (!weather_full() || !choice.scene || !active_place || !wx.enabled ||
        wx.view!=SHOW_CURRENT || !landscape_kind(weather_kind(wx.data.code))) return 0;
    return wide?76:choice.face==HANDS?94:120;
}
#endif

/* Replace only the daylight duration. Keep the clock and both sun times. */
static int live_strip(Obj c,int w,int h,double y,double rule)
{
    if (wx.view==SHOW_DAYLIGHT) return 0;
    wchar_t main[48],detail[48];
    weather_lines(main,detail,1);
    int wide=w>h,kind=weather_kind(wx.data.code);
    double middle=wide?y:(rule+y)*.5;
#ifdef CLOCK_WEATHER_ART
    double band=weather_band(wide);
    if (band)
        weather_landscape(c,kind,(Box){w*.062,rule-band,w*.876,band},
                          (unsigned)(wx.data.observed/900)%WEATHER_PHASES);
#else
    if (choice.scene && wx.view==SHOW_CURRENT)
        weather_edges(c,kind,(Box){0,0,w,h});
#endif
    WeatherRow row=weather_row(w,wide,choice.icons,main,detail);
    if (choice.icons) weather_symbol(c,kind,row.icon_x,middle,row.icon_size);
    label(c,main,row.main_x,middle,row.main_em);
    if (*detail) label(c,detail,row.detail_x,middle,row.detail_em);
    return 1;
}

enum { WX_SWITCH, WX_REFRESH, WX_ICONS, WX_EDGES, WX_PREVIEW, WX_PLACES, WX_BUTTONS };
#include "travel_ui.h"

static Box wx_box(Point s,int item)
{
    double x=s.x*.052,gap=22,width=s.x-2*x;
    double w=(width-gap)/2;
    return (Box){x+(item%2)*(w+gap),s.y*(.489+.133*(item/2)),w,s.y*.106};
}

static const wchar_t *weather_status(void)
{
    if (place_error) return L"城市配置异常，已暂停天气更新";
    if (!active_place) return L"请选择城市或开启自动换城";
    if (wx.status==WX_CONFIG) return L"联网设置未保存，请检查配置文件";
    if (!wx.enabled) return L"开启后仅使用已连接的无线网络";
    if (!weather_full()) return L"请选日历或指针表盘，并开启完整信息";
    switch (wx.status) {
        case WX_PENDING: return L"正在更新天气";
        case WX_RADIO: return L"系统无线开关已关，请检查飞行模式";
        case WX_RADIO_UNKNOWN: return L"未读到无线状态，请稍后再试";
        case WX_DNS: return L"无法解析天气服务地址";
        case WX_CONNECT: return L"天气服务连接超时，请稍后再试";
        case WX_HANDSHAKE_TIMEOUT: return L"建立安全连接超时";
        case WX_READ_TIMEOUT: return L"等待天气数据超时";
        case WX_WORKER: return L"天气任务异常退出，请重新更新";
        case WX_RANDOM: return L"系统随机源未就绪，请稍后再试";
        case WX_ROOTS: return L"天气服务证书加载失败";
        case WX_SETUP: return L"安全连接初始化失败";
        case WX_OFFLINE: return L"尚未连上无线网络";
        case WX_POWER: return L"电量低或设备待机，已暂停更新";
        case WX_NETWORK: return L"暂时无法连接天气服务";
        case WX_TLS: return L"安全连接失败，请检查网络和系统时间";
        case WX_HTTP: return L"天气服务暂不可用";
        case WX_DATA: return L"天气数据无效，请检查系统时间";
        case WX_TIMEOUT: return L"更新超时，稍后自动重试";
        case WX_UNSAVED: return L"天气已更新，未能保存缓存";
        default: return wx.view==SHOW_DAYLIGHT?L"等待更新":L"约每 20 分钟自动更新";
    }
}

static void weather_page(Obj c,Point s)
{
    int wide=s.x>s.y;
    double x=s.x*.5,y=s.y*.265;
    header(c,s,L"天气与城市");
    if (wx.view!=SHOW_DAYLIGHT) {
        wchar_t main[48],detail[48],line2[80],stamp[16];
        weather_lines(main,detail,0);
        weather_stamp(stamp,16,wx.data.observed);
        label(c,main,x,y,fit_em(main,wide?71:59,s.x*.88));
        if (wx.view==SHOW_CURRENT) swprintf(line2,80,L"%ls   ·   数据时间 %ls",detail,stamp);
        else swprintf(line2,80,L"%ls   ·   旧数据",detail);
        label(c,line2,x,s.y*.352,fit_em(line2,wide?38:34,s.x*.89));
    } else {
        picker_label(c,here()->name,x,y,wide?76:70,s.x*.9);
        label(c,!active_place?L"当前沿用 UTC+08":wx.enabled?L"暂无可用天气":L"天气联网已关闭",x,s.y*.352,41);
    }
    label(c,weather_status(),x,s.y*.421,wide?37:34);
    caption(c,wx_box(s,WX_SWITCH),wx.enabled?L"联网更新   开":L"联网更新   关",wx.enabled,42);
    Box refresh=wx_box(s,WX_REFRESH);
    if (!active_place || !wx.enabled || !weather_full() || wx.status==WX_PENDING || wx.cooling)
        label(c,!active_place?L"选城后可更新":!wx.enabled?L"联网后可更新":!weather_full()?L"已暂停更新":
              wx.status==WX_PENDING?L"更新中":L"稍后可刷新",
              refresh.x+refresh.w/2,refresh.y+refresh.h/2,38);
    else caption(c,refresh,L"立即更新",0,42);
    caption(c,wx_box(s,WX_ICONS),choice.icons?L"天气图标   开":L"天气图标   关",choice.icons,42);
    caption(c,wx_box(s,WX_EDGES),choice.scene?L"雨雪点缀   开":L"雨雪点缀   关",choice.scene,42);
    caption(c,wx_box(s,WX_PREVIEW),L"离线效果预览",0,42);
    caption(c,wx_box(s,WX_PLACES),L"选择城市",0,42);
    label(c,L"开启后发送城市坐标   ·   仅日历和指针完整模式更新",x,s.y*.927,wide?30:28);
}

static int weather_controls(Point s,Point p,long long now)
{
    for (int i=0;i<WX_BUTTONS;i++) {
        if (!inside_box(p,wx_box(s,i))) continue;
        if (i==WX_SWITCH) {
            if (!weather_set(!wx.enabled)) {
                if (wx.enabled) { weather_stop(); wx.enabled=0; wx.view=SHOW_DAYLIGHT; }
                wx.status=WX_CONFIG;
                return 1;
            }
            weather_stop();
            long long guard=wx.manual_after;
            weather_load(time(NULL));
            wx.manual_after=guard;
        } else if (i==WX_REFRESH) {
            if (!active_place || !wx.enabled || !weather_full() || wx.pid || now<wx.manual_after) return 0;
            wx.due=0;
        } else if (i==WX_PREVIEW) menu=WEATHER_DEMO;
        else if (i==WX_PLACES) place_open();
        else {
            if (i==WX_ICONS) choice.icons=!choice.icons;
            else choice.scene=!choice.scene;
            save_settings();
        }
        return 1;
    }
    return 0;
}
#endif
