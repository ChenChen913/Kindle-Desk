#ifndef DESK_WEATHER_DEMO_H
#define DESK_WEATHER_DEMO_H
/* Offline vector sampler. No sample becomes a weather observation. */
#include "weather.h"
static int sample_weather=RAIN;
static const wchar_t *conditions[]={L"晴",L"多云",L"阴",L"小雨",L"大雨",L"雪",L"雷雨",L"雾"};

static void sunshine(Obj c,double x,double y,double r)
{
    cairo_save(c);
    cairo_translate(c,x,y);
    cairo_arc(c,0,0,r*.57,0,2*pi);
    cairo_set_line_width(c,4.8);
    cairo_stroke(c);
    for (int i=0;i<8;i++) {
        line(c,0,-r*.78,0,-r*1.05,4.5);
        cairo_rotate(c,pi/4);
    }
    cairo_restore(c);
}

#ifdef CLOCK_WEATHER_ART
/* One open crystal. At 62 px the stem is four pixels wide and the hub
 * retains a clear centre. Draw in the active ink for day and night. */
static void snow_symbol(Obj c)
{
    cairo_save(c);
    plutovg_canvas_set_line_cap(c,PLUTOVG_LINE_CAP_ROUND);
    for (int i=0;i<6;i++) {
        line(c,0,-12,10.3923,-6,6);
        line(c,0,-12,0,-43,6.6);
        line(c,0,-25,11,-35,6);
        line(c,0,-25,-11,-35,6);
        cairo_rotate(c,pi/3);
    }
    cairo_restore(c);
}
#else
static void snowflake(Obj c,double x,double y,double r)
{
    cairo_save(c);
    cairo_translate(c,x,y);
    for (int i=0;i<6;i++) {
        line(c,0,0,0,-r,r*.17);
        if (r>12) {
            line(c,0,-r*.55,r*.29,-r*.79,r*.135);
            line(c,0,-r*.55,-r*.29,-r*.79,r*.135);
        }
        cairo_rotate(c,pi/3);
    }
    cairo_restore(c);
}

#endif

static void weather_symbol(Obj c,int kind,double x,double y,double size)
{
    cairo_save(c);
    cairo_translate(c,x,y);
    cairo_scale(c,size/100,size/100);
    if (kind==CLEAR) sunshine(c,0,0,40);
#ifdef CLOCK_WEATHER_ART
    else if (kind==SNOW) snow_symbol(c);
#endif
    else if (kind==FOG) {
        line(c,-30,-25,34,-25,5);
        line(c,-43,-8,20,-8,5);
        line(c,-19,9,43,9,5);
        line(c,-35,26,29,26,5);
    } else {
        if (kind==PARTLY) sunshine(c,15,-16,26);
        cairo_translate(c,0,kind==CLOUD?9:kind==PARTLY?16:-5);
        cairo_move_to(c,-25,14);
        cairo_curve_to(c,-49,14,-49,-20,-26,-20);
        cairo_curve_to(c,-18,-47,20,-45,24,-18);
        cairo_curve_to(c,47,-18,47,14,25,14);
        cairo_close_path(c);
        ink(c,1); plutovg_canvas_fill_preserve(c);
        ink(c,0); cairo_set_line_width(c,5.1); cairo_stroke(c);
        if (kind==RAIN || kind==DOWNPOUR) {
            int n=kind==RAIN?2:3;
            for (int k=0;k<n;k++) {
                double a=20*(k-(n-1)*.5)+4;
                line(c,a,24,a-7,kind==RAIN?39:47,5);
            }
#ifndef CLOCK_WEATHER_ART
        } else if (kind==SNOW) {
            snowflake(c,-15,34,11.5); snowflake(c,15,34,11.5);
#endif
        } else if (kind==THUNDER) {
            cairo_move_to(c,4,21); cairo_line_to(c,-8,36); cairo_line_to(c,6,36);
            cairo_line_to(c,-4,50);
            cairo_set_line_width(c,5); cairo_stroke(c);
        }
    }
    cairo_restore(c);
}

#ifdef CLOCK_WEATHER_ART
#include "weather_landscape.h"
#else
/* Fixed edge marks leave the central 66% entirely clear. */
/* One stamp for the sampler and the live face. Leave the center clear even
 * on the portrait calendar. The observation, never the sampler, drives it. */
