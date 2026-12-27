/* One ordinary X11 application window on the local display.
 * The desktop remains running. No input grab and no direct framebuffer access. */
#include <stdio.h>
#include <time.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <locale.h>
#include <unistd.h>
#include <sys/file.h>
#include "static_pixels.h"
static Graphics g;
static long long monotonic_ms(void);
#include "static_draw.h"

enum { DURATION_MS = 90000 };
static Display panel={1072,1448,PORTRAIT};
static const char *names[]={"portrait","cw90","cw270"};
static plutovg_surface_t *surface;
static int rendered, last_min=-1, mapped, need_paint=1, need_copy;
static int dx,dy,dw,dh;
#ifdef CLOCK_DAILY
#include "timer_wake.h"
static unsigned char *previous;
static int force_all=1;
static time_t last_epoch_min=-1;
static unsigned minute_updates;
static unsigned flip_starts,flip_frames;

/* Start only at a live minute boundary. Never replay skipped minutes after
 * sleep or a clock correction. Input and timer redraws take precedence. */
static void flip_tick(long long now,time_t wall,const struct tm *t)
{
    int eligible=choice.face==FLAPS && !menu && mapped && rendered && !covered &&
        !wake.sleeping && !need_paint && !force_all && !need_copy && !pressed &&
        idle_result!=IDLE_LOW && idle_result!=IDLE_ASLEEP && idle_result!=IDLE_USB &&
        dark_frame==night_at(t->tm_hour);
    if (flip.phase) {
        if (!eligible || wall/60!=last_epoch_min || now>flip.due+FLIP_HOLD_MS) {
            flip.phase=FLAT;
        } else if (now<flip.due) return;
        else flip.phase=flip.phase==FOLD_UPPER?UNFOLD_LOWER:FLAT;
        need_paint=1;
    } else if (eligible && last_epoch_min>=0 && wall/60==last_epoch_min+1 && t->tm_sec<2 &&
               local_offset(wall)==local_offset(wall-60)) {
        flip.old_min=(t->tm_min+59)%60;
        flip.old_hour=shown_hour(t->tm_min?t->tm_hour:(t->tm_hour+23)%24);
        flip.phase=FOLD_UPPER;
        ++flip_starts;
    }
}

/* Never infer bounds from a font. Compare the actual new and old physical frames. */
static void damage(void)
{
    int left=panel.w,top=panel.h,right=-1,bottom=-1;
    int stride=plutovg_surface_get_stride(surface);
    const unsigned char *data=plutovg_surface_get_data(surface);
    if (!previous) previous=calloc((size_t)panel.w,panel.h);
    if (!previous) force_all=1;
    for (int y=0;previous && y<panel.h;y++) {
        unsigned char *prior=previous+y*panel.w;
        const unsigned char *current=data+y*stride;
        for (int x=0;x<panel.w;x++) {
            unsigned char gray=current[x*4];
            if (prior[x]==gray) continue;
            prior[x]=gray;
            if (x<left) left=x;
            if (x>right) right=x;
            if (y<top) top=y;
            bottom=y;
        }
    }
    if (force_all || need_copy || !rendered) {
        dx=dy=0; dw=panel.w; dh=panel.h;
    } else {
        dx=left; dy=top; dw=right-left+1; dh=bottom-top+1;
    }
    force_all=0;
}
#endif

static long long monotonic_ms(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC,&t)) return -1;
    return t.tv_sec*1000LL + t.tv_nsec/1000000;
}

static int checked(xcb_void_cookie_t cookie, const char *op)
{
    xcb_generic_error_t *err=xcb_request_check(g.conn,cookie);
    if (err) {
        printf("error=%s-%d\n",op,err->error_code);
        free(err);
        return 0;
    }
    return !xcb_connection_has_error(g.conn);
}

static xcb_atom_t atom(const char *key)
{
    xcb_intern_atom_cookie_t ck=xcb_intern_atom(g.conn,0,strlen(key),key);
    xcb_intern_atom_reply_t *reply=xcb_intern_atom_reply(g.conn,ck,NULL);
    if (!reply) return XCB_NONE;
    xcb_atom_t result=reply->atom;
    free(reply);
    return result;
}

