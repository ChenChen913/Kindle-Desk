#ifndef DESK_THEMED_FACES_H
#define DESK_THEMED_FACES_H

/* All ornaments are static. These faces have no network or power dependencies. */
static void row_art(Obj c,double x,double y,const char *const *rows)
{
    for (int i=0;rows[i];i++) for (int j=0;rows[i][j];) {
        int end=j+1;
        while (rows[i][end]==rows[i][j]) end++;
        char cell=rows[i][j];
        if (cell!=' ') {
            ink(c,cell=='.');
            tile(c,x+j,y+i,end-j+.035,1.035);
        }
        j=end;
    }
    ink(c,0);
}

static void roof_cat(Obj c,double x,double y)
{
    const char *const cat[]={
        " #       #      ",
        " ##     ##      ",
        " #########      ",
        "###########     ",
        "##..###..##     ",
        "##..###..##     ",
        "#####.#####     ",
        " #########      ",
        "  #######       ",
        "  ##...##    ## ",
        "  ##...###  ####",
        " ###...###    ##",
        " ###...###   ## ",
        "########### ##  ",
        "###.###.######  ",NULL};
    row_art(c,x,y,cat);
}

static void pixel_sky(Obj c,double w,double h)
{
    int tall=w<h;
    double u=(int)(w*.918/112);
    cairo_save(c);
    cairo_translate(c,(w-112*u)/2,(int)(h*.934));
    cairo_scale(c,u,u);
    int extra=tall?10:0;
    const int roofs[]={11,7,14,8,6,9,4,7,10,4,6,5,4,9,7,5,8,11,6,9,14,8};
    for (int j=0;j<22;j++) {
        int x=5*j+1,top=roofs[j]+extra;
        tile(c,x,-top,5.03,top);
        if (j%3==2) tile(c,x+1,-top-1,3,1.1);
        if (j==2 || j==16 || j==20) {
            tile(c,x+2,-top-5,1,5);
            tile(c,x+1,-top-4,3,1);
        }
        ink(c,1);
        for (int k=2;k<top-1;k+=3) for (int l=1;l<5;l+=2)
            if ((j*7+k+l*3)%5<2) tile(c,x+l,-top+k,1,1);
        ink(c,0);
    }
    int base=-10-extra;
    tile(c,40,base,32,-base);
    tile(c,39,base-1,34,2);
    ink(c,1);
    tile(c,41,base+2,30,1);
    for (int i=0;i<5;i++) tile(c,43+6*i,base+5,2,3);
    ink(c,0);
    roof_cat(c,50,base-16);
    const char *const moon[]={
        "    ###    ","  ####     "," #####     "," ####      ",
        "#####      ","#####     #","######   ##"," ######### ",
        "  #######  ","    ###    ",NULL};
    int sky=base-(tall?26:19);
    row_art(c,78,sky,moon);
    const int stars[][2]={{3,11},{21,6},{33,12},{42,3},{69,8},{95,5},{109,10}};
    for (int i=0;i<7;i++) {
        int x=stars[i][0],y=sky+stars[i][1];
        tile(c,x-1,y,3,1); tile(c,x,y-1,1,3);
    }
    for (int j=0;j<7;j++) tile(c,25+j*2,sky+6-j,2,1);
    tile(c,24,sky+5,3,3);
    if (tall) {
        const char *const cloud[]={"     #####      ","   ##.....##    "," ##.........### ",
            "#..............#","################",NULL};
        row_art(c,5,sky-6,cloud);
        row_art(c,88,sky+13,cloud);
    }
    cairo_restore(c);
}

static void segment(Obj c,double x,double y,int vertical)
{
    cairo_save(c);
    cairo_translate(c,x,y);
    if (vertical) cairo_rotate(c,pi*.5);
    cairo_move_to(c,-.467,0);
    cairo_line_to(c,-.365,-.102);
    cairo_line_to(c,.365,-.102);
    cairo_line_to(c,.467,0);
    cairo_line_to(c,.365,.102);
    cairo_line_to(c,-.365,.102);
    cairo_close_path(c); cairo_fill(c);
    cairo_restore(c);
}

