#ifndef DESK_DAILY_UI_H
#define DESK_DAILY_UI_H
#include "daily_face.h"
#include "desk_power.h"
#include "awake.h"

enum { FONT, ORIENT, INFO, HOURS, COLON, NIGHT, ROWS, DONE, RESTORE_BUTTON, RETRY_BUTTON, CLOSE,
       POWER_PAGE, SHOW_DISPLAY, SHOW_WEATHER, SHOW_GOAL, RESUME_TIMER };

static int options(int item)
{
    if (item==FONT) return FONT_COUNT;
    return item==ORIENT || item==NIGHT ? 3 : 2;
}

/* Header, navigation and hit targets all use logical panel coordinates. */
static Box item_box(Point s,int item,int opt)
{
    double w=s.x,h=s.y,side=w*.052;
    int wide=w>h;
    if (item==RESUME_TIMER) return (Box){w-side-686,h*.087-47,202,94};
    if (item==DONE || item==CLOSE) {
        double bw=item==DONE?190:246;
        return (Box){w-side-bw-(item==CLOSE?212:0),h*.087-47,bw,94};
    }
    if (item==POWER_PAGE || item==SHOW_DISPLAY || item==SHOW_WEATHER || item==SHOW_GOAL) {
        int col=item==SHOW_DISPLAY?0:item==POWER_PAGE?1:item==SHOW_WEATHER?2:3;
        double gap=wide?20:14,bw=(w-2*side-3*gap)/4;
        double bh=wide?111:133;
        return (Box){side+col*(bw+gap),h*.911-bh/2,bw,bh};
    }
    if (item==RESTORE_BUTTON || item==RETRY_BUTTON) {
        double bw=(w-2*side-34)/2,bh=wide?109:127;
        return (Box){side+(item==RESTORE_BUTTON?0:bw+34),h*.882-bh/2,bw,bh};
    }
    int n=options(item);
    double left=item==FONT?side:w*(wide?.224:.237);
    double gap=wide?20:15,bw=(w-side-left-(n-1)*gap)/n;
    if (item==FONT) return (Box){left+(bw+gap)*opt,h*.185,bw,h*.159};
    double bh=h*.097;
    return (Box){left+(bw+gap)*opt,h*(.426+(item-1)*.119)-bh/2,bw,bh};
}

static Box card_box(Point s,int index)
{
    int cols=3, rows=(FACE_COUNT+cols-1)/cols;
    double gap=17,side=s.x*.052;
    double w=(s.x-2*side-(cols-1)*gap)/cols,h=(s.y*.619-(rows-1)*gap)/rows;
    return (Box){side+(index%cols)*(w+gap),s.y*.174+(index/cols)*(h+gap),w,h};
}

static int inside_box(Point p,Box b)
{
    return p.x>=b.x && p.x<b.x+b.w && p.y>=b.y && p.y<b.y+b.h;
}

static void box_outline(Obj c,Box b,int selected)
{
    plutovg_canvas_round_rect(c,b.x,b.y,b.w,b.h,18,18);
    if (selected) cairo_fill(c);
    else { cairo_set_line_width(c,2.5); cairo_stroke(c); }
}

static void caption(Obj c,Box b,const wchar_t *text,int active,double em)
{
    box_outline(c,b,active);
    ink(c,active);
    label(c,text,b.x+b.w/2,b.y+b.h/2,em);
    ink(c,0);
}

static int timer_active(void);

static void header(Obj c,Point s,const wchar_t *title)
{
    double x=s.x*.052;
    label(c,title,x+wcslen(title)*27,s.y*.087,52);
    line(c,x,s.y*.148,s.x-x,s.y*.148,3);
    caption(c,item_box(s,DONE,0),menu==GALLERY?L"完成":L"返回",1,42);
    if (menu==GALLERY)
        caption(c,item_box(s,CLOSE,0),L"关闭时钟",0,41);
    if (save_error && !(menu==GALLERY && timer_active())) label(c,L"未保存",s.x*.052+359,s.y*.087,32);
}

