#ifndef DESK_WEATHER_LANDSCAPE_H
#define DESK_WEATHER_LANDSCAPE_H
/* Weather proof. The lake and the ridge share a baseline. Shapes use logical
 * pixels, never the panel orientation. No state, bitmap or redraw timer. */
#define WEATHER_PHASES 5u
static unsigned sample_phase;

static void wash_ink(Obj c,double shade)
{
    if (dark_frame) shade=1-shade;
    cairo_set_source_rgb(c,shade,shade,shade);
}

static void ink_shape(Obj c,const double *xy,int count)
{
    cairo_move_to(c,xy[0],xy[1]);
    for (int i=1;i<count;i++) cairo_line_to(c,xy[i*2],xy[i*2+1]);
    cairo_close_path(c);
    cairo_fill(c);
}

static void ink_fir(Obj c,double x,double y,double height)
{
    const double branches[]={0,-44,8,-26,5,-27,12,-14,8,-15,16,-3,-16,-3,-8,-15,-12,-14,-5,-27,-8,-26};
    cairo_save(c);
    cairo_translate(c,x,y);
    cairo_scale(c,height/44,height/44);
    line(c,0,-7,0,1,3.5);
    ink_shape(c,branches,11);
    cairo_restore(c);
}

static void ink_snow(Obj c,double w)
{
    /* Long facets, cut snowcaps, and a single trail of chimney smoke. */
    wash_ink(c,.74);
    const double ridge[]={0,51,.065*w,33,.096*w,41,.18*w,13,.203*w,20,.225*w,17,
        .35*w,52,.405*w,43,.56*w,67,.63*w,50,.69*w,56,.78*w,32,.82*w,43,.93*w,19,w,38,w,80,0,80};
    ink_shape(c,ridge,17);
    wash_ink(c,1);
    const double cap[]={.114*w,36,.18*w,13,.203*w,20,.225*w,17,.28*w,33,
        .227*w,25,.215*w,32,.182*w,23,.155*w,34,.164*w,26};
    ink_shape(c,cap,10);
    wash_ink(c,.47);
    cairo_move_to(c,0,50);
    cairo_curve_to(c,w*.21,27,w*.36,89,w*.63,60);
    cairo_curve_to(c,w*.80,42,w*.88,73,w,43);
    cairo_line_to(c,w,80);cairo_line_to(c,0,80);cairo_close_path(c);cairo_fill(c);
    ink_fir(c,.09*w,50,33);ink_fir(c,.115*w,50,24);ink_fir(c,.914*w,61,34);
    wash_ink(c,.17);
    cairo_save(c);
    cairo_translate(c,.68*w,58);
    const double hut[]={-25,1,-25,-16,-32,-16,-15,-32,16,-32,31,-16,25,-16,25,1};
    ink_shape(c,hut,8);
    line(c,11,-30,11,-40,5);
    wash_ink(c,1);
    line(c,-17,-12,-17,-4,5);line(c,-8,-12,-8,-4,5);
    line(c,12,-14,12,0,7);
    line(c,-26,-18,-14,-30,2.6);line(c,-14,-30,0,-16,2.6);
    line(c,0,-16,28,-16,2.6);
    wash_ink(c,.51);
    cairo_move_to(c,11,-44);cairo_curve_to(c,4,-52,32,-45,31,-56);
    cairo_set_line_width(c,2.5);cairo_stroke(c);
    cairo_restore(c);
    wash_ink(c,1);
    cairo_move_to(c,0,55);
    cairo_curve_to(c,w*.25,32,w*.33,89,w*.60,60);
    cairo_curve_to(c,w*.74,46,w*.80,82,w,49);
    cairo_line_to(c,w,80);cairo_line_to(c,0,80);cairo_close_path(c);cairo_fill(c);
    wash_ink(c,.22);
    cairo_move_to(c,0,65);
    cairo_curve_to(c,w*.18,45,w*.23,78,w*.46,80);
    cairo_line_to(c,0,80);cairo_close_path(c);cairo_fill(c);
    cairo_move_to(c,w*.64,80);
    cairo_curve_to(c,w*.82,78,w*.87,63,w,60);
    cairo_line_to(c,w,80);cairo_close_path(c);cairo_fill(c);
    ink_fir(c,w*.20,65,35);ink_fir(c,w*.226,66,25);
    ink_fir(c,w*.803,74,47);ink_fir(c,w*.84,72,33);ink_fir(c,w*.873,70,57);
}

