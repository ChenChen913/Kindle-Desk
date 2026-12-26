#ifndef DESK_TIMER_UI_H
#define DESK_TIMER_UI_H
#include "timer_store.h"

enum { TIMER_LESS, TIMER_MORE, TIMER_PRIMARY, TIMER_AGAIN, TIMER_CANCEL,
       TIMER_KEEP, TIMER_CONFIRM, TIMER_PRESET };
enum { FOCUS_TAB, SHORT_TAB, FOCUS_RESET, FOCUS_EDIT, FOCUS_DIR, DOWN_DIR, UP_DIR, ROTATE_TIMER };
static const int presets[]={5,10,15,24,30,60};
static int timer_rotation=-1, rotation_error;
static int timer_rotation_read(void)
{
    char b[3];
    int status=read_record(TIMER_ORIENT_FILE,b,2);
    if (!status) return -1;
    if (status<0 || b[0]<'0' || b[0]>'2' || b[1]!='\n') return -2;
    return b[0]-'0';
}

static int active_rotation(void)
{
    if (menu==STUDY) return study_rotation;
    if (notes_mode && notes_direction) return notes_direction-1;
    if ((menu==TIMER_PAGE || menu==FOCUS_PREFS) && timer_rotation>=0) return timer_rotation;
    return choice.rotation;
}
static Countdown countdown={.minutes=5};
static int timer_prompt, timer_error, timer_shown;
static int timer_up(void) { return countdown.round?focus_up:plain_up; }

#ifdef CLOCK_HOST_TEST
static TimerNow *timer_fixture;
#endif

static long long timer_ms(clockid_t clock)
{
    struct timespec t;
    if (clock_gettime(clock,&t)) return -1;
    return t.tv_sec*1000LL+t.tv_nsec/1000000;
}

static TimerNow timer_now(void)
{
#ifdef CLOCK_HOST_TEST
    if (timer_fixture) return *timer_fixture;
#endif
    return (TimerNow){timer_ms(CLOCK_REALTIME),timer_ms(CLOCK_BOOTTIME)};
}

static void timer_report_clock(void)
{
    long long boot=timer_ms(CLOCK_BOOTTIME), mono=timer_ms(CLOCK_MONOTONIC);
    printf("timer-clock=%s suspend-ms=%lld\n",boot<0?"realtime":"boottime",
           boot<0 || mono<0?-1:boot-mono);
}

static void timer_change(Countdown next)
{
    countdown=next;
    timer_prompt=0;
    timer_error=storage_active() || !timer_write(next);
    if (!next.round) short_minutes=next.minutes;
    printf("timer-state=%d minutes=%d saved=%d round=%d rest=%d watch=%d up=%d\n",
           next.state,next.minutes,!timer_error,next.round,next.rest,next.watch,focus_up);
    if (next.state==TIMER_FINISHED) menu=TIMER_PAGE;
}

static void timer_load(void)
{
    Countdown saved=timer_ready(5);
    focus_plan=focus_defaults;
    short_minutes=5; pending_round=1;
    focus_up=plain_up=0;
    timer_error=read_timer_plan(&saved,&focus_plan)<0;
    countdown=timer_restore(saved,timer_now());
    if (!countdown.round) short_minutes=countdown.minutes;
    else pending_round=countdown.round;
    printf("timer-load=%d valid=%d\n",countdown.state,!timer_error);
    if (countdown.state==TIMER_FINISHED) {
        menu=TIMER_PAGE;
        if (saved.state==TIMER_RUNNING) timer_change(countdown);
    }
}

/* Open the first tab only for an idle session. Never replace a pending result. */
static void timer_entry(void)
{
    menu=TIMER_PAGE;
    if (countdown.state==TIMER_READY) countdown=focus_ready(pending_round,0);
}

/* Only re-save on exit if an OS clock correction changed the UTC deadline. */
static void timer_exit(void)
{
    if (countdown.state!=TIMER_RUNNING || storage_active()) return;
    TimerNow now=timer_now();
    if (countdown.watch) {
        timer_change(timer_start(timer_pause(countdown,now),now));
        return;
    }
    long long left=timer_remaining(countdown,now);
    if (!left) timer_change(timer_finished(countdown));
    else if (timer_error || llabs(now.utc+left-countdown.due_utc)>1000) {
        countdown.due_utc=now.utc+left;
        timer_change(countdown);
    }
}

