#ifndef DESK_DAILY_FACE_H
#define DESK_DAILY_FACE_H
#include "daily_model.h"

/* v37 ships the landscape. Only the offline before/after proof needs
 * the old corner marks, without changing the on-device settings format. */
#if !defined(CLOCK_WEATHER_V36) && !defined(CLOCK_WEATHER_ART)
#define CLOCK_WEATHER_ART 1
#endif

static double fit_em(const wchar_t *text,double em,double width)
{
    double measured=label_width(text,em);
    return measured>width?em*width/measured:em;
}

static int dark_frame;
static void ink(Obj c,int white)
{
    white=white!=dark_frame;
    cairo_set_source_rgb(c,white,white,white);
}

static void dot(Obj c,double x,double y,double r)
{
    cairo_arc(c,x,y,r,0,2*pi);
    cairo_fill(c);
}

static void line(Obj c,double x,double y,double xx,double yy,double pen)
{
    cairo_set_line_width(c,pen);
    cairo_move_to(c,x,y); cairo_line_to(c,xx,yy);
    cairo_stroke(c);
}

/* Signed heights account for the two drawing directions in the source paths. */
typedef struct {
    const Glyph *set;
    double mid,height,gap,radius,offset;
} DigitStyle;
static const DigitStyle digit_style[FONT_COUNT]={
    {figures,500,-1000,290,70,242},
    {nine9,625,1000,300,95,242},
    {round8,352.5,-705,272,97,155},
    [FONT_ROMAN]={roman,500,1000,244,73,216}
};

static void numerals(Obj c,int font,int hour,int minute,double cx,double cy,double width,double stretch,int colon)
{
    const DigitStyle *style=digit_style+font;
    const Glyph *set=style->set;
    double advance=set[0].advance;
    double gap=style->gap;
    double k=width/(4*advance+gap);
    double sy=(style->height>0?1:-1)*k*stretch;
    double mid=style->mid;
    int d[]={hour/10,hour%10,minute/10,minute%10};
    for (int i=0;i<4;i++)
        shape(c,set+d[i],cx-width/2+k*(advance*i+(i>=2?gap:0)),cy-mid*sy,k,sy);
    if (!colon) return;
    double radius=k*style->radius;
    double offset=k*style->offset*stretch;
    dot(c,cx,cy-offset,radius); dot(c,cx,cy+offset,radius);
}

static void digits(Obj c,int font,int hour,int minute,double cx,double cy,double width,double stretch)
{
    numerals(c,font,hour,minute,cx,cy,width,stretch,1);
}

static void dial(Obj c,double x,double y,double r,const struct tm *t)
{
    cairo_save(c); cairo_translate(c,x,y); cairo_scale(c,r/500,r/500);
    for (int i=0;i<60;i++) {
        int hour=i%5==0;
        line(c,0,hour?-420:-471,0,-500,hour?24:6);
        cairo_rotate(c,pi/30);
    }
    cairo_save(c);
    cairo_rotate(c,(t->tm_hour%12*60+t->tm_min)*pi/360);
    line(c,0,8,0,-286,45);
    cairo_restore(c);
    cairo_rotate(c,t->tm_min*pi/30);
    line(c,0,10,0,-396,25);
    dot(c,0,0,38); ink(c,1); dot(c,0,0,12);
    cairo_restore(c); ink(c,0);
}

#ifdef CLOCK_WEATHER_ART
/* Share the predicate with the artwork. A cached or clear sky must never
 * leave an empty landscape slot. Keep the bottom strip at its usual height. */