static void prop(xcb_atom_t key, xcb_atom_t type, int fmt, int length, const void *bytes)
{
    if (key && type)
        xcb_change_property(g.conn,XCB_PROP_MODE_REPLACE,g.win,key,type,fmt,length,bytes);
}

static int create_ui(void)
{
    int screen=0;
    g.conn=xcb_connect("unix/:0",&screen);
    int error=xcb_connection_has_error(g.conn);
    if (error) { printf("display=error-%d\n",error); return 0; }
    xcb_screen_iterator_t it=xcb_setup_roots_iterator(xcb_get_setup(g.conn));
    for (int i=0;it.rem && i<screen;i++) xcb_screen_next(&it);
    if (!it.rem) return 0;
    g.screen=it.data;
#ifndef CLOCK_HOST_TEST
    panel.w=g.screen->width_in_pixels; panel.h=g.screen->height_in_pixels;
    if (!((panel.w==1072 && panel.h==1448) || (panel.w==1448 && panel.h==1072))) {
        printf("unexpected-screen=%dx%d\n",panel.w,panel.h);
        return 0;
    }
#endif
    printf("display=%dx%d\n",panel.w,panel.h);
    if (!pixel_format(&g)) { puts("pixel=unsupported"); return 0; }
    g.win=xcb_generate_id(g.conn);
    uint32_t attr[]={g.screen->white_pixel,XCB_EVENT_MASK_EXPOSURE |
        XCB_EVENT_MASK_VISIBILITY_CHANGE |
        XCB_EVENT_MASK_STRUCTURE_NOTIFY | XCB_EVENT_MASK_BUTTON_PRESS | XCB_EVENT_MASK_BUTTON_RELEASE};
    if (!checked(xcb_create_window_checked(g.conn,g.screen->root_depth,g.win,g.screen->root,
              0,0,panel.w,panel.h,0,XCB_WINDOW_CLASS_INPUT_OUTPUT,g.screen->root_visual,
              XCB_CW_BACK_PIXEL|XCB_CW_EVENT_MASK,attr),"window")) return 0;
    const char title[]="L:A_N:application_PC:N_ID:org.deskclock.preview";
    const char klass[]="deskclock\0DeskClock";
    prop(XCB_ATOM_WM_NAME,XCB_ATOM_STRING,8,sizeof title-1,title);
    prop(XCB_ATOM_WM_CLASS,XCB_ATOM_STRING,8,sizeof klass,klass);
    prop(atom("_NET_WM_NAME"),atom("UTF8_STRING"),8,sizeof title-1,title);
    g.wm_delete=atom("WM_DELETE_WINDOW");
    g.wm_protocols=atom("WM_PROTOCOLS");
    prop(g.wm_protocols,XCB_ATOM_ATOM,32,1,&g.wm_delete);
    xcb_atom_t fullscreen=atom("_NET_WM_STATE_FULLSCREEN");
    prop(atom("_NET_WM_STATE"),XCB_ATOM_ATOM,32,1,&fullscreen);
    uint32_t hints[5]={2,0,0,0,0};
    xcb_atom_t motif=atom("_MOTIF_WM_HINTS");
    prop(motif,motif,32,5,hints);
    g.gc=xcb_generate_id(g.conn);
    uint32_t no_exposures=0;
    if (!checked(xcb_create_gc_checked(g.conn,g.gc,g.win,XCB_GC_GRAPHICS_EXPOSURES,&no_exposures),"gc"))
        return 0;
    g.buffer=xcb_generate_id(g.conn);
    if (!checked(xcb_create_pixmap_checked(g.conn,g.screen->root_depth,g.buffer,g.win,
                                           panel.w,panel.h),"pixmap")) return 0;
    surface=plutovg_surface_create(panel.w,panel.h);
    if (!surface) return 0;
    puts("window=created");
    return 1;
}