/* Consume a tap arriving at expiry so it cannot acknowledge an unseen alert. */
static int timer_tick(void)
{
    if (countdown.watch || countdown.state!=TIMER_RUNNING || covered || timer_remaining(countdown,timer_now())) return 0;
    timer_change(timer_finished(countdown));
    return 1;
}

static int timer_stays_open(void)
{
    return menu==STUDY || notes_mode || menu==FOCUS_PREFS || menu==GOAL_VIEW || menu==GOAL_EDIT ||
        menu==TIMER_PAGE;
}

static Box timer_box(Point s,int item)
{
    double w=s.x,h=s.y,side=w*.07;
    int wide=w>h;
    if (item>=TIMER_PRESET) {
        int i=item-TIMER_PRESET, cols=wide?6:3;
        double gap=16,bw=(w-2*side-gap*(cols-1))/cols,bh=wide?98:108;
        return (Box){side+(bw+gap)*(i%cols),h*(wide?.692:.624)+(i/cols)*(bh+gap)-bh/2,bw,bh};
    }
    if (item==TIMER_LESS || item==TIMER_MORE) {
        double bw=wide?164:145;
        return (Box){item==TIMER_LESS?side:w-side-bw,h*.428-69,bw,138};
    }
    double bh=wide?132:153,y=h*.877-bh/2;
    if (item==TIMER_KEEP || item==TIMER_CONFIRM || countdown.state==TIMER_FINISHED ||
        (countdown.watch && countdown.state!=TIMER_READY)) {
        double bw=(w-2*side-24)/2;
        return (Box){item==TIMER_KEEP || item==TIMER_AGAIN?side:w-side-bw,y,bw,bh};
    }
    if (countdown.state==TIMER_READY) return (Box){side,y,w-side*2,bh};
    double bw=(w-2*side-48)/3;
    int col=item==TIMER_CANCEL?0:item==TIMER_AGAIN?1:2;
    return (Box){side+(bw+24)*col,y,bw,bh};
}

#include "focus_ui.h"
#include "goal_ui.h"

static int timer_active(void) { return countdown.state!=TIMER_READY; }

static int timer_display_minutes(TimerNow now)
{
    if (countdown.watch) return (int)(watch_elapsed(countdown,now)/ONE_MINUTE);
    int left=timer_minutes(timer_remaining(countdown,now));
    return timer_up()?countdown.minutes-left:left;
}

static int timer_wait(TimerNow now,int show,int delay)
{
    if (show && timer_display_minutes(now)!=timer_shown) return 1;
    if (!countdown.watch) return timer_delay(timer_remaining(countdown,now),show,delay);
    if (!show) return delay;
    int next=ONE_MINUTE-(int)(watch_elapsed(countdown,now)%ONE_MINUTE);
    return next<delay?next:delay;
}

static void watch_face(Obj c,Point s)
{
    int ready=countdown.state==TIMER_READY, stopped=countdown.state==TIMER_FINISHED;
    int paused=countdown.state==TIMER_PAUSED;
    long long elapsed=watch_elapsed(countdown,timer_now());
    timer_shown=(int)(elapsed/ONE_MINUTE);
    int hours=timer_shown/60;
    wchar_t text[64];
    if (hours>=100) swprintf(text,64,L"%ls   ·   %d 天",stopped?L"计时结束":paused?L"已暂停":L"已用时间",hours/24);
    else wcscpy(text,stopped?L"计时结束":paused?L"已暂停":ready?L"不限时长":L"正在计时");
    label(c,text,s.x*.5,s.y*.24,46);
    digits(c,choice.font,hours>=100?hours%24:hours,timer_shown%60,s.x*.5,s.y*.46,
           s.x*(s.x>s.y?.72:.87),1);
    if (stopped || paused)
        swprintf(text,64,L"%d 小时   %02d 分   %02d 秒",hours,timer_shown%60,(int)(elapsed/1000%60));
    else wcscpy(text,L"时  ·  分     暂停可看秒数");
    label(c,text,s.x*.5,s.y*.69,42);
    if (!ready) caption(c,timer_box(s,TIMER_AGAIN),stopped?L"定时模式":L"结束",0,46);
    caption(c,timer_box(s,TIMER_PRIMARY),stopped?L"完成":ready?L"开始":paused?L"继续":L"暂停",1,48);
}

