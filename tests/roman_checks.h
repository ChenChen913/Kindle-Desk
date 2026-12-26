/* Layout checks use the same rectangles as touch handling. Render the
 * ten lining figures separately, including those absent from the samples. */
static int check_roman(void)
{
    struct tm t;
    CHECK(civil_time(1797766920,&t));
    choice=(Settings){.font=FONT_ROMAN};
    plutovg_surface_t *sheet=plutovg_surface_create(1480,260);
    CHECK(sheet);
    Obj c=plutovg_canvas_create(sheet);
    CHECK(c);
    cairo_set_source_rgb(c,1,1,1); cairo_paint(c);
    cairo_set_source_rgb(c,0,0,0);
    for (int i=0;i<10;i++) {
        CHECK(roman[i].advance==roman[0].advance && roman[i].code==48+i);
        shape(c,roman+i,i*148,30,.2,.2);
    }
    plutovg_canvas_destroy(c);
    CHECK(plutovg_surface_write_to_png(sheet,"build/daily-roman-digits.png"));
    plutovg_surface_destroy(sheet);
    int faces[]={CALENDAR,PURE,STACK,FLAPS,MANGA};
    for (int r=0;r<3;r++) {
        panel.rotation=(Rotation)r;
        Point sz=logical_size(panel);
        CHECK(options(FONT)==4);
        double lower=item_box(sz,DONE,0).y+item_box(sz,DONE,0).h;
        for (int row=0;row<ROWS;row++) {
            Box first=item_box(sz,row,0);
            CHECK(first.y>lower+10 && first.y+first.h<sz.y-30);
            lower=first.y+first.h;
            double prev=0;
            for (int i=0;i<options(row);i++) {
                Box b=item_box(sz,row,i);
                CHECK(b.x>prev+10 && b.x+b.w<sz.x-30 && b.w>=200 && b.h>=100);
                if (row==NIGHT && i==AUTO_NIGHT)
                    CHECK(label_width(L"23:00 至 05:00",sz.x>sz.y?29:27)<b.w-16);
                prev=b.x+b.w;
            }
        }
        for (int night=0;night<2;night++) {
            choice=(Settings){.rotation=r,.font=FONT_ROMAN,.night=AUTO_NIGHT};
            t.tm_hour=night?23:19;
            t.tm_min=night?56:42;
            menu=DISPLAY_PREFS;
            char name[80];
            snprintf(name,sizeof name,"roman-settings-%s-%s",names[r],night?"night":"day");
            CHECK(render_test(&t,name) && dark_frame==night);
            menu=CLOCK_VIEW;
            choice.twelve=night;
            choice.no_colon=r==CW270;
            for (int i=0;i<5;i++) {
                choice.face=faces[i];
                snprintf(name,sizeof name,"roman-%s-%s-%s",view_name(),names[r],night?"night":"day");
                CHECK(render_test(&t,name));
                unsigned char *data=plutovg_surface_get_data(surface);
                int pitch=plutovg_surface_get_stride(surface),bg=night?0:255;
                for (int y=0;y<panel.h;y++)
                    CHECK(data[y*pitch]==bg && data[y*pitch+4*(panel.w-1)]==bg);
                for (int x=0;x<panel.w;x++)
                    CHECK(data[4*x]==bg && data[(panel.h-1)*pitch+4*x]==bg);
            }
            menu=TIMER_PAGE;
            countdown=timer_ready(25);
            CHECK(render_test(&t,NULL));
            countdown.state=TIMER_PAUSED;
            countdown.paused_ms=18*60000+37000;
            CHECK(render_test(&t,r==CW90 && !night?"roman-timer":NULL));
            countdown=timer_ready(5);
            menu=CLOCK_VIEW;
        }
    }
    puts("roman=ok styles=4 settings=6 clock-frames=30");
    return 0;
}
