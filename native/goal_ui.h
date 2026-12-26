#ifndef DESK_GOAL_UI_H
#define DESK_GOAL_UI_H
#include "goal_model.h"

enum { GOAL_CLEAR, GOAL_SECONDS, GOAL_CHANGE };
static const wchar_t *goal_names[]={L"",L"自定义",L"考试",L"生日"};
static Goal goal, draft_goal;
static int goal_confirm, goal_error, draft_calendar;

static int resolve_draft(Goal *stored)
{
    Goal g=draft_goal;
    if (draft_calendar) {
        g.field[GOAL_HOUR]=-1;
        g.field[GOAL_MINUTE]=0;
    }
    return goal_resolve(g,stored);
}
static long long goal_seconds_until, goal_shown;

static void goal_open(void)
{
    goal=(Goal){0};
    goal_error=goal_read(&goal)<0;
    goal_confirm=0;
    goal_seconds_until=0;
    menu=GOAL_VIEW;
}

static long long goal_timebase(TimerNow now) { return now.boot<0?now.utc:now.boot; }

/* Minutes are rounded up like the short timer. Seconds only appear on demand. */
static long long goal_days_from(Goal g,long long civil_today)
{
    g.field[GOAL_HOUR]=0;
    return (goal_epoch(g)+28800)/86400-civil_today;
}

static long long goal_left(TimerNow now,int seconds)
{
    if (!goal.label) return 0;
    if (calendar_goal(goal)) {
        long long days=goal_days_from(goal,local_day(now.utc/1000));
        return days>0?days*86400:0;
    }
    long long left=goal_epoch(goal)-now.utc/1000;
    if (left<=0) return 0;
    return seconds?left:(left+59)/60*60;
}

static int goal_changed(void)
{
    if (menu!=GOAL_VIEW || !goal.label || goal_confirm) return 0;
    TimerNow now=timer_now();
    return (goal_seconds_until && goal_timebase(now)>=goal_seconds_until) ||
           goal_left(now,goal_seconds_until!=0)!=goal_shown;
}

static Box goal_button(Point s,int col,double y,double height)
{
    double gap=18,bw=(s.x*.896-2*gap)/3;
    return (Box){s.x*.052+(bw+gap)*col,s.y*y-height/2,bw,height};
}

static Box goal_action(Point s,int col)
{
    return goal_button(s,col,.882,s.x>s.y?116:137);
}

static Box goal_tag(Point s,int label)
{
    return goal_button(s,label-1,.222,s.x>s.y?93:121);
}

static double goal_row(Point s,int i) { return s.y*(.335+.096*i); }
static int goal_height(Point s) { return s.x>s.y?85:117; }
static const int goal_strides[]={5,3,5,5,10};

static void goal_editor(Obj c,Point s)
{
    header(c,s,L"设置目标日");
    caption(c,item_box(s,CLOSE,0),draft_calendar?L"只看日期":L"精确时刻",draft_calendar,36);
    for (int i=1;i<GOAL_LABELS;i++)
        caption(c,goal_tag(s,i),goal_names[i],draft_goal.label==i,39);
    const wchar_t *names[]={L"年",L"月",L"日",L"时",L"分"};
    for (int i=0;i<(draft_calendar?3:GOAL_FIELDS);i++)
        step_row(c,s,goal_row(s,i),goal_height(s),names[i],draft_goal.field[i],
                 goal_strides[i],goal_min[i],goal_max[i]);
    Goal stored;
    int issue=resolve_draft(&stored);
    if (draft_calendar) {
        label(c,L"换城市，日期不变",s.x*.5,s.y*.635,47);
        label(c,L"按当地日历计算相隔天数",s.x*.5,s.y*.707,36);
    }
    wchar_t local[48];
    swprintf(local,48,L"%ls当地时间   ·   24 小时制",here()->name);
    const wchar_t *hint=issue==GOAL_DATE?L"日期不存在，请调整":
                        issue==GOAL_GAP?L"夏令时跳过此时间，请调整":
                        issue==GOAL_FOLD?L"此时间出现两次，请改选其他时间":
                        issue==GOAL_RANGE?L"超出可保存范围，请调整":
                        goal_error?L"保存失败，请重试":
                        draft_calendar?L"点上方「只看日期」可改回精确时刻":
                        !active_place?L"UTC+08   ·   24 小时制":here()->zone?local:L"北京时间   ·   24 小时制";
    label(c,hint,s.x*.5,s.y*.792,fit_em(hint,31,s.x*.9));
    caption(c,item_box(s,RESTORE_BUTTON,0),L"取消",0,43);
    caption(c,item_box(s,RETRY_BUTTON,0),L"保存",1,45);
}