static void timer_header(Obj c,Point s)
{
    if (countdown.state==TIMER_READY && !timer_prompt) { timer_tabs(c,s); return; }
    if (countdown.state==TIMER_FINISHED) return;
    const wchar_t *title=countdown.watch?L"正计时":countdown.round?L"番茄钟":L"计时";
    label(c,title,s.x*.052+81,s.y*.087,52);
    if (!timer_prompt && !countdown.watch)
        caption(c,timer_tab(s,FOCUS_DIR),timer_up()?L"正计时":L"倒计时",1,40);
    if (!timer_prompt) timer_rotate_button(c,s);
    if (!timer_prompt) caption(c,item_box(s,DONE,0),L"表盘",0,42);
    line(c,s.x*.052,s.y*.148,s.x*.948,s.y*.148,3);
}

static void timer_face(Obj c,Point s)
{
    double w=s.x,h=s.y;
    int wide=w>h, minutes=countdown.minutes;
    wchar_t text[48];
    timer_header(c,s);
    if (countdown.watch) watch_face(c,s);
    else if (countdown.state==TIMER_FINISHED && countdown.round) {
        focus_end(c,s);
    } else if (countdown.state==TIMER_FINISHED) {
        label(c,L"时间到",w*.5,h*.408,wide?170:156);
        swprintf(text,48,L"%d 分钟%ls已结束",minutes,plain_up?L"正计时":L"倒计时");
        label(c,text,w*.5,h*.603,49);
        caption(c,timer_box(s,TIMER_AGAIN),L"再来一次",0,48);
        caption(c,timer_box(s,TIMER_PRIMARY),L"知道了",1,48);
    } else {
        if (timer_prompt) {
            if (timer_prompt==TIMER_AGAIN && countdown.rest) wcscpy(text,L"跳过这次休息？");
            else if (timer_prompt==TIMER_AGAIN) swprintf(text,48,L"重新计时 %d 分钟？",minutes);
            else wcscpy(text,countdown.round?L"重置为第一轮专注？":L"取消这次计时？");
            label(c,text,w*.5,h*.454,wide?74:64);
            caption(c,timer_box(s,TIMER_KEEP),L"保留",1,46);
            const wchar_t *confirm=timer_prompt==TIMER_AGAIN?(countdown.rest?L"确认跳过":L"确认重来"):
                countdown.round?L"确认重置":L"确认取消";
            caption(c,timer_box(s,TIMER_CONFIRM),confirm,0,46);
        } else if (countdown.state==TIMER_READY && countdown.round) {
            focus_setup(c,s);
        } else if (countdown.state==TIMER_READY) {
            pair_at(c,minutes,w*.5,h*(wide?.407:.392),wide?351:391,wide?214:255);
            label(c,L"目标分钟",w*.5,h*(wide?.561:.523),39);
            caption(c,timer_box(s,TIMER_LESS),L"−",0,78);
            caption(c,timer_box(s,TIMER_MORE),L"+",0,78);
            for (int i=0;i<6;i++) {
                swprintf(text,48,L"%d 分",presets[i]);
                caption(c,timer_box(s,TIMER_PRESET+i),text,minutes==presets[i],43);
            }
            caption(c,timer_box(s,TIMER_PRIMARY),plain_up?L"开始正计时":L"开始倒计时",1,49);
        } else {
            int paused=countdown.state==TIMER_PAUSED;
            if (countdown.round)
                swprintf(text,48,L"第 %d 轮   ·   %ls%ls",countdown.round,focus_label(),
                         paused?L"   已暂停":L"");
            else swprintf(text,48,L"目标 %d 分钟%ls",minutes,paused?L"   ·   已暂停":L"");
            if (paused) {
                int seconds=timer_up()?
                    (int)((minutes*ONE_MINUTE-countdown.paused_ms)/1000):(int)((countdown.paused_ms+999)/1000);
                label(c,text,w*.5,h*.245,46);
                digits(c,choice.font,seconds/60,seconds%60,w*.5,h*.466,w*(wide?.70:.88),1);
                label(c,L"分  ·  秒",w*.5,h*.69,44);
            } else {
                timer_shown=timer_display_minutes(timer_now());
                label(c,text,w*.5,h*.239,44);
                pair_at(c,timer_shown,w*.5,h*.461,wide?488:574,wide?325:394);
                label(c,timer_up()?L"已用分钟":timer_shown==1?L"最后一分钟":L"分钟",w*.5,h*.69,46);
            }
            caption(c,timer_box(s,TIMER_CANCEL),countdown.round?L"重置":L"取消",0,46);
            caption(c,timer_box(s,TIMER_AGAIN),countdown.rest?L"跳过休息":L"重来",0,46);
            caption(c,timer_box(s,TIMER_PRIMARY),paused?L"继续":L"暂停",1,46);
        }
    }
    if (timer_error || rotation_error) label(c,timer_error?L"计时未保存":L"方向未保存",w*.5,h*(wide?.766:.787),32);
}

