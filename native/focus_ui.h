#ifndef DESK_FOCUS_UI_H
#define DESK_FOCUS_UI_H
#include "duration_ui.h"

static const wchar_t *focus_label(void)
{
    return !countdown.rest?L"专注":countdown.round==4?L"长休息":L"短休息";
}

static Box timer_tab(Point s,int tab)
{
    int wide=s.x>s.y;
    if (tab==ROTATE_TIMER) return (Box){item_box(s,DONE,0).x-218,s.y*.087-47,198,94};
    if (tab==FOCUS_TAB || tab==SHORT_TAB) {
        double width=wide?288:223;
        return (Box){s.x*.052+tab*(width+16),s.y*.087-47,width,94};
    }
    if (tab==UP_DIR || tab==DOWN_DIR) {
        double width=wide?218:237;
        return (Box){s.x*.5+(tab==UP_DIR?9:-width-9),s.y*.218-43,width,86};
    }
    if (tab==FOCUS_DIR) return (Box){s.x*(wide?.38:.37)-112,s.y*.087-47,224,94};
    double width=wide?275:288;
    return (Box){s.x*.5-width*.5+(countdown.round>1?(tab==FOCUS_EDIT?-1:1)*(width*.5+10):0),
                 s.y*.704-46,width,92};
}

static void timer_rotate_button(Obj c,Point s)
{
    caption(c,timer_tab(s,ROTATE_TIMER),s.x>s.y?L"转竖屏":L"转横屏",0,39);
}

static void timer_tabs(Obj c,Point s)
{
    for (int i=0;i<=1;i++) {
        Box b=timer_tab(s,i);
        int selected=i==FOCUS_TAB?!!countdown.round:!countdown.round;
        label(c,i==FOCUS_TAB?L"番茄钟":L"计时",b.x+b.w*.5,b.y+b.h*.5,selected?53:44);
        if (selected) line(c,b.x,s.y*.147,b.x+b.w,s.y*.147,11);
    }
    timer_rotate_button(c,s);
    caption(c,item_box(s,DONE,0),L"退出",0,42);
    line(c,s.x*.052,s.y*.148,s.x*.948,s.y*.148,2);
    caption(c,timer_tab(s,DOWN_DIR),L"倒计时",!timer_up(),39);
    caption(c,timer_tab(s,UP_DIR),L"正计时",timer_up(),39);
}

static int timer_tab_input(Point s,Point p)
{
    if (inside_box(p,timer_tab(s,DOWN_DIR)) || inside_box(p,timer_tab(s,UP_DIR))) {
        int up=inside_box(p,timer_tab(s,UP_DIR));
        if (timer_up()==up) return 0;
        if (countdown.round) focus_up=up; else plain_up=up;
        timer_change(countdown);
    } else if (countdown.round && inside_box(p,timer_tab(s,SHORT_TAB))) {
        pending_round=countdown.round;
        countdown=timer_ready(short_minutes);
    } else if (!countdown.round && inside_box(p,timer_tab(s,FOCUS_TAB))) {
        short_minutes=countdown.minutes;
        countdown=focus_ready(pending_round,0);
    } else if (countdown.round && inside_box(p,timer_tab(s,FOCUS_EDIT))) {
        draft_plan=focus_plan; duration_error=0; menu=FOCUS_PREFS;
    } else if (countdown.round>1 && inside_box(p,timer_tab(s,FOCUS_RESET))) {
        timer_prompt=TIMER_CANCEL;
    } else return 0;
    return 1;
}

static void focus_setup(Obj c,Point s)
{
    double w=s.x,h=s.y;
    int wide=w>h;
    wchar_t text[64];
    pair_at(c,countdown.minutes,w*.5,h*.420,wide?358:474,wide?229:315);
    swprintf(text,64,L"第 %d 轮专注   ·   短休 %d 分   ·   每四轮长休 %d 分",
             countdown.round,focus_length(1,1),focus_length(4,1));
    label(c,text,w*.5,h*.578,wide?39:36);
    caption(c,timer_tab(s,FOCUS_EDIT),L"时长设置",0,38);
    if (countdown.round>1) caption(c,timer_tab(s,FOCUS_RESET),L"重置轮次",0,38);
    swprintf(text,64,L"开始专注   %d 分钟",countdown.minutes);
    caption(c,timer_box(s,TIMER_PRIMARY),text,1,47);
}

static void focus_end(Obj c,Point s)
{
    double w=s.x,h=s.y;
    int rest=countdown.rest, round=countdown.round;
    wchar_t text[48];
    swprintf(text,48,L"第 %d 轮   ·   %d 分钟",round,countdown.minutes);
    label(c,text,w*.5,h*.249,44);
    label(c,rest?L"休息结束":L"专注完成",w*.5,h*.43,w>h?148:126);
    if (rest) swprintf(text,48,L"下一轮   ·   专注 %d 分钟",focus_length(1,0));
    else swprintf(text,48,L"接下来   ·   %ls %d 分钟",round==4?L"长休息":L"短休息",focus_length(round,1));
    label(c,text,w*.5,h*.627,46);
    caption(c,timer_box(s,TIMER_AGAIN),rest?L"下一轮准备":L"跳过休息",0,45);
    caption(c,timer_box(s,TIMER_PRIMARY),rest?L"开始专注":L"开始休息",1,45);
}

static int focus_end_input(Point s,Point p)
{
    int rest=countdown.rest;
    if (inside_box(p,timer_box(s,TIMER_PRIMARY))) {
        Countdown next=rest?next_focus(countdown):focus_ready(countdown.round,1);
        timer_change(timer_start(next,timer_now()));
    } else if (inside_box(p,timer_box(s,TIMER_AGAIN))) {
        timer_change(next_focus(countdown));
    } else return 0;
    return 1;
}
#endif
