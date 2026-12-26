#ifndef DESK_MINIMAL_FACES_H
#define DESK_MINIMAL_FACES_H

/* The same pairs drive the two-line face and the split-flap plates. */
static void pair_at(Obj c,int n,double x,double y,double w,double h)
{
    const DigitStyle *style=digit_style+choice.font;
    const Glyph *set=style->set;
    double sx=w/(2*set->advance);
    double sy=h/style->height;
    double top=y-style->mid*sy;
    shape(c,set+n/10,x-w/2,top,sx,sy);
    shape(c,set+n%10,x,top,sx,sy);
}

static double smaller(double a,double b) { return a<b?a:b; }

static void tile(Obj c,double x,double y,double w,double h)
{
    plutovg_canvas_rect(c,x,y,w,h);
    cairo_fill(c);
}

/* Two cards turn around their horizontal axes. The fixed halves show the
 * new top and old bottom while the moving leaf passes in front of them. */
enum { FLAT, FOLD_UPPER, UNFOLD_LOWER, FLIP_HOLD_MS=320 };
static struct {
    int phase,old_hour,old_min;
    long long due;
} flip;

static void flap_card(Obj c,int value,int old,double x,double y,double w,double h)
{
    int phase=old!=value && !menu ? flip.phase : FLAT;
    double r=w*.066,gw=w*.952,gh=h*.745;
    cairo_save(c);
    cairo_translate(c,x,y);
    cairo_set_source_rgb(c,0,0,0);
    plutovg_canvas_round_rect(c,-w/2,-h/2,w,h,r,r);
    cairo_fill(c);
    cairo_set_source_rgb(c,1,1,1);
    if (dark_frame) {
        plutovg_canvas_round_rect(c,-w/2,-h/2,w,h,r,r);
        cairo_set_line_width(c,w*.006);
        cairo_stroke(c);
    }
    if (!phase) pair_at(c,value,0,0,gw,gh);
    else {
        for (int side=-1;side<=1;side+=2) {
            cairo_save(c);
            plutovg_canvas_rect(c,-w/2,side<0?-h/2:0,w,h/2);
            plutovg_canvas_clip(c);
            pair_at(c,side<0?value:old,0,0,gw,gh);
            cairo_restore(c);
        }
        /* Foreshortened front/back of the leaf. Keep the hinge stationary,
         * widen the free edge and give it a contrasting lip on e-ink. */
        int upper=phase==FOLD_UPPER;
        double depth=upper?.49:.58,edge=(upper?-1:1)*h*depth*.5;
        double wing=w*.527;
        cairo_save(c);
        cairo_move_to(c,-w/2,0);
        cairo_line_to(c,-wing,edge*.93);
        cairo_curve_to(c,-wing,edge,-wing,edge,-wing+r*.55,edge);
        cairo_line_to(c,wing-r*.55,edge);
        cairo_curve_to(c,wing,edge,wing,edge,wing,edge*.93);
        cairo_line_to(c,w/2,0);
        cairo_close_path(c);
        plutovg_canvas_clip(c);
        double shade=upper?.24:.15;
        cairo_set_source_rgb(c,shade,shade,shade);
        cairo_paint(c);
        cairo_set_source_rgb(c,1,1,1);
        pair_at(c,upper?old:value,0,0,gw*1.027,gh*depth);
        line(c,-wing,edge,wing,edge,w*.015);
        cairo_restore(c);
    }
    double seam=smaller(7,h*.011);
    cairo_set_source_rgb(c,.42,.42,.42);
    tile(c,-w/2,-seam*.5,w,seam);
    for (int side=-1;side<=1;side+=2) {
        double hx=side*w*.476;
        cairo_set_source_rgb(c,0,0,0);
        tile(c,hx-w*.012,-h*.04,w*.024,h*.08);
        cairo_set_source_rgb(c,1,1,1);
        tile(c,hx-w*.003,-h*.022,w*.006,h*.044);
    }
    cairo_restore(c);
}