static void gallery(Obj c,Point s)
{
    static const wchar_t *names[]={L"日历",L"指针",L"纯数字",L"双行",L"翻页",L"点阵",
                                   L"像素夜城",L"漫画猫耳",L"极客仪表"};
    header(c,s,L"选择表盘");
    if (timer_active()) caption(c,item_box(s,RESUME_TIMER,0),L"看计时",0,38);
    for (int i=0;i<FACE_COUNT;i++) {
        Box b=card_box(s,i);
        int selected=choice.face==i;
        double x=b.x+b.w/2,y=b.y+b.h*.391,w=smaller(b.w,b.h*1.66);
        plutovg_canvas_round_rect(c,b.x,b.y,b.w,b.h,21,21);
        cairo_set_line_width(c,selected?7:2.3);
        cairo_stroke(c);
        if (selected) {
            double tx=b.x+b.w-29,ty=b.y+29;
            dot(c,tx,ty,16);
            ink(c,1);
            line(c,tx-9,ty,tx-2,ty+7,4.7);
            line(c,tx-3,ty+7,tx+10,ty-7,4.7);
            ink(c,0);
        }
        if (i==CALENDAR) {
            digits(c,choice.font,10,28,x,y,w*.53,1);
            label(c,L"12月20日   星期日",x,y-b.h*.238,20);
            line(c,x-w*.27,y+b.h*.215,x+w*.27,y+b.h*.215,2.5);
        } else if (i==HANDS) {
            struct tm sample={.tm_hour=10,.tm_min=8};
            dial(c,x,y,b.h*.272,&sample);
        } else if (i==PURE) {
            numerals(c,choice.font,10,28,x,y,w*.83,1,!choice.no_colon);
        } else if (i==STACK) {
            pair_at(c,10,x,y-b.h*.15,b.h*.383,b.h*.25);
            pair_at(c,28,x,y+b.h*.15,b.h*.383,b.h*.25);
        } else if (i==FLAPS) {
            flip_clock(c,10,28,x,y,smaller(w*.79,b.h),0);
        } else if (i==MATRIX) matrix_at(c,10,28,x,y,w*.81,0);
        else if (i==PIXEL) {
            double u=b.h*.032;
            cairo_save(c); cairo_translate(c,x-7*u,y-7*u); cairo_scale(c,u,u);
            roof_cat(c,0,0); tile(c,-3,15,21,1);
            cairo_restore(c);
        } else if (i==MANGA) manga_art(c,x,y+w*.155,w*.687);
        else seven_time(c,10,28,x,y,w*.80);
        label(c,names[i],x,b.y+b.h*.814,s.x>s.y?35:38);
    }
    int em=s.x>s.y?43:37;
    caption(c,item_box(s,SHOW_DISPLAY,0),L"显示设置",0,em);
    caption(c,item_box(s,POWER_PAGE,0),L"前光与电源",0,em);
    caption(c,item_box(s,SHOW_WEATHER,0),L"天气与城市",0,em);
    caption(c,item_box(s,SHOW_GOAL,0),L"目标日",0,em);
}

static void settings_face(Obj c,Point sz)
{
    static const wchar_t *styles[]={L"细体",L"黑体",L"圆体",L"衬线"};
    static const wchar_t *rows[]={NULL,L"方向",L"信息",L"时制",L"冒号",L"夜间"};
    static const wchar_t *words[][3]={{NULL},{L"横屏",L"反向",L"竖屏"},
        {L"完整",L"简明"},{L"24 小时",L"12 小时"},{L"显示",L"隐藏"},{L"关闭",L"自动",L"常开"}};
    int active[]={choice.font,choice.rotation==CW90?0:choice.rotation==CW270?1:2,
                  choice.lite,choice.twelve,choice.no_colon,choice.night};
    int wide=sz.x>sz.y;
    header(c,sz,L"显示设置");
    for (int row=0;row<ROWS;row++) {
        if (row!=FONT) {
            Box first=item_box(sz,row,0);
            double x=sz.x*.052,cy=first.y+first.h*.5;
            const wchar_t *hint=row==INFO?L"日历和指针":row==NIGHT?L"前光不变":NULL;
            label(c,rows[row],x+label_width(rows[row],43)*.5,cy-(hint?18:0),43);
            if (hint) label(c,hint,x+label_width(hint,29)*.5,cy+26,29);
        }
        for (int i=0;i<options(row);i++) {
            Box b=item_box(sz,row,i);
            int selected=active[row]==i;
            double cx=b.x+b.w/2,cy=b.y+b.h/2;
            if (row==FONT) {
                box_outline(c,b,selected);
                ink(c,selected);
                digits(c,i,10,28,cx,b.y+b.h*.368,b.w*(wide?.69:.82),1);
                label(c,styles[i],cx,b.y+b.h*.77,35);
                ink(c,0);
            } else if (row==NIGHT && i==AUTO_NIGHT) {
                box_outline(c,b,selected);
                ink(c,selected);
                label(c,words[row][i],cx,cy-18,40);
                label(c,L"23:00 至 05:00",cx,cy+25,wide?29:27);
                ink(c,0);
            } else caption(c,b,words[row][i],selected,42);
        }
    }
}

#include "power_ui.h"
#include "weather_demo.h"
#include "timer_ui.h"
#include "share_io.h"
static void phone_open(int mode);
#include "weather_ui.h"
#include "notes.h"
#include "study.h"
#include "share_ui.h"

static void frame(Obj c,Display d,const struct tm *t)
{
    cairo_save(c);
    dark_frame=night_at(t->tm_hour);
    ink(c,1); cairo_paint(c); ink(c,0);
    if (d.rotation==CW90) {
        cairo_translate(c,d.w,0); cairo_rotate(c,pi/2);
    } else if (d.rotation==CW270) {
        cairo_translate(c,0,d.h); cairo_rotate(c,-pi/2);
    }
    Point s=logical_size(d);
    if (phone.mode) phone_face(c,s);
    else switch (menu) {
        case STUDY: study_face(c,s,t); break;
        case NOTES_DAY: case NOTES_ADD: case NOTES_MONTH: notes_face(c,s); break;
        case POWER: power_face(c,s); break;
        case GALLERY: gallery(c,s); break;
        case DISPLAY_PREFS: settings_face(c,s); break;
        case WEATHER_DEMO: weather_demo(c,s); break;
        case WEATHER_PAGE: weather_page(c,s); break;
        case PLACE_LIST: case PLACE_PREVIEW: case GEO_PAGE: place_page(c,s); break;
        case TIMER_PAGE: timer_face(c,s); break;
        case FOCUS_PREFS: duration_page(c,s); break;
        case GOAL_VIEW: goal_face(c,s); break;
        case GOAL_EDIT: goal_editor(c,s); break;
        default: clock_face(c,s,t); break;
    }
    cairo_restore(c);
}