static void goal_face(Obj c,Point s)
{
    double w=s.x,h=s.y;
    int wide=w>h;
    header(c,s,L"目标日");
    if (!goal.label) {
        label(c,goal_error?L"目标日记录无法读取":L"还没有目标日",w*.5,h*.438,wide?78:65);
        label(c,goal_error?L"已保留原文件":L"可以和短倒计时或番茄钟一起使用",w*.5,h*.563,37);
        if (!goal_error)
            caption(c,(Box){w*.21,h*.795-65,w*.58,130},L"设置目标日",1,47);
        return;
    }
    if (goal_confirm) {
        label(c,L"清除这个目标日？",w*.5,h*.448,wide?80:65);
        if (goal_error) label(c,L"清除失败，请重试",w*.5,h*.64,38);
        caption(c,item_box(s,RESTORE_BUTTON,0),L"保留",1,44);
        caption(c,item_box(s,RETRY_BUTTON,0),L"确认清除",0,44);
        return;
    }
    TimerNow now=timer_now();
    if (goal_timebase(now)>=goal_seconds_until) goal_seconds_until=0;
    goal_shown=goal_left(now,goal_seconds_until!=0);
    if (!goal_shown) goal_seconds_until=0;
    wchar_t text[64];
    Goal shown=goal_local(goal);
    const int *f=shown.field;
    int date=calendar_goal(goal);
    if (date) swprintf(text,64,L"%ls   ·   %04d年%d月%d日",goal_names[goal.label],f[0],f[1],f[2]);
    else swprintf(text,64,L"%ls   ·   %04d年%d月%d日   %ls%02d:%02d",
            goal_names[goal.label],f[0],f[1],f[2],period(f[3]),shown_hour(f[3]),f[4]);
    label(c,text,w*.5,h*.248,wide?49:39);
    Goal day=shown;
    day.field[GOAL_HOUR]=0;
    int weekday=(int)((goal_epoch(day)+28800)/86400+4)%7;
    const wchar_t *city=active_place?here()->name:L"UTC+08";
    if (date) swprintf(text,64,L"星期%lc   ·   %ls   ·   日期固定",(wint_t)L"日一二三四五六"[weekday],city);
    else {
        wchar_t zone[16];
        zone_label(zone,local_offset(goal_epoch(goal)));
        swprintf(text,64,L"星期%lc   ·   %ls   ·   %ls",(wint_t)L"日一二三四五六"[weekday],active_place?city:L"精确时刻",zone);
    }
    label(c,text,w*.5,h*.316,fit_em(text,31,w*.9));
    if (!goal_shown) {
        label(c,L"已到达",w*.5,h*.507,wide?168:151);
    } else {
        int days=(int)(goal_shown/86400), hours=(int)(goal_shown/3600%24);
        int minutes=(int)(goal_shown/60%60);
        swprintf(text,64,L"%d 天",days);
        label(c,text,w*.5,h*.476,wide?197:days>=10000?176:189);
        if (date) wcscpy(text,L"按当地日期计算");
        else if (goal_seconds_until)
            swprintf(text,64,L"%02d 小时   %02d 分钟   %02d 秒",hours,minutes,(int)(goal_shown%60));
        else swprintf(text,64,L"%02d 小时   %02d 分钟",hours,minutes);
        label(c,text,w*.5,h*.689,wide?64:54);
    }
    caption(c,goal_action(s,GOAL_CLEAR),L"清除",0,42);
    if (goal_shown && !date)
        caption(c,goal_action(s,GOAL_SECONDS),goal_seconds_until?L"隐藏秒数":L"查看秒数",0,42);
    caption(c,goal_action(s,GOAL_CHANGE),L"修改日期",1,42);
}

