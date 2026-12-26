/* Render one monochrome frame. All positions in the layout use logical pixels. */
#ifndef CLOCK_PREVIEW_DRAW_H
#define CLOCK_PREVIEW_DRAW_H
#include <wchar.h>
typedef struct { int code, advance; const short *path; } Glyph;
#ifdef CLOCK_DAILY
#include "daily_glyphs.h"
#else
#include "glyphs.h"
#endif

static const double pi = 3.141592653589793;
typedef struct { double x, y, w, h; } Box;

#ifndef CLOCK_DAILY
static Box control(Point sz, int right)
{
    double u = (sz.x < sz.y ? sz.x : sz.y) / 1072.0;
    double w = 226*u, h = 94*u;
    double center = sz.x/2.0 + (right ? 1 : -1)*141*u;
    return (Box){center-w/2, sz.y*0.812-h/2, w, h};
}

static int hit(Box b, Point p)
{
    double margin = b.h*0.12;
    return p.x >= b.x-margin && p.x <= b.x+b.w+margin &&
           p.y >= b.y-margin && p.y <= b.y+b.h+margin;
}

#endif
static void shape(Obj c, const Glyph *g, double x, double y, double sx, double sy)
{
    cairo_save(c);
    cairo_translate(c, x, y);
    cairo_scale(c,sx,sy);
    const short *p = g->path;
    while (*p) {
        switch (*p++) {
        case 1: cairo_move_to(c,p[0],p[1]); p+=2; break;
        case 2: cairo_line_to(c,p[0],p[1]); p+=2; break;
        case 3: cairo_curve_to(c,p[0],p[1],p[2],p[3],p[4],p[5]); p+=6; break;
        case 4: cairo_close_path(c); break;
        }
    }
    cairo_fill(c);
    cairo_restore(c);
}

static void outline(Obj c, const Glyph *g, double x, double y, double size)
{
    shape(c,g,x,y,size,-size);
}

static const Glyph *label_glyph(wchar_t ch)
{
#ifdef CLOCK_DAILY
    size_t lo=0,hi=sizeof labels/sizeof labels[0];
    while (lo<hi) {
        size_t mid=(lo+hi)/2;
        if (labels[mid].code==(int)ch) return labels+mid;
        if (labels[mid].code<(int)ch) lo=mid+1;
        else hi=mid;
    }
#else
    for (size_t i=0; i<sizeof labels/sizeof labels[0]; ++i)
        if ((int)ch == labels[i].code) return &labels[i];
#endif
    return NULL;
}

static double label_width(const wchar_t *s,double em)
{
    double width = 0;
    for (const wchar_t *p=s; *p; ++p) {
        const Glyph *g = label_glyph(*p);
        width += (g ? g->advance : 320) + 28;
    }
    return width ? (width-28)*(em/1000) : 0;
}

static void label(Obj c, const wchar_t *s, double center, double y, double em)
{
    double scale = em/1000, x = center - label_width(s,em)/2;
    for (; *s; ++s) {
        const Glyph *g = label_glyph(*s);
        if (g) outline(c, g, x, y+em*0.37, scale);
        x += ((g ? g->advance : 320)+28)*scale;
    }
}

#ifndef CLOCK_DAILY
static void button(Obj c, Box b, const wchar_t *caption, int close_button)
{
    double r = b.h/2, cy = b.y+r;
    cairo_set_line_width(c, r*0.056);
    cairo_arc(c,b.x+b.w-r,cy,r,-pi/2,pi/2);
    cairo_arc(c,b.x+r,cy,r,pi/2,3*pi/2);
    cairo_close_path(c);
    cairo_stroke(c);
    double x = b.x+b.w*0.255, d = 0.30*r;
    cairo_set_line_width(c,0.086*r);
    if (close_button) {
        cairo_move_to(c,x-d,cy-d); cairo_line_to(c,x+d,cy+d);
        cairo_move_to(c,x-d,cy+d); cairo_line_to(c,x+d,cy-d);
    } else {
        cairo_arc(c,x,cy,d*1.17,-pi/2,pi*1.15);
        cairo_move_to(c,x+0.37*d,cy-1.70*d);
        cairo_line_to(c,x-0.18*d,cy-1.17*d);
        cairo_line_to(c,x+0.37*d,cy-0.62*d);
    }
    cairo_stroke(c);
    label(c,caption,b.x+b.w*0.63,cy,b.h*0.436);
}

static void frame(Obj c, Display display, const struct tm *t)
{
    Point sz = logical_size(display);
    double w = sz.x, h = sz.y, u = (w<h ? w:h)/1072;
    cairo_save(c);
    cairo_set_source_rgb(c,1,1,1);
    cairo_paint(c);
    if (display.rotation == CW90) {
        cairo_translate(c,display.w,0); cairo_rotate(c,pi/2);
    } else if (display.rotation == CW270) {
        cairo_translate(c,0,display.h); cairo_rotate(c,-pi/2);
    }
    cairo_set_source_rgb(c,0,0,0);
    cairo_set_line_width(c,4*u);
    for (int i=0; i<4; ++i) {
        int dx = (i&1) ? -1 : 1, dy = (i&2) ? -1 : 1;
        double x = (dx>0 ? 0:w)+dx*10*u, y = (dy>0 ? 0:h)+dy*10*u;
        cairo_move_to(c,x,y+dy*38*u);
        cairo_line_to(c,x,y); cairo_line_to(c,x+dx*38*u,y);
    }
    cairo_stroke(c);

    wchar_t date[36];
    if (swprintf(date,36,L"%04d年%d月%d日  星期%lc",t->tm_year+1900,
                 t->tm_mon+1,t->tm_mday,(wint_t)L"日一二三四五六"[t->tm_wday]) > 0)
        label(c,date,w/2,h*(w>h ? 0.145:0.184),u*56);

    int digits[] = {t->tm_hour/10,t->tm_hour%10,t->tm_min/10,t->tm_min%10};
    double k = w * 0.910 / 3170;
    double cy = h*0.465, start = w/2 - 1585*k;
    for (int i=0;i<4;++i)
        outline(c,figures+digits[i],start+k*(720*i+(i>=2 ? 290:0)),cy+500*k,k);
    for (int i=-1;i<=1;i+=2) {
        cairo_arc(c,w/2,cy+i*242*k,70*k,0,2*pi);
        cairo_fill(c);
    }
    const wchar_t *next = display.rotation == PORTRAIT ? L"横屏" :
                          display.rotation == CW90 ? L"反向" : L"竖屏";
    button(c,control(sz,0),next,0);
    button(c,control(sz,1),L"关闭",1);
    cairo_restore(c);
}
#endif
#endif