static const char *view_name(void)
{
    static const char *pages[]={"clock","gallery","power","settings","weather-demo","timer","durations",
                                "goal","goal-edit","weather","notes","notes-add","notes-month","study",
                                "places","place-preview","auto-city"};
    static const char *faces[]={"digital","analog","pure","stack","flap","matrix","pixel","manga","tech"};
    return menu?pages[menu]:faces[choice.face];
}

enum { NOTHING, REDRAW, EXIT_NOW };
static int daily_input(Point sz,Point p,long long now,unsigned held)
{
    if (held>=2000 && held<30000) return EXIT_NOW;
    dismiss_at=now+45000;
    if (phone.mode) return phone_input(sz,p)?REDRAW:NOTHING;
    if (menu==STUDY) {
        int action=study_input(sz,p);
        return action==2?EXIT_NOW:action?REDRAW:NOTHING;
    }
    if (notes_mode) {
        if (menu==GOAL_EDIT || menu==GOAL_VIEW) {
            if (!goal_input(sz,p)) return NOTHING;
            if (menu==GALLERY) open_month();
            return REDRAW;
        }
        int action=notes_input(sz,p);
        return action==2?EXIT_NOW:action?REDRAW:NOTHING;
    }
    if (timer_tick()) return REDRAW;
    if (menu==TIMER_PAGE) {
        if (!timer_prompt && countdown.state==TIMER_READY && inside_box(p,item_box(sz,DONE,0)))
            return EXIT_NOW;
        return timer_input(sz,p)?REDRAW:NOTHING;
    }
    if (menu==FOCUS_PREFS) return duration_input(sz,p)?REDRAW:NOTHING;
    if (menu==GOAL_VIEW || menu==GOAL_EDIT) return goal_input(sz,p)?REDRAW:NOTHING;
    if (menu==CLOCK_VIEW) { menu=GALLERY; return REDRAW; }
    if (menu==POWER) return power_input(sz,p,now)?REDRAW:NOTHING;
    if (menu==PLACE_LIST || menu==PLACE_PREVIEW || menu==GEO_PAGE) return place_input(sz,p)?REDRAW:NOTHING;
    if (inside_box(p,item_box(sz,DONE,0))) {
        menu=menu==GALLERY?CLOCK_VIEW:menu==WEATHER_DEMO?WEATHER_PAGE:GALLERY;
        return REDRAW;
    }
    if (menu==WEATHER_DEMO) return weather_input(sz,p)?REDRAW:NOTHING;
    if (menu==WEATHER_PAGE) return weather_controls(sz,p,now)?REDRAW:NOTHING;
    if (menu==GALLERY) {
        if (inside_box(p,item_box(sz,CLOSE,0))) return EXIT_NOW;
        if (inside_box(p,item_box(sz,POWER_PAGE,0))) {
            menu=POWER; request_power(READ_POWER);
            refresh_idle(now,!covered);
            return REDRAW;
        }
        if (inside_box(p,item_box(sz,SHOW_DISPLAY,0))) { menu=DISPLAY_PREFS; return REDRAW; }
        if (inside_box(p,item_box(sz,SHOW_WEATHER,0))) { menu=WEATHER_PAGE; return REDRAW; }
        if (inside_box(p,item_box(sz,SHOW_GOAL,0))) { goal_open(); return REDRAW; }
        if (timer_active() && inside_box(p,item_box(sz,RESUME_TIMER,0))) { menu=TIMER_PAGE; return REDRAW; }
        for (int i=0;i<FACE_COUNT;i++) {
            if (!inside_box(p,card_box(sz,i))) continue;
            if (choice.face!=i) { choice.face=i; save_settings(); }
            menu=CLOCK_VIEW;
            return REDRAW;
        }
        return NOTHING;
    }
    for (int row=0;row<ROWS;row++) {
        for (int i=0;i<options(row);i++) {
            if (!inside_box(p,item_box(sz,row,i))) continue;
            switch (row) {
            case FONT: choice.font=i; break;
            case ORIENT: choice.rotation=i==0?CW90:i==1?CW270:PORTRAIT; break;
            case INFO: choice.lite=i; break;
            case HOURS: choice.twelve=i; break;
            case COLON: choice.no_colon=i; break;
            case NIGHT: choice.night=i; break;
            }
            save_settings();
            return REDRAW;
        }
    }
    return NOTHING;
}
#endif
