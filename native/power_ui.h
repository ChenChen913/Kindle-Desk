#ifndef DESK_POWER_UI_H
#define DESK_POWER_UI_H

enum { BACK, DARKER, BRIGHTER, ORIGINAL, RECHECK, GAUGE };
static Box light_box(Point s,int item)
{
    double w=s.x,h=s.y;
    double bh=w>h ? 122:143;
    if (item==BACK) return item_box(s,DONE,0);
    if (item==ORIGINAL || item==RECHECK)
        return item_box(s,item==ORIGINAL?RESTORE_BUTTON:RETRY_BUTTON,0);
    if (item==GAUGE) return (Box){w*.224,h*.366-bh/2,w*.552,bh};
    return (Box){w*(item==DARKER?.067:.803),h*.366-bh/2,w*.130,bh};
}

static Box idle_box(Point s,int index)
{
    double start=s.x*.235,gap=16,width=(s.x*.933-start-2*gap)/3;
    double height=s.x>s.y?103:122;
    return (Box){start+(width+gap)*index,s.y*.634-height/2,width,height};
}

static void power_face(Obj c,Point s)
{
    const wchar_t *texts[]={L"返回",L"−",L"+",L"恢复原值",L"重新读取"};
    double w=s.x,h=s.y;
    wchar_t light[40],battery[32];
    label(c,L"前光与电源",w*.067+151,h*.103,58);
    line(c,w*.067,h*.185,w*.933,h*.185,3);
    if (power.level>=0) swprintf(light,40,L"亮度   %d / %d",power.level,power.limit);
    else wcscpy(light,L"亮度暂不可用");
    label(c,light,w*.5,h*.254,53);
    int usable=power.issue!=POWER_MISSING && power.level>=0;
    for (int i=0;i<GAUGE;i++) {
        Box b=light_box(s,i);
        int disabled=(i==DARKER && (!usable || power.level==0)) ||
            (i==BRIGHTER && (!usable || power.level>=power.limit)) ||
            (i==ORIGINAL && power.last<0);
        if (disabled) cairo_set_source_rgb(c,.55,.55,.55);
        box_outline(c,b,i==BACK);
        if (i==BACK) ink(c,1);
        label(c,texts[i],b.x+b.w/2,b.y+b.h/2,i==DARKER || i==BRIGHTER?77:44);
        ink(c,0);
    }
    Box track=light_box(s,GAUGE);
    double step=track.w/power.limit;
    for (int i=0;i<power.limit;i++) {
        double x=track.x+(i+.5)*step;
        int height=i<power.level?63:23;
        line(c,x,h*.366-height/2,x,h*.366+height/2,step*.65);
    }
    wchar_t restore[32];
    swprintf(restore,32,L"退出时钟后恢复至 %d 档",power.before);
    const wchar_t *note=power.before>=0?restore:L"调节暂不可用";
    if (power.issue==POWER_MISSING) note=L"调节暂不可用";
    if (power.issue==POWER_EXTERNAL) note=L"亮度已在系统更改";
    if (power.issue==POWER_ERROR) note=L"调节失败   ·   请重新读取";
    label(c,note,w*.5,h*.474,38);
    line(c,w*.067,h*.54,w*.933,h*.54,2.5);
    if (power.battery>=0)
        swprintf(battery,32,L"%d%%%ls",power.battery,power.charging==1?L"   充电中":L"");
    else wcscpy(battery,L"未知");
    const wchar_t *modes[]={L"时钟内",L"仅插电",L"随系统"};
    const wchar_t *status[]={L"按系统时间休眠",L"已请求常显",L"等待插电",
        L"低电量暂停常显",L"整机已常显",L"常显暂不可用",L"后台暂停常显",
        L"系统休眠中",L"连接电脑时暂停"};
    label(c,L"常显",w*.067+47,h*.634,45);
    for (int i=0;i<3;i++) {
        Box b=idle_box(s,i);
        int active=(int)awake_mode==2-i;
        box_outline(c,b,active);
        ink(c,active);
        label(c,modes[i],b.x+b.w/2,b.y+b.h/2,45);
        ink(c,0);
    }
    wchar_t summary[64];
    const wchar_t *message=(power.legacy==1 || power.inhibit==1)?status[IDLE_OTHER]:status[idle_result];
    if (timer_hold && idle_result==IDLE_SENT) message=L"计时期间常显";
    swprintf(summary,64,L"%ls   ·   电量 %ls%ls",message,battery,awake_unsaved?L"   ·   未保存":L"");
    label(c,summary,w*.5,h*.754,w>h?38:34);
}

/* Adjust only after a deliberate tap. A missing value must never mean zero. */
static int power_input(Point s,Point pt,long long now)
{
    for (int i=0;i<3;i++) {
        if (inside_box(pt,idle_box(s,i))) {
            select_idle((KeepAwake)(2-i),now);
            return 1;
        }
    }
    for (int i=0;i<=GAUGE;i++) {
        Box b=light_box(s,i);
        if (!inside_box(pt,b)) continue;
        if (i==BACK) { menu=GALLERY; return 1; }
        if (i==RECHECK) {
            request_power(READ_POWER);
            next_idle_check=0;
            refresh_idle(now,!covered);
            return 1;
        }
        if (i==ORIGINAL) {
            if (power.last<0) return 0;
            request_power(RESET_LIGHT);
            return 1;
        }
        if (power.issue==POWER_MISSING || power.level<0) return 0;
        int target=i==GAUGE ? (int)((pt.x-b.x)*power.limit/b.w+.5):
            light_step(power.level,i==DARKER?-1:1,power.limit);
        if (target<0 || target==power.level) return 0;
        request_power(target);
        return 1;
    }
    return 0;
}
#endif
