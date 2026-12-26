/* Only public GTK 2 / Cairo functions and opaque pointers. Resolve on startup
 * so an absent library or API produces a useful result in the USB log. */
#ifndef CLOCK_PREVIEW_API_H
#define CLOCK_PREVIEW_API_H
#include <dlfcn.h>

typedef void *Obj;
typedef void (*Callback)(void);
typedef int (*Timer)(Obj);
#define UI_FUNCTIONS(X) \
    X(int, gtk_init_check, (int *, char ***)) \
    X(Obj, gtk_window_new, (int)) \
    X(void, gtk_window_set_title, (Obj,const char *)) \
    X(void, gtk_window_set_default_size, (Obj,int,int)) \
    X(void, gtk_window_set_decorated, (Obj,int)) \
    X(void, gtk_window_fullscreen, (Obj)) \
    X(void, gtk_widget_set_app_paintable, (Obj,int)) \
    X(void, gtk_widget_add_events, (Obj,int)) \
    X(void, gtk_widget_show, (Obj)) \
    X(void, gtk_widget_queue_draw, (Obj)) \
    X(Obj, gtk_widget_get_window, (Obj)) \
    X(void, gtk_widget_destroy, (Obj)) \
    X(void, gtk_main, (void)) \
    X(void, gtk_main_quit, (void)) \
    X(unsigned, gtk_main_level, (void)) \
    X(int, gdk_screen_width, (void)) \
    X(int, gdk_screen_height, (void)) \
    X(void, gdk_drawable_get_size, (Obj,int *,int *)) \
    X(int, gdk_window_get_origin, (Obj,int *,int *)) \
    X(int, gdk_event_get_coords, (const void *,double *,double *)) \
    X(Obj, gdk_cairo_create, (Obj)) \
    X(void, gdk_flush, (void)) \
    X(unsigned long, g_signal_connect_data, (Obj,const char *,Callback,Obj,Obj,int)) \
    X(unsigned, g_timeout_add, (unsigned,Timer,Obj)) \
    X(void, cairo_save, (Obj)) \
    X(void, cairo_restore, (Obj)) \
    X(void, cairo_translate, (Obj,double,double)) \
    X(void, cairo_scale, (Obj,double,double)) \
    X(void, cairo_rotate, (Obj,double)) \
    X(void, cairo_set_source_rgb, (Obj,double,double,double)) \
    X(void, cairo_set_line_width, (Obj,double)) \
    X(void, cairo_move_to, (Obj,double,double)) \
    X(void, cairo_line_to, (Obj,double,double)) \
    X(void, cairo_curve_to, (Obj,double,double,double,double,double,double)) \
    X(void, cairo_arc, (Obj,double,double,double,double,double)) \
    X(void, cairo_close_path, (Obj)) \
    X(void, cairo_fill, (Obj)) \
    X(void, cairo_stroke, (Obj)) \
    X(void, cairo_paint, (Obj)) \
    X(int, cairo_status, (Obj)) \
    X(void, cairo_destroy, (Obj))

#ifdef OFFSCREEN_TEST
#define TEST_API(X) \
    X(Obj, gtk_offscreen_window_new, (void)) \
    X(Obj, gtk_offscreen_window_get_pixbuf, (Obj)) \
    X(Obj, cairo_image_surface_create, (int,int,int)) \
    X(Obj, cairo_create, (Obj)) \
    X(int, cairo_surface_write_to_png, (Obj,const char *)) \
    X(void, cairo_surface_destroy, (Obj)) \
    X(int, gdk_pixbuf_save, (Obj,const char *,const char *,Obj,...)) \
    X(void, g_object_unref, (Obj))
#else
#define TEST_API(X)
#endif

#define DECLARE(type, name, args) static type (*name) args;
UI_FUNCTIONS(DECLARE)
TEST_API(DECLARE)
#undef DECLARE

static int load_ui(void)
{
    Obj lib = dlopen("libgtk-x11-2.0.so.0", RTLD_NOW | RTLD_LOCAL);
    if (!lib) { puts("gtk2=load-failed"); return 0; }
#define RESOLVE(type, name, args) \
    name = (type (*) args)dlsym(lib, #name); \
    if (!name) { puts("missing=" #name); return 0; }
    UI_FUNCTIONS(RESOLVE)
    TEST_API(RESOLVE)
#undef RESOLVE
    return 1;
}
#endif