static void flip_clock(Obj c,int hour,int minute,double x,double y,double width,int stacked)
{
    double w=stacked?width:width/2.122,h=w*(stacked?.653:1.12);
    double rx=stacked?0:w*.561,ry=stacked?h*.534:0;
    flap_card(c,hour,flip.old_hour,x-rx,y-ry,w,h);
    flap_card(c,minute,flip.old_min,x+rx,y+ry,w,h);
    if (!stacked) {
        dot(c,x,y-h*.126,w*.023);
        dot(c,x,y+h*.126,w*.023);
    }
}

/* A two-cell stem on an 11-row grid. Each pair keeps the same pitch. */
static const unsigned char grid_digits[10][11]={
    {62,127,99,99,99,99,99,99,99,127,62},
    {12,28,60,60,12,12,12,12,12,63,63},
    {62,127,99,3,7,14,28,56,112,127,127},
    {62,127,99,3,6,30,7,3,99,127,62},
    {6,14,30,54,102,102,127,127,6,6,6},
    {127,127,96,96,126,127,3,3,99,127,62},
    {30,62,112,96,126,127,99,99,99,127,62},
    {127,127,3,6,6,12,12,24,24,48,48},
    {62,127,99,99,54,62,99,99,99,127,62},
    {62,127,99,99,99,127,63,3,7,62,60}
};

static void grid_pair(Obj c,int n,double x,double y,double u,int square)
{
    for (int k=0;k<2;k++) {
        const unsigned char *mask=grid_digits[k?n%10:n/10];
        for (int row=0;row<11;row++) for (int j=0;j<7;j++) {
            if (!(mask[row] & (64>>j))) continue;
            double px=x+u*(j-3+(k?4.25:-4.25)),py=y+u*(row-5);
            if (square) {
                int run=1;
                while (j+run<7 && (mask[row] & (64>>(j+run)))) run++;
                tile(c,px-u*.5,py-u*.5,u*run,u);
                j+=run-1;
            } else dot(c,px,py,u*.415);
        }
    }
}

static void matrix_at(Obj c,int hour,int minute,double x,double y,double w,int square)
{
    double u=w/34.5;
    if (square) { u=(int)(u+.5); x=(int)x; y=(int)y+((int)u%2)*.5; }
    grid_pair(c,hour,x-u*9.5,y,u,square);
    grid_pair(c,minute,x+u*9.5,y,u,square);
    if (!choice.no_colon) for (int side=-1;side<=1;side+=2) {
        double cy=y+side*u*2.5;
        if (square) tile(c,x-u*.83,cy-u*.83,u*1.66,u*1.66);
        else dot(c,x,cy,u*.70);
    }
}

#include "themed_faces.h"

static void minimal_face(Obj c,Point sz,const struct tm *t)
{
    double w=sz.x,h=sz.y;
    int wide=w>h,hour=shown_hour(t->tm_hour);
    if (choice.face>=PIXEL) { themed_face(c,sz,t); return; }
    if (choice.face==PURE) {
        numerals(c,choice.font,hour,t->tm_min,w*.5,h*.5,w*.956,
                 wide?(choice.font==2?1.13:1.08):1.23,!choice.no_colon);
    } else if (choice.face==MATRIX) {
        if (wide) matrix_at(c,hour,t->tm_min,w*.5,h*.5,w*.895,0);
        else {
            double u=w*.75/15.5;
            grid_pair(c,hour,w*.5,h*.26,u,0);
            grid_pair(c,t->tm_min,w*.5,h*.74,u,0);
            if (choice.twelve) label(c,period(t->tm_hour),w*.5,h*.5,45);
            else if (!choice.no_colon) {
                dot(c,w*.5,h*.5-u*.54,u*.34);
                dot(c,w*.5,h*.5+u*.54,u*.34);
            }
            return;
        }
    } else if (choice.face==STACK) {
        double width=wide?w*.424:w*.793, height=wide?h*.381:h*.384;
        pair_at(c,hour,w*.5,h*.277,width,height);
        pair_at(c,t->tm_min,w*.5,h*.723,width,height);
    } else flip_clock(c,hour,t->tm_min,w*.5,h*.5,w*(wide?.944:.858),!wide);
    if (choice.twelve)
        label(c,period(t->tm_hour),w*.5,h*(choice.face==STACK || (!wide && choice.face==FLAPS)?.04:.114),wide?41:43);
}
#endif