static int timer_input(Point s,Point p)
{
    int state=countdown.state, minutes=countdown.minutes;
    if (!timer_prompt && state!=TIMER_FINISHED && inside_box(p,timer_tab(s,ROTATE_TIMER))) {
        timer_rotation=s.x>s.y?PORTRAIT:(choice.rotation==CW270?CW270:CW90);
        char b[2]={(char)('0'+timer_rotation),'\n'};
        rotation_error=storage_active() || timer_rotation_read()==-2 || !write_record(TIMER_ORIENT_FILE,b,2);
        return 1;
    }
    if (!timer_prompt && state!=TIMER_FINISHED && inside_box(p,item_box(s,DONE,0))) {
        menu=CLOCK_VIEW;
        return 1;
    }
    if (timer_prompt) {
        if (inside_box(p,timer_box(s,TIMER_KEEP))) timer_prompt=0;
        else if (inside_box(p,timer_box(s,TIMER_CONFIRM))) {
            if (timer_prompt==TIMER_CANCEL)
                timer_change(countdown.round?focus_ready(1,0):timer_ready(minutes));
            else if (countdown.rest) timer_change(next_focus(countdown));
            else {
                Countdown fresh=countdown.round?focus_ready(countdown.round,0):timer_ready(minutes);
                timer_change(timer_start(fresh,timer_now()));
            }
        } else return 0;
        return 1;
    }
    if (state!=TIMER_READY && state!=TIMER_FINISHED && !countdown.watch && inside_box(p,timer_tab(s,FOCUS_DIR))) {
        if (countdown.round) focus_up=!focus_up;
        else plain_up=!plain_up;
        timer_change(countdown);
        return 1;
    }
    if (state==TIMER_READY && timer_tab_input(s,p)) return 1;
    if (countdown.watch) {
        if (inside_box(p,timer_box(s,TIMER_PRIMARY))) {
            if (state==TIMER_FINISHED) timer_change(timer_ready(minutes));
            else if (state==TIMER_RUNNING) timer_change(timer_pause(countdown,timer_now()));
            else timer_change(timer_start(countdown,timer_now()));
        } else if (state!=TIMER_READY && inside_box(p,timer_box(s,TIMER_AGAIN))) {
            if (state==TIMER_FINISHED) timer_change(timer_ready(minutes));
            else {
                Countdown result=timer_pause(countdown,timer_now());
                result.state=TIMER_FINISHED;
                timer_change(result);
            }
        } else return 0;
        return 1;
    }
    if (state==TIMER_FINISHED && countdown.round) return focus_end_input(s,p);
    if (inside_box(p,timer_box(s,TIMER_PRIMARY))) {
        if (state==TIMER_FINISHED) {
            timer_change(timer_ready(minutes));
        } else if (state==TIMER_RUNNING) timer_change(timer_pause(countdown,timer_now()));
        else timer_change(timer_start(countdown,timer_now()));
        return 1;
    }
    if (state==TIMER_READY) {
        if (countdown.round) return 0;
        if (inside_box(p,timer_box(s,TIMER_LESS)) && minutes>1) --minutes;
        if (inside_box(p,timer_box(s,TIMER_MORE)) && minutes<TIMER_MAX_MINUTES) ++minutes;
        for (int i=0;i<6;i++)
            if (inside_box(p,timer_box(s,TIMER_PRESET+i))) minutes=presets[i];
        if (minutes==countdown.minutes) return 0;
        countdown.minutes=minutes;
    } else if (inside_box(p,timer_box(s,TIMER_AGAIN))) {
        if (state==TIMER_FINISHED) timer_change(timer_start(timer_ready(minutes),timer_now()));
        else timer_prompt=TIMER_AGAIN;
    } else if (state!=TIMER_FINISHED && inside_box(p,timer_box(s,TIMER_CANCEL))) {
        timer_prompt=TIMER_CANCEL;
    } else return 0;
    return 1;
}
#endif