static int weather_band(int wide);
#endif
static int live_strip(Obj c,int w,int h,double y,double rule);
static void strip(Obj c,int w,int h,const Calendar *cal)
{
    wchar_t loc[48], rise[20], set[20];
    int len=cal->set-cal->rise;
    if (here()->zone) swprintf(loc,48,L"昼长 %d时%02d分",len/60,len%60);
    else swprintf(loc,48,L"%ls   昼长 %d时%02d分",here()->name,len/60,len%60);
    swprintf(rise,20,L"日出 %ls%02d:%02d",period(cal->rise/60),shown_hour(cal->rise/60),cal->rise%60);
    swprintf(set,20,L"日落 %ls%02d:%02d",period(cal->set/60),shown_hour(cal->set/60),cal->set%60);
    int wide=w>h;
    double y=h*(wide?.895:choice.face==HANDS?.926:.912);
    double rule=h*(wide?.803:choice.face==HANDS?.796:.77);
    line(c,w*.062,rule,w*.938,rule,2.6);
    if (cal->rise<0 || cal->set<0) {
        if (!active_place) label(c,L"点表盘进入「天气与城市」选择地点",w*.5,y,39);
        else if (!live_strip(c,w,h,y,rule)) label(c,solar_notice(cal->rise),w*.5,y,36);
        return;
    }
    if (!live_strip(c,w,h,y,rule))
        label(c,loc,wide?w*.222:w*.5,wide?y:h*(choice.face==HANDS?.853:.831),fit_em(loc,wide?41:45,w*(wide?.315:.88)));
    for (int k=0;k<2;k++) {
        double x=w*(wide?(k?.817:.55):(k?.72:.28));
        const wchar_t *text=k?set:rise;
        label(c,text,x,y,fit_em(text,wide?43:45,w*(wide?.245:.412)));
    }
}

#include "minimal_faces.h"

static void clock_face(Obj c,Point sz,const struct tm *t)
{
    int w=sz.x,h=sz.y,wide=w>h,full=!choice.lite;
    if (choice.face>=PURE) {
        minimal_face(c,sz,t);
        return;
    }
#ifdef CLOCK_WEATHER_ART
    int scenic=weather_band(wide)!=0;
#else
    const int scenic=0;
#endif
    int hour=shown_hour(t->tm_hour);
    const wchar_t *ampm=period(t->tm_hour);
    Calendar cal=calendar_for(t);
    wchar_t head[48];
    swprintf(head,48,L"%ls   %ls%ls%ls",cal.date,cal.week,choice.twelve?L"   ":L"",ampm);
    if (choice.face==CALENDAR) {
        double sy=choice.font==2?1:wide?(choice.font==1?1:1.035):(choice.font==1?1.17:1.235);
        double date_y=scenic?(wide?.106:.122):full?.125:.817;
        double clock_y=scenic?(wide?.394:.383):full?.418:.428;
        double lunar_y=scenic?(wide?.662:.609):wide?.697:.674;
        digits(c,choice.font,hour,t->tm_min,w*.5,h*clock_y,w*(full?.927:.947),sy);
        label(c,head,w*.5,h*date_y,choice.twelve?(wide?66:53):wide?72:60);
        if (full) label(c,cal.lunar,w*.5,h*lunar_y,fit_em(cal.lunar,wide?56:49,w*.92));
    } else if (wide) {
        dial(c,w*.302,h*(scenic?.374:full?.398:.5),h*(scenic?.316:full?.326:.376),t);
        double x=w*.762;
        double shift=scenic?h*.018:0;
        digits(c,0,hour,t->tm_min,x,h*(full?.213:.34)-shift,w*.332,1);
        label(c,cal.date,x,h*(full?.407:.569)-shift,58);
        wchar_t week[16];
        swprintf(week,16,L"%ls%ls%ls",cal.week,choice.twelve?L"   ":L"",ampm);
        label(c,week,x,h*(full?.5:.682)-shift,45);
        if (full) label(c,cal.lunar,x,h*.632-shift,fit_em(cal.lunar,34,w*.42));
    } else {
        /* Reclaim the extra weather space from the dial, keeping the
         * auxiliary time, date and lunar text at their original sizes. */
        dial(c,w*.5,h*(scenic?.255:full?.288:.383),w*(scenic?.295:full?.338:.418),t);
        digits(c,0,hour,t->tm_min,w*.5,h*(scenic?.543:full?.605:.776),w*.349,1);
        label(c,head,w*.5,h*(scenic?.630:full?.689:.897),49);
        if (full) label(c,cal.lunar,w*.5,h*(scenic?.687:.747),fit_em(cal.lunar,44,w*.91));
    }
    if (full) strip(c,w,h,&cal);
}

#endif