static void goal_begin_edit(void)
{
    draft_goal=goal_local(goal);
    draft_calendar=calendar_goal(goal);
    if (draft_calendar) draft_goal.field[GOAL_HOUR]=9;
    if (!goal.label) {
        struct tm t;
        long long now=timer_now().utc/1000;
        time_t tomorrow=(time_t)(now+60*local_offset(now)+86400);
        if (!gmtime_r(&tomorrow,&t)) return;
        draft_goal=(Goal){GOAL_CUSTOM,{1900+t.tm_year,t.tm_mon+1,t.tm_mday,t.tm_hour,t.tm_min}};
        if (!goal_valid(draft_goal)) draft_goal=(Goal){GOAL_CUSTOM,{2099,12,31,23,59}};
    }
    goal_seconds_until=goal_error=0;
    menu=GOAL_EDIT;
}

static void goal_commit(Goal next)
{
    goal_error=!goal_write(next);
    printf("goal-saved=%d enabled=%d\n",!goal_error,!!next.label);
    if (!goal_error) {
        goal=next;
        goal_confirm=0;
        goal_seconds_until=0;
        menu=GOAL_VIEW;
    }
}

static int goal_input(Point s,Point p)
{
    int back=inside_box(p,item_box(s,DONE,0));
    int left=inside_box(p,item_box(s,RESTORE_BUTTON,0));
    int right=inside_box(p,item_box(s,RETRY_BUTTON,0));
    if (menu==GOAL_EDIT) {
        if (back || left) { menu=GOAL_VIEW; goal_error=0; return 1; }
        if (right) {
            Goal stored;
            if (resolve_draft(&stored)!=GOAL_OK) return 0;
            goal_commit(stored);
            return 1;
        }
        if (inside_box(p,item_box(s,CLOSE,0))) { draft_calendar=!draft_calendar;return 1; }
        for (int i=1;i<GOAL_LABELS;i++)
            if (inside_box(p,goal_tag(s,i))) { draft_goal.label=i; return 1; }
        for (int i=0;i<(draft_calendar?3:GOAL_FIELDS);i++)
            if (step_input(s,p,goal_row(s,i),goal_height(s),&draft_goal.field[i],
                           goal_strides[i],goal_min[i],goal_max[i])) return 1;
        return 0;
    }
    if (goal_confirm) {
        if (back || left) { goal_confirm=goal_error=0; return 1; }
        if (right) { goal_commit((Goal){0}); return 1; }
        return 0;
    }
    if (back) { menu=GALLERY; goal_seconds_until=0; return 1; }
    if (!goal.label) {
        if (goal_error || !inside_box(p,(Box){s.x*.21,s.y*.795-65,s.x*.58,130})) return 0;
        goal_begin_edit();
    } else if (inside_box(p,goal_action(s,GOAL_CHANGE))) goal_begin_edit();
    else if (inside_box(p,goal_action(s,GOAL_CLEAR))) {
        goal_confirm=1; goal_seconds_until=0;
    } else if (goal_shown && !calendar_goal(goal) && inside_box(p,goal_action(s,GOAL_SECONDS))) {
        goal_seconds_until=goal_seconds_until?0:goal_timebase(timer_now())+10000;
    } else return 0;
    return 1;
}
#endif
