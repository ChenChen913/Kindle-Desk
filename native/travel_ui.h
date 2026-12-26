#ifndef DESK_TRAVEL_UI_H
#define DESK_TRAVEL_UI_H
#define PLACE_FILE TIMING_PATH "place-v2.cfg"
#define LEGACY_PLACE_FILE TIMING_PATH "place-v1.cfg"

/* DP2 is written atomically. Current city and the last successful automatic
 * match are separate, even after a manual switch or a failed network check. */
typedef struct {
    char magic[4],selected[16],located[16];
    CityHit custom;
} CityPrefs;
static CityPrefs place_prefs;
static CityHit draft_city;
static unsigned last_located,preview_id;
static int place_save_failed;

static unsigned key_id(const char key[16])
{
    for (unsigned i=1;i<PLACE_COUNT;i++)
        if (!memcmp(key,places[i].key,16)) return i;
    return 0;
}

static int place_read(CityPrefs *out,unsigned *id)
{
    *id=0;
    *out=(CityPrefs){.magic="DP2"};
    char raw[sizeof(CityPrefs)+1];
    int status=read_record(PLACE_FILE,raw,sizeof(CityPrefs));
    if (!status) {
        /* Old builds also wrote a project-specific default key. Unknown DP1
         * values must never imply a city, coordinates, or a successful fix. */
        status=read_record(LEGACY_PLACE_FILE,raw,21);
        if (status!=1) return status;
        if (memcmp(raw,"DP1 ",4) || raw[20]!='\n') return -1;
        for (int i=4;i<20;i++) if (!raw[i] || !strchr("0123456789abcdef",raw[i])) return -1;
        *id=key_id(raw+4);
        if (*id) memcpy(out->selected,raw+4,16);
        return 0;
    }
    if (status<0) return -1;
    memcpy(out,raw,sizeof *out);
    if (memcmp(out->magic,"DP2",4)) return -1;
    if (out->located[0] && !key_id(out->located)) return -1;
    CustomCity check;
    if (out->custom.name[0] && !custom_prepare(&check,&out->custom)) return -1;
    if (out->selected[0]=='U' && out->custom.name[0] && !memcmp(check.key,out->selected,16))
        *id=SAVED_CITY;
    else *id=key_id(out->selected);
    return *id?1:-1;
}

static void place_load(long long wall)
{
    unsigned id;
    PlaceClock clock;
    place_error=place_read(&place_prefs,&id)<0;
    memset(custom_city,0,sizeof custom_city);
    if (!place_error && place_prefs.custom.name[0])
        place_error=!custom_prepare(&custom_city[0],&place_prefs.custom);
    if (!place_error && !local_clock(id,wall,&clock)) place_error=1;
    active_place=place_error?0:id;
    last_located=place_error?0:key_id(place_prefs.located);
}

static int place_commit(unsigned id,long long wall,int located)
{
    PlaceClock clock;
    CityPrefs next;
    unsigned old;
    if (!id || (located && id>=PLACE_COUNT) || !local_clock(id,wall,&clock) ||
        storage_active() || place_error || place_read(&next,&old)<0 || old!=active_place ||
        memcmp(&next,&place_prefs,sizeof next)) return 0;
    memcpy(next.selected,place_at(id)->key,16);
    if (located) memcpy(next.located,next.selected,16);
    if (id==PREVIEW_CITY) next.custom=draft_city;
    if (memcmp(&next,&place_prefs,sizeof next) &&
        !write_record(PLACE_FILE,(const char *)&next,sizeof next)) return 0;
    weather_stop();
    place_load(wall);
    weather_load(wall);
    return !place_error && active_place==(id==PREVIEW_CITY?SAVED_CITY:id);
}

static int place_change(unsigned id,long long wall)
{
    return place_commit(id,wall,0);
}

#include "city_picker.h"

static void geo_page(Obj c,Point s)
{
    header(c,s,L"自动换城");
    double x=s.x*.5,h=s.y;
    wchar_t current[48];
    swprintf(current,48,L"%ls   ·   %ls",here()->name,geo_enabled?L"已开启":L"已关闭");
    picker_label(c,current,x,h*.232,51,s.x*.9);
    label(c,L"通过网络地址估算城市，可能有偏差",x,h*.337,41);
    label(c,L"开启后，ipwho.is 会看到你的公网地址",x,h*.418,36);
    label(c,L"打开时钟时检查，使用中每六小时再查",x,h*.489,36);
    label(c,L"匹配后自动切换，手动选城会关闭自动换城",x,h*.56,36);
    line(c,s.x*.09,h*.622,s.x*.91,h*.622,2);
    const wchar_t *hint=geo_status==WX_CONFIG?L"设置异常，请检查存档":
        geo_status==WX_UNSAVED?L"保存失败，保留当前选择":
        geo_busy==NET_AUTO?L"正在估算城市…":
        geo_status==WX_OK?L"已按网络位置更新":
        geo_status==WX_DATA?L"附近没有匹配的城市，请手动选择":
        geo_status==WX_RADIO?L"飞行模式下保留当前选择":
        geo_status==WX_OFFLINE?L"无线网络未连接，保留当前选择":
        geo_status==WX_POWER?L"当前电源或存储状态不宜更新":
        geo_status!=WX_IDLE?L"本次获取失败，保留当前选择":
        L"单独联网，不改变天气开关和飞行模式";
    label(c,hint,x,h*.712,38);
    caption(c,item_box(s,RESTORE_BUTTON,0),geo_enabled?L"重新定位":L"取消",0,41);
    caption(c,item_box(s,RETRY_BUTTON,0),geo_enabled?L"关闭自动":L"开启自动",1,41);
}

/* Resolve the destination independently. Looking at a city must not change
 * the active place, the stored target, or the user's daily notes. */