static int draw(struct tm *t)
{
    Obj c=plutovg_canvas_create(surface);
    if (!c) return 0;
    frame(c,panel,t);
    plutovg_canvas_destroy(c);
#ifdef CLOCK_DAILY
    damage();
    if (dw<=0 || dh<=0) { need_paint=0; last_min=t->tm_min; return 1; }
#else
    dx=dy=0; dw=panel.w; dh=panel.h;
#endif
    if (!upload(&g,plutovg_surface_get_data(surface),plutovg_surface_get_stride(surface),
                dx,dy,dw,dh)) return 0;
    last_min=t->tm_min;
    need_paint=0;
    need_copy=1;
#ifdef CLOCK_DAILY
    if (!rendered)
#endif
        printf("draw=%s size=%dx%d\n",names[panel.rotation],panel.w,panel.h);
    return 1;
}

static int copy_area(void)
{
    if (!checked(xcb_copy_area_checked(g.conn,g.buffer,g.win,g.gc,dx,dy,dx,dy,dw,dh),
                 "present")) return 0;
    need_copy=0;
#ifdef CLOCK_DAILY
    if (flip.phase) {
        /* Give both leaves a full dwell after submission, even on a slow CPU. */
        flip.due=monotonic_ms()+FLIP_HOLD_MS;
        ++flip_frames;
    }
#endif
    if (!rendered) puts("present=ok");
    rendered=1;
    return 1;
}

/* 1 for an explicit user/system close, 0 to continue, -1 on a server error. */
static int handle(xcb_generic_event_t *event)
{
    switch (event->response_type & 127) {
    case 0: {
        xcb_generic_error_t *err=(xcb_generic_error_t *)event;
        printf("x-error=%d request=%d\n",err->error_code,err->major_code);
        return -1;
    }
    case XCB_CONFIGURE_NOTIFY: {
        xcb_configure_notify_event_t *e=(void *)event;
        printf("window=%ux%u origin=%d,%d\n",e->width,e->height,e->x,e->y);
        break;
    }
    case XCB_MAP_NOTIFY: mapped=1; need_copy=1; puts("window=mapped"); break;
    case XCB_UNMAP_NOTIFY: if (mapped) { puts("exit=unmap"); return 1; } break;
    case XCB_EXPOSE:
        if (!((xcb_expose_event_t *)event)->count) {
            need_copy=1; dx=dy=0; dw=panel.w; dh=panel.h;
        }
        break;
#ifdef CLOCK_DAILY
    case XCB_VISIBILITY_NOTIFY: {
        int hidden=((xcb_visibility_notify_event_t *)event)->state==XCB_VISIBILITY_FULLY_OBSCURED;
        if (covered!=hidden) {
            covered=hidden;
            next_idle_check=0;
            if (!hidden) {
                need_paint=force_all=1;
                wake.armed=wake.attempted=wake.sleeping=0;
                if (countdown.state==TIMER_RUNNING) timer_report_clock();
            }
        }
        break;
    }
    case XCB_BUTTON_PRESS:
        pressed=1; pressed_at=((xcb_button_press_event_t *)event)->time; break;
#endif
    case XCB_BUTTON_RELEASE: {
        xcb_button_release_event_t *b=(void *)event;
        Point p, sz=logical_size(panel);
        if (!rendered || need_paint || !to_logical(panel,(Point){b->event_x,b->event_y},&p)) break;
#ifdef CLOCK_DAILY
        if (!pressed && countdown.state==TIMER_FINISHED) break;
        unsigned held=pressed ? b->time-pressed_at:0;
        pressed=0;
        int action=daily_input(sz,p,monotonic_ms(),held);
        if (action==EXIT_NOW) { puts("exit=close"); return 1; }
        if (action==REDRAW) {
            panel.rotation=(Rotation)active_rotation();
            need_paint=force_all=1;
            static const char *fonts[FONT_COUNT]={"10","9","8","roman"};
            printf("view=%s rotation=%s font=%s info=%s saved=%d\n",
                    view_name(),
                    names[panel.rotation],fonts[choice.font],choice.lite?"lite":"full",!save_error);
        }
#else
        if (hit(control(sz,1),p)) { puts("exit=close"); return 1; }
        if (hit(control(sz,0),p)) {
            panel.rotation=(Rotation)((panel.rotation+1)%3);
            need_paint=1;
        }
#endif
        break;
    }
    case XCB_DESTROY_NOTIFY: puts("exit=destroy"); return 1;
    case XCB_CLIENT_MESSAGE: {
        xcb_client_message_event_t *e=(void *)event;
        if (e->type==g.wm_protocols && e->data.data32[0]==g.wm_delete) {
            puts("exit=system"); return 1;
        }
        break;
    }
    }
    return 0;
}