/* Bits a..g follow the top bar clockwise, ending in the middle. */
static void seven_time(Obj c,int hour,int minute,double x,double y,double width)
{
    const unsigned char mask[]={63,6,91,79,102,109,125,7,127,111};
    const int sx[]={0,1,1,0,-1,-1,0},sy[]={-2,-1,1,2,1,-1,0};
    int digits[]={hour/10,hour%10,minute/10,minute%10};
    cairo_save(c);
    cairo_translate(c,x,y);
    cairo_scale(c,width/6.2,width/6.2);
    for (int i=0;i<4;i++) {
        double cx=(i%2?.723:-.723)+(i<2?-1.77:1.77);
        for (int j=0;j<7;j++)
            if (mask[digits[i]] & (1<<j)) segment(c,cx+sx[j]*.5,sy[j]*.5,sx[j]!=0);
    }
    if (!choice.no_colon) {
        tile(c,-.108,-.58,.216,.216);
        tile(c,-.108,.364,.216,.216);
    }
    cairo_restore(c);
}

static void instrument(Obj c,Point sz,const struct tm *t)
{
    int wide=sz.x>sz.y,hr=shown_hour(t->tm_hour),mn=t->tm_min;
    double w=sz.x,h=sz.y,span=w*.854,left=(w-span)/2;
    wchar_t text[64];
    const wchar_t *week[]={L"SUN",L"MON",L"TUE",L"WED",L"THU",L"FRI",L"SAT"};
    swprintf(text,64,L"%04d-%02d-%02d   %ls",1900+t->tm_year,t->tm_mon+1,t->tm_mday,week[t->tm_wday]);
    double em=wide?39:37,top=h*(wide?.103:.127);
    label(c,text,left+label_width(text,em)/2,top,em);
    wchar_t zone[16],mode[32];
    zone_label(zone,here()->zone?(int)(t->tm_gmtoff/60):480);
    swprintf(mode,32,L"%ls   %ls",choice.twelve?(t->tm_hour<12?L"AM":L"PM"):L"24H",zone);
    if (!wide && wcslen(mode)>12) em=31;
    label(c,mode,w-left-label_width(mode,em)/2,top,em);
    for (int i=0;i<2;i++) {
        double x=left+i*span;
        line(c,x,top+43,x,top+57,4);
    }
    line(c,left,top+50,left+span,top+50,3);
    seven_time(c,hr,mn,w*.5,h*(wide?.439:.352),span);
    double y=h*(wide?.733:.566);
    for (int i=0;i<=60;i++) {
        double x=left+span*i/60.;
        line(c,x,y,x,y+(i%10==0?32:i%5==0?22:13),i%5==0?4:2.5);
        if (!(i%10)) {
            swprintf(text,64,L"%02d",i);
            label(c,text,x,y+62,29);
        }
    }
    double indicator=left+span*mn/60.;
    cairo_move_to(c,indicator,y-5); cairo_line_to(c,indicator-12,y-23);
    cairo_line_to(c,indicator+12,y-23); cairo_close_path(c); cairo_fill(c);
    /* BCD is the same readout shown above, most significant bit first. */
    int digits[]={hr/10,hr%10,mn/10,mn%10};
    double by=h*(wide?.911:.793);
    label(c,L"BCD",left+43,by,36);
    double pitch=(span-154)/19,side=smaller(pitch*.72,wide?37:43);
    for (int i=0;i<4;i++) for (int j=0;j<4;j++) {
        double x=left+154+pitch*(i*5+j+.5);
        plutovg_canvas_rect(c,x-side/2,by-side/2,side,side);
        if (digits[i]&(8>>j)) cairo_fill(c);
        else { cairo_set_line_width(c,3); cairo_stroke(c); }
        if (!wide) {
            swprintf(text,64,L"%d",8>>j);
            label(c,text,x,by+60,28);
        }
    }
}

#include "manga_face.h"

static void themed_face(Obj c,Point sz,const struct tm *t)
{
    double w=sz.x,h=sz.y;
    int wide=w>h,hr=shown_hour(t->tm_hour);
    if (choice.face==TECH) { instrument(c,sz,t); return; }
    Calendar cal=calendar_for(t);
    wchar_t text[64];
    swprintf(text,64,L"%d月%d日   ·   %ls%ls%ls",t->tm_mon+1,t->tm_mday,cal.week,
             choice.twelve?L"   ":L"",period(t->tm_hour));
    if (choice.face==PIXEL) {
        label(c,text,w*.5,h*(wide?.106:.131),wide?50:48);
        matrix_at(c,hr,t->tm_min,w*.5,h*(wide?.392:.394),w*.885,1);
        pixel_sky(c,w,h);
    } else {
        double baseline=h*(wide?.456:.488);
        manga_art(c,w*.5,baseline,smaller(w*(wide?.63:.91),baseline*1.92));
        numerals(c,choice.font,hr,t->tm_min,w*.5,h*(wide?.668:.669),
                 w*(wide?.746:.872),wide?.795:1.12,!choice.no_colon);
        label(c,text,w*.5,h*(wide?.911:.888),wide?48:47);
    }
}
#endif
