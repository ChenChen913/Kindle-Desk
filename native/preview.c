/* Timed PW3 proof of display. This window never changes global orientation or power. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <signal.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include "clock.h"
#include "preview_api.h"
#include "preview_draw.h"

enum { BUTTON_PRESS_MASK = 1 << 8, BUTTON_RELEASE_MASK = 1 << 9 };
static Obj window;
static Display display;
static int shown, failed, last_minute = -1;
static const char *reason = "system";
static const char *orientation[] = {"portrait","cw90","cw270"};

static struct tm local_clock(void)
{
    struct tm t = {0};
#ifdef OFFSCREEN_TEST
    t.tm_year=126; t.tm_mon=11; t.tm_mday=20; t.tm_wday=0;
    t.tm_hour=10; t.tm_min=28 + (getenv("CLOCK_TEST_TIMEOUT") && last_minute >= 0);
#else
    time_t now = time(NULL);
    if (!localtime_r(&now,&t)) {
        puts("time=unavailable");
        failed=1;
    }
#endif
    return t;
}

static void finish(const char *why)
{
    reason=why;
    if (gtk_main_level()) gtk_main_quit();
}

static void on_destroy(Obj widget, Obj data)
{
    (void)widget; (void)data;
    window=NULL;
    if (gtk_main_level()) gtk_main_quit();
}

static int paint(Obj widget, Obj event, Obj data)
{
    (void)event; (void)data;
    Obj surface=gtk_widget_get_window(widget);
    if (!surface) return 0;
    int x=0,y=0;
    gdk_drawable_get_size(surface,&display.w,&display.h);
    if (display.w < 100 || display.h < 100) return 0;
    gdk_window_get_origin(surface,&x,&y);
    Obj c=gdk_cairo_create(surface);
    if (!c) { failed=1; finish("no-canvas"); return 1; }
    struct tm t=local_clock();
    frame(c,display,&t);
    int error=cairo_status(c);
    cairo_destroy(c);
    if (error || failed) { failed=1; finish("draw-failed"); return 1; }
    if (shown && last_minute != t.tm_min) puts("minute=changed");
    if (!shown || last_minute != t.tm_min) {
        printf("draw=%s size=%dx%d origin=%d,%d\n",
               orientation[display.rotation],display.w,display.h,x,y);
    }
    last_minute=t.tm_min;
    shown=1;
    return 1;
}

static void tap(Point panel)
{
    Point p, sz=logical_size(display);
    if (!shown || !to_logical(display,panel,&p)) return;
    if (hit(control(sz,1),p)) {
        finish("close");
    } else if (hit(control(sz,0),p)) {
        display.rotation = (Rotation)((display.rotation+1)%3);
        shown=0;
        gtk_widget_queue_draw(window);
    }
}

static int release(Obj widget, Obj event, Obj data)
{
    (void)widget; (void)data;
    double x,y;
    if (gdk_event_get_coords(event,&x,&y))
        tap((Point){(int)x,(int)y});
    return 1;
}

static int deadline(Obj data)
{
    (void)data;
    finish("timeout");
    return 0;
}

static int tick(Obj data)
{
    (void)data;
    struct tm t=local_clock();
    if (failed) { finish("clock-error"); return 0; }
    if (window && shown && t.tm_min != last_minute) gtk_widget_queue_draw(window);
    return 1;
}

#ifdef OFFSCREEN_TEST
#include "../tests/preview_offscreen.h"
#endif

int main(int argc,char **argv)
{
    setvbuf(stdout,NULL,_IONBF,0);
    puts("native=start");
    signal(SIGALRM,SIG_DFL);
    alarm(105);
    if (!load_ui()) return 2;
    if (!gtk_init_check(&argc,&argv)) { puts("display=unavailable"); return 3; }
#ifdef OFFSCREEN_TEST
    int width=1072,height=1448;
    window=gtk_offscreen_window_new();
#else
    int width=gdk_screen_width(), height=gdk_screen_height();
    window=gtk_window_new(0);
#endif
    if (!window || width<=0 || height<=0) { puts("window=unavailable"); return 4; }
    printf("display=%dx%d\n",width,height);
    display=(Display){width,height,PORTRAIT};
    gtk_window_set_title(window,"L:A_N:application_PC:N_ID:org.deskclock.preview");
    gtk_window_set_decorated(window,0);
    gtk_window_set_default_size(window,width,height);
    gtk_widget_set_app_paintable(window,1);
    gtk_widget_add_events(window,BUTTON_PRESS_MASK | BUTTON_RELEASE_MASK);
    g_signal_connect_data(window,"destroy",(Callback)on_destroy,NULL,NULL,0);
    g_signal_connect_data(window,"expose-event",(Callback)paint,NULL,NULL,0);
    g_signal_connect_data(window,"button-release-event",(Callback)release,NULL,NULL,0);
#ifdef OFFSCREEN_TEST
    if (getenv("CLOCK_TEST_TIMEOUT")) {
        g_timeout_add(1700,deadline,NULL);
    } else {
        g_timeout_add(280,run_test,NULL);
        g_timeout_add(5000,deadline,NULL);
    }
#else
    gtk_window_fullscreen(window);
    g_timeout_add(90000,deadline,NULL);
#endif
    g_timeout_add(1000,tick,NULL);
    gtk_widget_show(window);
    gtk_main();
    if (window) gtk_widget_destroy(window);
    gdk_flush();
    printf("exit=%s drawn=%d\n",reason,shown);
    return failed || !shown ? 5 : 0;
}