static int travel_target(wchar_t text[80],unsigned id,PlaceClock today,Goal target)
{
    if (!target.label) return 0;
    if (calendar_goal(target)) {
        long long left=goal_days_from(target,today.local_day);
        if (left>0)
            swprintf(text,80,L"目标日   %d月%d日   ·   当地还剩 %lld 天",target.field[1],target.field[2],left);
        else swprintf(text,80,L"目标日   %d月%d日   ·   当地已到达",target.field[1],target.field[2]);
    } else {
        PlaceClock at;
        if (!local_clock(id,goal_epoch(target),&at)) return 0;
        struct tm t=at.local;
        swprintf(text,80,L"目标日   ·   当地 %d年%d月%d日   %ls%02d:%02d",t.tm_year+1900,t.tm_mon+1,
                 t.tm_mday,period(t.tm_hour),shown_hour(t.tm_hour),t.tm_min);
    }
    return 1;
}

static void place_page(Obj c,Point s)
{
    if (menu==PLACE_LIST) { place_list(c,s); return; }
    if (menu==GEO_PAGE) { geo_page(c,s); return; }
    const Place *dest=place_at(preview_id);
    PlaceClock clock;
    wchar_t msg[80],zone[16];
    int wide=s.x>s.y;
    double x=s.x*.5,y=s.y;
    header(c,s,L"城市预览");
    long long now=timer_now().utc/1000;
    if (!local_clock(preview_id,now,&clock)) {
        label(c,L"超出时区范围，请检查时间",x,y*.46,42);
        return;
    }
    struct tm *t=&clock.local;
    zone_label(zone,clock.offset_minutes);
    int delta=clock.offset_minutes-local_offset(now);
    wchar_t diff[32];
    if (!active_place) wcscpy(diff,L"当地时间");
    else if (!delta) wcscpy(diff,L"与当前城市时间相同");
    else swprintf(diff,32,delta%60?L"比当前城市%ls %d 小时 %d 分":L"比当前城市%ls %d 小时",
                  delta<0?L"慢":L"快",abs(delta)/60,abs(delta)%60);
    long long shift=clock.local_day-local_day(now);
    const wchar_t *relation=!active_place || !shift?L"":shift==-1?L"   ·   前一天":
        shift==1?L"   ·   后一天":shift<0?L"   ·   早两天":L"   ·   晚两天";
    swprintf(msg,80,L"%ls   ·   %ls%ls",dest->name,diff,relation);
    picker_label(c,msg,x,y*.219,wide?45:39,s.x*.9);
    digits(c,choice.font,shown_hour(t->tm_hour),t->tm_min,x,y*.377,wide?572:676,1);
    swprintf(msg,80,L"%d月%d日   星期%lc   %ls   %ls",t->tm_mon+1,t->tm_mday,
             (wint_t)L"日一二三四五六"[t->tm_wday],period(t->tm_hour),zone);
    label(c,msg,x,y*.532,wide?40:37);
    int row=t->tm_yday+(leap(1900+t->tm_year)?365:0);
    int rise,set;
    if (travel_sun(preview_id,t,row,&rise,&set)) {
        swprintf(msg,80,L"日出 %ls%02d:%02d      日落 %ls%02d:%02d",
                 period(rise/60),shown_hour(rise/60),rise%60,period(set/60),shown_hour(set/60),set%60);
        label(c,msg,x,y*.622,wide?42:38);
    } else label(c,solar_notice(polar_day(dest,row)),x,y*.622,38);
    Goal target={0};
    int has_target=goal_read(&target)==1 && travel_target(msg,preview_id,clock,target);
    if (has_target) picker_label(c,msg,x,y*.701,wide?37:34,s.x*.90);
    else line(c,s.x*.09,y*.685,s.x*.91,y*.685,2);
    const wchar_t *hint=wx.enabled?L"天气联网已开，确认后使用所选城市坐标":L"天气联网已关，日期和日照可离线使用";
    if (place_save_failed) hint=L"城市未保存，请检查存档";
    else if (place_error) hint=L"城市设置异常，请检查存档或时间";
    else if (picker_mode==PICK_COORD && preview_id==PREVIEW_CITY) {
        swprintf(msg,80,L"时区参考 %ls   ·   确认将替换自定义地点%ls",
                 place_at(coordinates.reference)->name,geo_enabled?L"并关闭自动换城":L"");
        hint=msg;
    }
    else if (geo_enabled) hint=L"手动确认将关闭自动换城";
    else if (preview_id==PREVIEW_CITY) hint=L"确认后保存此城市，替换上次自定义地点";
    picker_label(c,hint,x,y*(has_target?.769:.74),wide?34:31,s.x*.906);
    caption(c,item_box(s,RESTORE_BUTTON,0),L"取消",0,41);
    caption(c,item_box(s,RETRY_BUTTON,0),L"确认使用",1,41);
}

static int place_input(Point s,Point p)
{
    int back=inside_box(p,item_box(s,DONE,0));
    int left=inside_box(p,item_box(s,RESTORE_BUTTON,0));
    int right=inside_box(p,item_box(s,RETRY_BUTTON,0));
    if (menu==GEO_PAGE) {
        if (back || (left && !geo_enabled)) place_open();
        else if (right) geo_set(!geo_enabled);
        else if (left && !geo_busy) geo_due=0;
        else return 0;
        return 1;
    }
    if (menu==PLACE_PREVIEW) {
        if (back || left) menu=PLACE_LIST;
        else if (right) {
            place_save_failed=(geo_enabled && !geo_set(0)) || !place_change(preview_id,timer_now().utc/1000);
            if (!place_save_failed) menu=CLOCK_VIEW;
        } else return 0;
        return 1;
    }
    return picker_input(s,p,back);
}
#endif