#if defined(CLOCK_HOST_TEST) && defined(CLOCK_DAILY)
#include "../tests/daily_x11.h"
#elif defined(CLOCK_HOST_TEST)
#include "../tests/static_x11.h"
#endif
#if !defined(CLOCK_HOST_TEST) || defined(CLOCK_DAILY)
static int run_loop(void)
{
    long long start=monotonic_ms();
    if (start<0) return 6;
#ifdef CLOCK_DAILY
    struct pollfd input[5+SHARE_PEERS]={{xcb_get_file_descriptor(g.conn),POLLIN,0},{-1,POLLIN,0},{-1,POLLIN,0}};
#else
    struct pollfd input[]={{xcb_get_file_descriptor(g.conn),POLLIN,0}};
#endif
    int requested=0;
#ifdef CLOCK_HOST_TEST
    /* Exercise the actual minute timer while keeping our test window unmapped. */
    fixture=mmap(NULL,sizeof *fixture,PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANONYMOUS,-1,0);
    CHECK(fixture!=MAP_FAILED);
    *fixture=(Fixture){.level=9,.battery=81,.wireless=1,.wifi=1,.weather_status=WX_TIMEOUT};
    choice.face=CALENDAR;
    choice.lite=0;
    wx=(WeatherState){.enabled=1,.fd=-1};
    awake_mode=IN_CLOCK;
    requested=mapped=menu=1;
    /* Leave time for a 15 s stalled fetch and at least one live flip. */
    int test_flip=getenv("CLOCK_FLIP_SOAK")!=NULL;
    dismiss_at=start+(test_flip?15000:45000);
    timer_change(timer_start(timer_ready(2),timer_now()));
    long long alerted=0;
#endif
    for (;;) {
        long long now=monotonic_ms();
        if (now<0) return 6;
#ifdef CLOCK_DAILY
        alarm(65); /* Hang guard only. Normal event-loop sleeps are at most 15 seconds. */
#ifdef CLOCK_HOST_TEST
        if (alerted && now-alerted>=46000) {
            CHECK(rendered && menu==TIMER_PAGE && countdown.state==TIMER_FINISHED);
            CHECK(!wx.pid && wx.status==WX_TIMEOUT && fixture->weather_calls==1);
            if (test_flip) CHECK(flip_starts && flip_frames>=2 && !flip.phase);
            puts("weather-timeout-during-timer=ok");
            CHECK(!timer_error && !fixture->writes && !unlink(TIMER_FILE));
            printf("soak=ok elapsed_ms=%lld\n",now-start);
            return 0;
        }
        CHECK(now-start<200000);
        if (test_flip && choice.face==CALENDAR && !wx.pid && wx.status==WX_TIMEOUT) {
            choice.face=FLAPS;
            choice.font=FONT_ROMAN;
            need_paint=force_all=1;
            printf("flip-soak-start=%lld font=roman\n",now-start);
        }
#endif
#else
        if (now-start>=DURATION_MS) { puts("exit=timeout"); return rendered ? 0:7; }
#endif
        if (!mapped && now-start>=12000) { puts("exit=map-timeout"); return 7; }
        xcb_generic_event_t *event;
        while ((event=xcb_poll_for_event(g.conn))!=NULL) {
            int action=handle(event);
            free(event);
            if (action) return action>0 && rendered ? 0:8;
        }
        if (xcb_connection_has_error(g.conn)) return 8;
        time_t wall=time(NULL);
        struct tm t;
#ifdef CLOCK_DAILY
        if (menu && !phone.mode && !timer_stays_open() && now>=dismiss_at) {
            timer_prompt=0;
            menu=0; need_paint=force_all=1;
            puts("settings=auto-close");
        }
        wake_service(now);
        if (mapped && rendered && now>=next_idle_check) {
            int old=idle_result;
            refresh_idle(now,!covered);
            if (menu==POWER && idle_result!=old) need_paint=1;
            wall=time(NULL);
        }
        if (!civil_time(wall,&t)) {
            weather_stop();
            wx=(WeatherState){.fd=-1};
            active_place=0;
            place_error=1;
            if (!civil_time(wall,&t)) return 9;
        }
#ifdef CLOCK_HOST_TEST
        int before_tick=menu;
#endif
        if (timer_tick()) {
            panel.rotation=(Rotation)active_rotation();
            wake_sync();
#ifdef CLOCK_HOST_TEST
            alerted=monotonic_ms();
            CHECK(!before_tick && minute_updates>0 && resets>=2 && !timer_error);
            CHECK(alerted-start>=119990 && alerted-start<125000);
            printf("timer-soak=ok elapsed_ms=%lld\n",alerted-start);
#endif
            need_paint=force_all=1;
            pressed=0;
        } else if (!covered && menu==TIMER_PAGE && countdown.state==TIMER_RUNNING &&
                   !timer_prompt && timer_shown!=timer_display_minutes(timer_now())) {
            need_paint=1;
        }
        if (dark_frame!=night_at(t.tm_hour)) need_paint=force_all=1;
        if (!covered && goal_changed()) need_paint=1;
        if (news_service(now,menu==STUDY && study.view==S_NEWS && mapped && !covered && !wake.sleeping))
            need_paint=force_all=1;
        if (phone.mode && phone_service(mapped && !covered && !wake.sleeping)) need_paint=force_all=1;
        if (notes_mode && !covered && notes_rollover()) need_paint=1;
        unsigned previous_place=active_place;
        if (weather_service(now,wall,mapped && rendered && !covered && !wake.sleeping)) need_paint=1;
        if (previous_place!=active_place) {
            if (!civil_time(wall,&t)) return 9;
            force_all=need_paint=1;
        }
        flip_tick(now,wall,&t);
        if (need_paint || ((!menu || (menu==STUDY && study.view==S_HOME && !covered) ||
                            (menu==PLACE_PREVIEW && !covered)) && last_epoch_min!=wall/60)) {
            if (!need_paint && last_epoch_min>=0) ++minute_updates;
            if (!flip.phase && (last_epoch_min<0 || local_day(last_epoch_min*60)!=local_day(wall) ||
                (!menu && t.tm_min==0))) force_all=1;
            last_epoch_min=wall/60;
#else
        if (!localtime_r(&wall,&t)) return 9;
        if (need_paint || last_min!=t.tm_min) {
#endif
            if (!draw(&t)) return 10;
        }
        if (!requested) {
            if (!checked(xcb_map_window_checked(g.conn,g.win),"map")) return 11;
            requested=1;
            continue;
        }
        if (mapped && need_copy) {
            if (!copy_area()) return 12;
            continue;
        }
#ifdef CLOCK_DAILY
        struct timespec rt;
        if (clock_gettime(CLOCK_REALTIME,&rt)) return 9;
        int delay=(int)((60-rt.tv_sec%60)*1000-rt.tv_nsec/1000000);
        if (!menu && rt.tv_sec/60!=last_epoch_min) delay=1;
        if (delay>15000) delay=15000;
        if (flip.phase && flip.due-now<delay) delay=(int)(flip.due-now);
        if (menu && !phone.mode && !timer_stays_open() && dismiss_at-now<delay) delay=(int)(dismiss_at-now);
        if (!covered && countdown.state==TIMER_RUNNING) {
            int show=menu==TIMER_PAGE && !timer_prompt;
            delay=timer_wait(timer_now(),show,delay);
        }
        input[1].fd=wake.fd;
        input[2].fd=wx.fd;
        input[3].fd=news.fd;
        if (news.fd>=0 && news.deadline-now<delay) delay=(int)(news.deadline-now);
        share_poll(input+4);
        if (share.server>=0 && delay>1000) delay=1000;
        if (wx.fd>=0 && wx.deadline-now<delay) delay=(int)(wx.deadline-now);
        delay=wake_delay(monotonic_ms(),delay);
        if (!covered && menu==GOAL_VIEW && goal_seconds_until) {
            int second=1000-(int)(rt.tv_nsec/1000000);
            if (second<delay) delay=second;
            if (goal_changed()) delay=1;
        }
        if (!mapped && delay>1000) delay=1000;
        if (delay<1) delay=1;
#else
        int delay=(int)(DURATION_MS-(now-start));
        if (delay>1000) delay=1000;
#endif
        if (poll(input,sizeof input/sizeof input[0],delay)<0 && errno!=EINTR) return 13;
    }
}
#endif

int main(int argc,char **argv)
{
#ifdef CLOCK_DAILY
    const char marker[]="native=daily-v38\n";
#else
    (void)argc; (void)argv;
    const char marker[]="native=static-v2\n";
#endif
    if (write(STDOUT_FILENO,marker,sizeof marker-1)<0) return 1;
    setvbuf(stdout,NULL,_IONBF,0);
    signal(SIGALRM,SIG_DFL);
    signal(SIGPIPE,SIG_IGN);
    alarm(105);
#ifdef CLOCK_DAILY
    signal(SIGCHLD,SIG_DFL);
#ifndef CLOCK_HOST_TEST
    /* The library items must never compete for a timer or a power lease.
       A kernel lock disappears on exit, even when the process is killed. */
    int owner=open("/proc/self/exe",O_RDONLY|O_CLOEXEC);
    if (owner<0 || flock(owner,LOCK_EX|LOCK_NB)!=0) {
        puts("entry=busy-or-unavailable");
        if (owner>=0) close(owner);
        return 16;
    }
#endif
    if (!setlocale(LC_CTYPE,"C.UTF-8")) { puts("locale=unavailable"); return 14; }
    save_error=load_settings(&choice)<0;
    place_load(time(NULL));
    panel.rotation=(Rotation)active_rotation();
    if (load_idle(&awake_mode)<0) { awake_unsaved=1; awake_mode=FOLLOW_SYSTEM; }
    printf("awake-start=%d valid=%d\n",awake_mode,!awake_unsaved);
    timer_report_clock();
    if (argc==2 && !strcmp(argv[1],"--timer")) menu=TIMER_PAGE;
    else if (argc==2 && !strcmp(argv[1],"--notes")) notes_mode=1;
    else if (argc==2 && !strcmp(argv[1],"--study")) menu=STUDY;
    else if (argc!=1) return 15;
    printf("entry=%s\n",menu==STUDY?"study":notes_mode?"notes":menu==TIMER_PAGE?"timer":"clock");
    if (menu==STUDY) {
        awake_mode=FOLLOW_SYSTEM;
        study_open();
        panel.rotation=(Rotation)active_rotation();
    } else if (notes_mode) {
        awake_mode=FOLLOW_SYSTEM;
        notes_prefs_load();
        panel.rotation=(Rotation)active_rotation();
        book_today=notes_day();
        open_day(book_today);
    } else {
        timer_load();
        timer_rotation=timer_rotation_read();
        rotation_error=timer_rotation==-2;
        if (argc==2) timer_entry();
        panel.rotation=(Rotation)active_rotation();
        geo_enabled=geo_read()==1;
        weather_load(time(NULL));
    }
#endif
    int rc=2;
    if (create_ui()) {
#if defined(CLOCK_HOST_TEST) && defined(CLOCK_DAILY)
        rc=getenv("CLOCK_SOAK") ? run_loop():run();
#elif defined(CLOCK_HOST_TEST)
        rc=run();
#else
        rc=run_loop();
#endif
    }
#ifdef CLOCK_DAILY
    printf("minute-updates=%u\n",minute_updates);
    printf("flip-starts=%u intermediate-frames=%u\n",flip_starts,flip_frames);
    printf("awake-stop=%d renewals=%u\n",awake_mode,resets);
    share_stop();
    weather_stop();
    wake_disconnect();
    end_power();
    timer_exit();
    if (menu==STUDY) {
        study_close();
        if (!rc && study_launch && study_launch!=S_GUIDE) rc=study_launch;
    }
    free(previous);
#endif
    if (surface) plutovg_surface_destroy(surface);
    if (g.conn) xcb_disconnect(g.conn);
#if defined(CLOCK_DAILY) && !defined(CLOCK_HOST_TEST)
    if (menu==STUDY && !rc && study_launch==S_GUIDE) {
        puts("guide=window-closed");
        guide_after_close(owner);
    }
#endif
    printf("end=%d presented=%d\n",rc,rendered);
    return rc;
}