static void ink_shower(Obj c,double w,int kind)
{
    /* Draw the river as negative space between three banks. */
    int storm=kind==THUNDER;
    wash_ink(c,storm?.61:.74);
    cairo_move_to(c,0,33);
    cairo_curve_to(c,w*.08,55,w*.105,4,w*.174,23);
    cairo_curve_to(c,w*.215,39,w*.224,31,w*.259,42);
    cairo_curve_to(c,w*.31,55,w*.324,38,w*.43,58);
    cairo_line_to(c,0,58);cairo_close_path(c);cairo_fill(c);
    cairo_move_to(c,w*.63,57);
    cairo_curve_to(c,w*.714,52,w*.712,29,w*.78,37);
    cairo_curve_to(c,w*.854,42,w*.897,11,w,23);
    cairo_line_to(c,w,58);cairo_close_path(c);cairo_fill(c);
    wash_ink(c,.44);
    cairo_move_to(c,0,25);
    cairo_curve_to(c,w*.095,12,w*.092,50,w*.178,42);
    cairo_curve_to(c,w*.222,41,w*.248,57,w*.325,60);
    cairo_line_to(c,0,60);cairo_close_path(c);cairo_fill(c);
    cairo_move_to(c,w*.741,60);
    cairo_curve_to(c,w*.823,56,w*.831,30,w*.924,40);
    cairo_curve_to(c,w*.961,42,w*.963,33,w,32);
    cairo_line_to(c,w,60);cairo_close_path(c);cairo_fill(c);
    wash_ink(c,.21);
    cairo_move_to(c,0,44);cairo_curve_to(c,w*.061,49,w*.071,66,w*.214,67);
    cairo_line_to(c,0,69);cairo_close_path(c);cairo_fill(c);
    cairo_move_to(c,w,40);cairo_curve_to(c,w*.93,43,w*.926,61,w*.84,66);
    cairo_line_to(c,w,67);cairo_close_path(c);cairo_fill(c);
    cairo_save(c);
    cairo_translate(c,w*.595,59);
    const double hull[]={-37,-6,39,-6,25,2,-24,2};
    const double sail[]={-3,-52,-3,-10,-29,-10};
    const double jib[]={1,-43,24,-10,1,-10};
    wash_ink(c,.14);ink_shape(c,hull,4);ink_shape(c,sail,3);
    wash_ink(c,.45);ink_shape(c,jib,3);
    cairo_restore(c);
    wash_ink(c,.51);
    line(c,.595*w-25,65,.595*w+25,65,2);
    line(c,.595*w-14,70,.595*w+8,70,2);
    line(c,w*.27,67,w*.39,67,2);
    line(c,w*.42,61,w*.49,61,2);
    line(c,w*.72,69,w*.8,69,2);
    if (storm) {
        const double flash[]={16,1,-6,26,5,26,-12,53,22,20,10,20,26,1};
        wash_ink(c,.19);
        cairo_save(c);cairo_translate(c,w*.319,1);ink_shape(c,flash,7);cairo_restore(c);
    }
}

static int landscape_kind(int kind)
{
    return kind==RAIN || kind==DOWNPOUR || kind==THUNDER || kind==SNOW;
}

static void weather_landscape(Obj c,int kind,Box band,unsigned phase)
{
    if (!landscape_kind(kind)) return;
    double w=band.w*80/band.h;
    cairo_save(c);
    cairo_translate(c,band.x,band.y);
    cairo_scale(c,band.h/80,band.h/80);
    /* Shift precipitation only on a new observation or a repeated sample tap.
     * A clock tick cannot move it, even if the observation arrived late. */
    int count=(int)(w/(kind==RAIN?42:kind==SNOW?28:21));
    for (int i=0;i<count;i++) {
        double x=15+(w-30)*(i+.2+(i*13%17)/30.)/count;
        double y=5+((i*23+i*i*3+phase*9)%45);
        /* A clear silhouette matters at 300 dpi, especially in portrait. */
        if (kind==SNOW) {
            if (x>w*.68-35 && x<w*.68+37 && y>18) continue;
            wash_ink(c,i%3?.43:.25);
            dot(c,x+4*sin((phase+i)*2*pi/WEATHER_PHASES),y,i%4?2.55:3.6);
        } else {
            if (x>w*.595-36 && x<w*.595+43) continue;
            if (kind==THUNDER && x>w*.319-16 && x<w*.319+38) continue;
            double span=(kind==RAIN?10:14)+i%4*2;
            if (y+span>57) span=57-y;
            wash_ink(c,i%3?.51:.34);
            line(c,x,y,x-span*(kind==RAIN?.32:.56),y+span,band.h<50?3:2.35);
        }
    }
    if (kind==SNOW) ink_snow(c,w); else ink_shower(c,w,kind);
    cairo_restore(c);
}
#endif