static void raindrop(Obj c,double x,double y,double r)
{
    cairo_move_to(c,x,y-r*1.7);
    cairo_curve_to(c,x+r*.32,y-r*.92,x+r,y-r*.54,x+r,y);
    cairo_curve_to(c,x+r,y+r*1.29,x-r,y+r*1.29,x-r,y);
    cairo_curve_to(c,x-r,y-r*.54,x-r*.32,y-r*.92,x,y-r*1.7);
    cairo_fill(c);
}

static void weather_edges(Obj c,int kind,Box b)
{
    if (kind!=RAIN && kind!=DOWNPOUR && kind!=THUNDER && kind!=SNOW) return;
    double scale=b.w<1200?.90:1.12;
    for (int side=0;side<2;side++) {
        cairo_save(c);
        cairo_translate(c,b.x+(side?b.w:0),b.y);
        cairo_scale(c,side?-scale:scale,scale);
        if (kind==SNOW) {
            snowflake(c,59,55,27);
            snowflake(c,120,39,15);
            snowflake(c,97,88,10);
            dot(c,33,89,3);dot(c,89,29,3.8);dot(c,139,76,4.3);
        } else {
            /* A falling drop above a widening ripple, with shorter drops
             * beside it. Vary density for heavy showers. */
            raindrop(c,78,54,12);
            raindrop(c,39,40,7);
            raindrop(c,121,65,6);
            if (kind!=RAIN) {
                raindrop(c,104,30,6);
                raindrop(c,144,46,8);
                raindrop(c,25,73,5);
            }
            cairo_move_to(c,61,76);
            cairo_curve_to(c,8,78,36,93,78,93);
            cairo_curve_to(c,120,93,148,78,95,76);
            cairo_set_line_width(c,3.1);cairo_stroke(c);
            line(c,61,82,95,82,3.5);
        }
        cairo_restore(c);
    }
}

#endif

static Box weather_box(Point s,int item)
{
    double gap=12,w=(s.x*.896-7*gap)/8;
    if (item<CONDITIONS)
        return (Box){s.x*.052+item*(gap+w),s.y*.552,w,s.y*.176};
    w=(s.x*.896-22)/2;
    return (Box){s.x*.052+(item-CONDITIONS)*(w+22),s.y*.785,w,s.y*.102};
}

static void weather_demo(Obj c,Point s)
{
    header(c,s,L"天气预览");
    int wide=s.x>s.y;
    double center=s.x*.5,mid=s.y*.34;
#ifdef CLOCK_WEATHER_ART
    if (choice.scene && landscape_kind(sample_weather)) {
        double band=wide?76:120;
        mid=s.y*(wide?.315:.302);
        weather_landscape(c,sample_weather,(Box){s.x*.052,s.y*.52-band,s.x*.896,band},sample_phase);
    }
#else
    if (choice.scene) weather_edges(c,sample_weather,(Box){s.x*.05,s.y*.267,s.x*.9,s.y*.15});
#endif
    double time_w=wide?s.x*.346:s.x*.425;
    if (choice.icons) weather_symbol(c,sample_weather,center-time_w*.52,mid,wide?154:143);
    numerals(c,choice.font,10,28,center+(choice.icons?time_w*.18:0),mid,time_w,1,!choice.no_colon);
    for (int i=0;i<CONDITIONS;i++) {
        Box b=weather_box(s,i);
        double x=b.x+b.w*.5;
        if (i==sample_weather) box_outline(c,b,0);
        weather_symbol(c,i,x,b.y+b.h*.344,wide?85:77);
        label(c,conditions[i],x,b.y+b.h*.763,wide?36:33);
    }
    caption(c,weather_box(s,CONDITIONS),choice.icons?L"图标   开":L"图标   关",choice.icons,42);
    caption(c,weather_box(s,CONDITIONS+1),choice.scene?L"雨雪点缀   开":L"雨雪点缀   关",choice.scene,42);
    label(c,L"仅供预览   ·   表盘随最新天气自动切换",center,s.y*.946,wide?35:32);
}

static int weather_input(Point s,Point p)
{
    for (int i=0;i<CONDITIONS+2;i++) {
        if (!inside_box(p,weather_box(s,i))) continue;
        if (i<CONDITIONS) {
#ifdef CLOCK_WEATHER_ART
            sample_phase=i==sample_weather?(sample_phase+1)%WEATHER_PHASES:0;
#endif
            sample_weather=i; return 1;
        }
        if (i==CONDITIONS) choice.icons=!choice.icons;
        else choice.scene=!choice.scene;
        save_settings();
        return 1;
    }
    return 0;
}
#endif
