/* Only for offscreen tests. X11 events are sent to this process's own unmapped window. */
#define CHECK(expr) do { if (!(expr)) { printf("test failed line=%d %s\n",__LINE__,#expr); return 30; } } while (0)
static int inject(Point p,int held)
{
    Point xy;
    if (!to_panel(panel,p,&xy)) return -3;
    int result=0;
    for (int i=0;i<2;i++) {
        xcb_button_press_event_t event={0};
        event.response_type=i?XCB_BUTTON_RELEASE:XCB_BUTTON_PRESS;
        event.event=g.win; event.detail=1;
        event.event_x=xy.x; event.event_y=xy.y; event.time=10000+i*held;
        if (!checked(xcb_send_event_checked(g.conn,0,g.win,i?XCB_EVENT_MASK_BUTTON_RELEASE:
                     XCB_EVENT_MASK_BUTTON_PRESS,(const char *)&event),"tap")) return -3;
        for (;;) {
            xcb_generic_event_t *e=xcb_wait_for_event(g.conn);
            if (!e) return -3;
            int done=(e->response_type&127)==event.response_type;
            result=handle(e); free(e);
            if (done || result) break;
        }
    }
    return result;
}
/* Count actual offscreen draws, including state changes that do not save PNGs.
 * Only emit a stable screen name and logical orientation. */
static const char *audit_screen_name(void)
{
    if (phone.mode) {
        if (phone.mode==SHARE_POINT) return phone.state==PHONE_WAIT?"location-qr":"location-phone";
        return phone.state==PHONE_WAIT?"notes-qr":"notes-phone";
    }
    if (menu==STUDY) {
        switch (study.view) {
        case S_HOME: return "tools";
        case S_HELP: return "guide-index";
        case S_GUIDE_INFO: return "guide-open";
        case S_READ: return study.section>=S_FIRST_HELP?"guide-text":"legacy-reader";
        case S_TOC: return "legacy-contents";
        case S_MARKS: return "legacy-marks";
        case S_NEWS:
            if (news.qr) return "news-qr";
            if (news.article>=0) return "news-detail";
            return news.tab==N_DAILY?"news-daily":"news-top";
        }
    }
    if (menu==NOTES_DAY || menu==NOTES_ADD || menu==NOTES_MONTH) {
        if (notes_settings) return "notes-settings";
        if (menu==NOTES_ADD && batch.state) return batch.mobile?"notes-received":"notes-usb";
        if (menu==NOTES_ADD && writing) return "notes-pinyin";
        if (menu==NOTES_ADD && show_recent) return "notes-recent";
    }
    if (menu==PLACE_LIST) {
        switch (picker_mode) {
        case PICK_COUNTRY: return "country";
        case PICK_CITY: return "cities";
        case PICK_FIND: return choosing_zone?"zone-search":"city-search";
        case PICK_WEB: return "online-results";
        case PICK_COORD: return "coordinates";
        }
    }
    if (menu==TIMER_PAGE) {
        if (countdown.watch) return "stopwatch";
        if (countdown.round) return "pomodoro";
        if (plain_up) return "count-up";
    }
    return view_name();
}
static int render_test(struct tm *t,const char *name)
{
    if (!draw(t) || !copy_area()) return 0;
    if (getenv("CLOCK_ORIENTATION_AUDIT"))
        printf("screen\t%s\t%d\n",audit_screen_name(),panel.rotation==CW90?90:panel.rotation==CW270?270:0);
    if (name) {
        Point s=logical_size(panel);
        plutovg_surface_t *flat=plutovg_surface_create(s.x,s.y);
        Obj cr=plutovg_canvas_create(flat);
        if (panel.rotation==CW90) { cairo_translate(cr,0,panel.w); cairo_rotate(cr,-pi/2); }
        if (panel.rotation==CW270) { cairo_translate(cr,panel.h,0); cairo_rotate(cr,pi/2); }
        frame(cr,panel,t);
        plutovg_canvas_destroy(cr);
        char path[128];
        snprintf(path,sizeof path,"build/daily-%s.png",name);
        int ok=plutovg_surface_write_to_png(flat,path);
        plutovg_surface_destroy(flat);
        if (!ok) return 0;
    }
    return 1;
}
static int check_awake(void)
{
    int writes=fixture->writes;
    CHECK(property("touchScreenSaverTimeout",2,1)==-1);
    CHECK(property("preventScreenSaver",0,1)==-1);
    CHECK(property("powerButton",1,1)==-1);
    CHECK(property("wakeUp",1,1)==-1);
    awake_mode=IN_CLOCK;
    CHECK(check_idle(0)==IDLE_HIDDEN);
    fixture->usb=1; CHECK(check_idle(1)==IDLE_USB); fixture->usb=0;
    fixture->legacy=1; CHECK(check_idle(1)==IDLE_OTHER); fixture->legacy=0;
    fixture->inhibit=1; CHECK(check_idle(1)==IDLE_OTHER); fixture->inhibit=0;
    fixture->inactive=1; CHECK(check_idle(1)==IDLE_ASLEEP);
    fixture->inactive=2; CHECK(check_idle(1)==IDLE_UNAVAILABLE);
    fixture->inactive=0;
    fixture->battery=10; CHECK(check_idle(1)==IDLE_LOW);
    fixture->battery=-1; CHECK(check_idle(1)==IDLE_UNAVAILABLE);
    fixture->battery=81;
    fixture->fail=6; CHECK(check_idle(1)==IDLE_UNAVAILABLE); fixture->fail=0;
    awake_mode=FOLLOW_SYSTEM; CHECK(check_idle(1)==IDLE_DEFAULT);
    awake_mode=ON_CHARGER; CHECK(check_idle(1)==IDLE_WAITING);
    CHECK(!fixture->pulses);
    fixture->charging=1; CHECK(check_idle(1)==IDLE_SENT);
    fixture->battery=100; fixture->charging=0; fixture->online=1;
    CHECK(check_idle(1)==IDLE_SENT && fixture->pulses==2);
    fixture->online=0; fixture->battery=81;
    awake_mode=IN_CLOCK;
    refresh_idle(5000,1); refresh_idle(64999,1);
    CHECK(fixture->pulses==3);
    refresh_idle(65000,1);
    CHECK(fixture->pulses==4 && fixture->writes==writes);
    /* A migrated marker can coexist with a still-active global inhibit. */
    fixture->legacy=0; fixture->inhibit=1;
    refresh_idle(125000,1);
    refresh_idle(185000,1);
    CHECK(idle_result==IDLE_OTHER && fixture->pulses==4 && fixture->inhibit==1);
    /* The OS clears the inhibit. Suppress renewals during a manual lock. */
    fixture->inhibit=0;
    refresh_idle(245000,1);
    CHECK(idle_result==IDLE_SENT && fixture->pulses==5);
    fixture->inactive=1;
    refresh_idle(305000,1);
    CHECK(idle_result==IDLE_ASLEEP && fixture->pulses==5);
    refresh_idle(365000,0);
    CHECK(idle_result==IDLE_HIDDEN && fixture->pulses==5);
    fixture->inactive=0;
    refresh_idle(425000,1);
    CHECK(idle_result==IDLE_SENT && fixture->pulses==6 && fixture->writes==writes);
    CHECK(fixture->inhibit==0);
    puts("lock-cycle=ok");
    /* Follow external power changes without reopening the clock. */
    awake_mode=ON_CHARGER;
    int count=fixture->pulses;
    fixture->battery=95;
    refresh_idle(485000,1); CHECK(idle_result==IDLE_WAITING && fixture->pulses==count);
    fixture->charging=1;
    refresh_idle(545000,1); CHECK(idle_result==IDLE_SENT && fixture->pulses==count+1);
    fixture->charging=0; fixture->online=1; fixture->battery=100;
    refresh_idle(605000,1); CHECK(idle_result==IDLE_SENT && fixture->pulses==count+2);
    fixture->online=0;
    refresh_idle(665000,1); CHECK(idle_result==IDLE_WAITING && fixture->pulses==count+2);
    fixture->online=-1;
    refresh_idle(725000,1); CHECK(idle_result==IDLE_UNAVAILABLE && fixture->pulses==count+2);
    fixture->online=1; fixture->usb=1;
    refresh_idle(785000,1); CHECK(idle_result==IDLE_USB && fixture->pulses==count+2);
    fixture->usb=0;
    refresh_idle(845000,1); CHECK(idle_result==IDLE_SENT && fixture->pulses==count+3);
    awake_mode=IN_CLOCK; fixture->online=0; fixture->battery=10;
    refresh_idle(905000,1); CHECK(idle_result==IDLE_LOW && fixture->pulses==count+3);
    fixture->battery=81;
    CHECK(fixture->writes==writes && !fixture->inhibit);
    puts("power-cycle=ok");
    next_idle_check=0;
    puts("idle-guard=ok");
    return 0;
}
static int check_power(void)
{
    fixture=mmap(NULL,sizeof *fixture,PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANONYMOUS,-1,0);
    CHECK(fixture!=MAP_FAILED);
    *fixture=(Fixture){.level=7,.legacy=1,.battery=81,.inhibit=1};
    CHECK(number(" 24\r\n",24)==24 && number("25",24)==-1 && number("",24)==-1);
    CHECK(number("0",24)==0 && number("7 nope",24)==-1 && number("-1",24)==-1);
    CHECK(property("preventScreenSaver",1,1)==-1 && !fixture->writes);
    request_power(READ_POWER);
    CHECK(power.before==7 && power.level==7 && power.limit==24 && power.battery==81);
    CHECK(!fixture->writes && power.legacy==1 && power.inhibit==1);
    request_power(0);
    CHECK(power.level==0 && fixture->level==0 && power.before==7);
    request_power(RESET_LIGHT);
    CHECK(power.level==7 && fixture->level==7 && power.last<0);
    request_power(11);
    fixture->level=5;
    request_power(12);
    CHECK(power.issue==POWER_EXTERNAL && power.level==5 && power.last<0);
    request_power(13);
    CHECK(power.before==5 && fixture->level==13);
    fixture->level=3;
    end_power();
    CHECK(fixture->level==3);
    fixture->fail=1; request_power(READ_POWER);
    CHECK(power.level<0 && power.issue==POWER_MISSING);
    fixture->fail=2; request_power(READ_POWER);
    CHECK(power.level<0 && power.issue==POWER_MISSING);
    fixture->fail=5; request_power(READ_POWER);
    CHECK(power.issue==POWER_MISSING && fixture->level==3);
    fixture->fail=3; request_power(READ_POWER); request_power(4);
    CHECK(power.issue==POWER_ERROR && fixture->level==3);
    fixture->fail=0; request_power(4);
    CHECK(power.last==4 && fixture->level==4);
    /* Drop just the UI end. No reset or quit message is sent. */
    close(power_fd); power_fd=-1;
    end_power();
    CHECK(fixture->level==3);
    *fixture=(Fixture){.level=7,.battery=81};
    CHECK(check_awake()==0);
    puts("light-guard=ok");
    return 0;
}
#include "gallery_checks.h"
#include "flip_checks.h"
#include "roman_checks.h"
#include "timer_checks.h"
#include "studio_checks.h"
#include "notes_checks.h"
#include "study_checks.h"
#include "wake_checks.h"
#include "focus_checks.h"
#include "goal_checks.h"
#include "weather_checks.h"
#include "travel_checks.h"
static int run(void)
{
    /* With the optional faces, study and travel suites, emulation can pass
     * six minutes on the final 613-city sweep. Test-only watchdog. */
    alarm(getenv("CLOCK_TRAVEL") ? 600:360);
    CHECK(!mapped && monotonic_ms()>=0 && last_epoch_min<0);
    if (getenv("CLOCK_FLIP_ONLY")) return check_flip();
    if (getenv("CLOCK_ROMAN_ONLY")) return check_roman();
    if (getenv("CLOCK_FACES_ONLY")) return check_face_comparison();
    CHECK(check_power()==0);
    if (getenv("CLOCK_TRAVEL_ONLY")) {
        struct tm date;
        CHECK(civil_time(1797748080,&date));
        for (int r=0;r<3;r++) CHECK(check_notes(r,date)==0);
        return check_travel();
    }
    if (getenv("CLOCK_STUDY_ONLY")) return check_study();
    CHECK(check_display_settings()==0);
    CHECK(check_countdown()==0);
    CHECK(check_wake()==0);
    CHECK(check_goal_calendar()==0);
    CHECK(check_weather_jobs()==0);
    struct tm t;
    CHECK(civil_time(1797748080,&t));
    t=(struct tm){.tm_year=126,.tm_mon=11,.tm_mday=20,.tm_yday=353,.tm_wday=0,.tm_hour=14,.tm_min=28};
    Calendar dec=calendar_for(&t);
    CHECK(wcsstr(dec.lunar,L"冬月十二") && !wcsstr(dec.lunar,L"大雪"));
    struct tm solstice=t;
    solstice.tm_mday=22; solstice.tm_yday=355; solstice.tm_wday=2;
    Calendar winter=calendar_for(&solstice);
    CHECK(wcsstr(winter.lunar,L"冬月十四   ·   冬至") && !wcscmp(winter.week,L"星期二"));
    solstice.tm_mday++; solstice.tm_yday++; solstice.tm_wday++;
    winter=calendar_for(&solstice);
    CHECK(!wcscmp(winter.lunar,L"丙午马年  冬月十五") && !wcscmp(winter.week,L"星期三"));
    CHECK(!wcscmp(winter.date,L"2026年12月23日"));
    CHECK(dec.rise>0 && dec.rise<dec.set && dec.set<1440);
    struct tm eve;
    CHECK(civil_time(1738166399,&eve));
    struct tm midnight;
    CHECK(civil_time(1738166400,&midnight));
    CHECK(eve.tm_hour==23 && eve.tm_min==59 && midnight.tm_hour==0);
    struct tm festival={.tm_year=126,.tm_mon=1,.tm_mday=17,.tm_yday=47};
    Calendar c=calendar_for(&festival);
    CHECK(wcsstr(c.lunar,L"正月初一") && wcsstr(c.lunar,L"春节"));
    --festival.tm_mday; --festival.tm_yday;
    c=calendar_for(&festival);
    CHECK(wcsstr(c.lunar,L"除夕"));
    FILE *audit=getenv("CLOCK_AUDIT")?fopen("build/calendar.tsv","w"):NULL;
    CHECK(!getenv("CLOCK_AUDIT") || audit);
    int day_count=0;
    for (int y=2023;y<=2051;y++) {
        for (int day=0;day<365+leap(y);day++) {
            struct tm time;
            CHECK(civil_time(1672531200LL+day_count*86400LL,&time));
            Calendar cal=calendar_for(&time);
            CHECK(time.tm_year+1900==y && time.tm_yday==day && cal.rise>180 && cal.set<1300 && cal.rise<cal.set);
            for (const wchar_t *s=cal.lunar;*s;s++) CHECK(*s==L' ' || label_glyph(*s));
            if (audit) CHECK(fprintf(audit,"%ls\t%ls\t%ls\t%d\t%d\n",
                                     cal.date,cal.week,cal.lunar,cal.rise,cal.set)>0);
            day_count++;
        }
    }
    if (audit) CHECK(!fclose(audit));
    printf("calendar=%d\n",day_count);
    for (int r=0;r<3;r++) {
        choice=(Settings){.rotation=r,.icons=1}; panel.rotation=(Rotation)r;
        menu=0; need_paint=force_all=1; t.tm_min=28;
        CHECK(render_test(&solstice,r==0?"dec23-portrait":r==1?"dec23":"dec23-reverse"));
        CHECK(render_test(&t,r==0?"portrait":r==1?"landscape":"reverse"));
        t.tm_min=29; CHECK(render_test(&t,NULL));
        printf("minute-region=%dx%d\n",dw,dh);
        CHECK(dw>0 && dh>0 && dw*dh < panel.w*panel.h/4);
        CHECK(render_test(&eve,NULL)); CHECK(render_test(&midnight,NULL));
        t.tm_min=28;
        CHECK(render_test(&t,NULL));
        Point sz=logical_size(panel);
        CHECK(inject((Point){sz.x/2,sz.y*42/100},90)==0 && menu==GALLERY);
        CHECK(render_test(&t,r==0?"gallery-portrait":r==1?"gallery":NULL));
        CHECK(tap(card_box(sz,HANDS))==0 && choice.face==HANDS && !menu);
        CHECK(render_test(&t,r==0?"analog-portrait":r==1?"analog":NULL));
        CHECK(inject((Point){sz.x*76/100,sz.y*(r==0?72:41)/100},70)==0 && menu);
        CHECK(render_test(&t,NULL));
        CHECK(!save_error);
        Box page=item_box(sz,POWER_PAGE,0);
        CHECK(inject((Point){page.x+45,page.y+30},65)==0 && menu==2);
        CHECK(render_test(&t,r==0?"power-portrait":r==1?"power":NULL));
        CHECK(power.level==7 && !fixture->writes);
        for (int k=1;k<=3;k++) {
            int opt=k%3;
            Box mode=idle_box(sz,opt);
            int before=fixture->pulses;
            CHECK(inject((Point){mode.x+mode.w/2,mode.y+mode.h/2},75)==0 && menu==2);
            CHECK((int)awake_mode==2-opt && !awake_unsaved);
            CHECK(fixture->pulses==before+(opt==0));
            KeepAwake restored=FOLLOW_SYSTEM;
            CHECK(load_idle(&restored)==1 && restored==awake_mode);
            CHECK(render_test(&t,r==1?(opt==1?"on-charge":opt==2?"system":"on-clock"):NULL));
        }
        for (int i=BRIGHTER;i>=DARKER;i--) {
            Box b=light_box(sz,i);
            CHECK(inject((Point){b.x+b.w/2,b.y+b.h/2},65)==0 && power.level==(i==BRIGHTER?8:7));
            CHECK(render_test(&t,NULL));
        }
        Box track=light_box(sz,GAUGE);
        CHECK(inject((Point){track.x+track.w/2,track.y+55},50)==0 && power.level==12);
        CHECK(render_test(&t,r==1?"power-adjusted":NULL));
        Box reset=light_box(sz,ORIGINAL), retry=light_box(sz,RECHECK);
        CHECK(inject((Point){reset.x+40,reset.y+50},75)==0 && fixture->level==7);
        CHECK(render_test(&t,NULL));
        fixture->fail=1;
        CHECK(inject((Point){retry.x+40,retry.y+50},75)==0 && power.issue==POWER_MISSING);
        CHECK(render_test(&t,r==1?"power-unavailable":NULL));
        int writes=fixture->writes;
        CHECK(inject((Point){track.x+track.w/2,track.y+55},50)==0 && fixture->writes==writes);
        fixture->fail=0;
        CHECK(inject((Point){retry.x+40,retry.y+50},75)==0 && power.level==7);
        CHECK(render_test(&t,NULL));
        CHECK(inject((Point){track.x+track.w/2,track.y+55},50)==0 && power.level==12);
        CHECK(render_test(&t,NULL));
        end_power();
        CHECK(fixture->level==7);
        fixture->writes=0;
        Box back=light_box(sz,BACK);
        CHECK(inject((Point){back.x+35,back.y+45},80)==0 && menu==1);
        CHECK(render_test(&t,NULL));
        CHECK(tap(card_box(sz,CALENDAR))==0 && !menu);
        CHECK(render_test(&t,NULL));
        CHECK(tap_menu(sz,&t)==0);
        CHECK(tap(item_box(sz,SHOW_DISPLAY,0))==0 && menu==DISPLAY_PREFS);
        CHECK(render_test(&t,r==0?"settings-portrait":r==1?"settings":NULL));
        for (int font=0;font<FONT_COUNT;font++) {
            Box b=item_box(sz,FONT,font);
            CHECK(inject((Point){b.x+b.w/2,b.y+b.h/2},60)==0 && choice.font==font && choice.face==CALENDAR);
            CHECK(render_test(&t,NULL));
            b=item_box(sz,DONE,0);
            CHECK(tap(b)==0 && menu==GALLERY && render_test(&t,NULL));
            CHECK(tap(b)==0 && !menu);
            const char *screens[]={"font10","font9","font8","font-roman"};
            CHECK(render_test(&t,r==1?screens[font]:NULL));
            CHECK(tap_menu(sz,&t)==0 && tap(item_box(sz,SHOW_DISPLAY,0))==0);
            CHECK(render_test(&t,NULL));
        }
        Box box=item_box(sz,INFO,1);
        CHECK(inject((Point){box.x+55,box.y+48},50)==0 && choice.lite);
        CHECK(render_test(&t,NULL));
        box=item_box(sz,DONE,0);
        CHECK(tap(box)==0 && menu==GALLERY && render_test(&t,NULL));
        CHECK(inject((Point){box.x+55,box.y+48},50)==0 && !menu);
        CHECK(render_test(&t,r==1?"lite":NULL));
        CHECK(inject((Point){sz.x/2,sz.y*82/100},50)==0 && menu);
        CHECK(render_test(&t,NULL));
        box=item_box(sz,CLOSE,0);
        CHECK(inject((Point){box.x+40,box.y+40},60)==1);
        CHECK(tap(item_box(sz,SHOW_DISPLAY,0))==0 && render_test(&t,NULL));
        box=item_box(sz,ORIENT,r);
        CHECK(inject((Point){box.x+35,box.y+35},60)==0 && (int)panel.rotation==(r+1)%3);
        CHECK(render_test(&t,NULL));
        Settings restored={0};
        CHECK(load_settings(&restored)==1 && restored.rotation==choice.rotation &&
              restored.face==0 && restored.font==FONT_ROMAN && restored.lite==1);
        CHECK(inject((Point){200,200},2100)==1);
        CHECK(check_gallery(r,t)==0);
        CHECK(check_timer_ui(r,t)==0);
        CHECK(check_focus(r,t)==0);
        CHECK(check_goal_ui(r,t)==0);
        CHECK(check_studio(r,t)==0);
        CHECK(check_notes(r,t)==0);
        CHECK(check_weather_ui(r,t)==0);
    }
    CHECK(render_collection(t)==0);
    CHECK(check_roman()==0);
    CHECK(check_flip()==0);
    if (getenv("CLOCK_FACES")) CHECK(check_face_comparison()==0);
    if (getenv("CLOCK_STUDY")) CHECK(check_study()==0);
    if (getenv("CLOCK_TRAVEL")) CHECK(check_travel()==0);
    puts("daily=ok");
    return 0;
}
