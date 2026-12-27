/* Offscreen XCB exercises use the same logical tap and draw functions as the device. */
static int tap(Box b)
{
    return inject((Point){b.x+b.w/2,b.y+b.h/2},80);
}

static int tap_menu(Point s,struct tm *t)
{
    CHECK(!menu && !inject((Point){s.x/2,s.y/8},75) && menu==GALLERY);
    CHECK(render_test(t,NULL));
    return 0;
}

static int put_pref(const char *path,const char *bytes)
{
    int fd=open(path,O_WRONLY|O_TRUNC|O_CREAT|O_NOFOLLOW,0600);
    if (fd<0) return 0;
    int ok=write(fd,bytes,strlen(bytes))==(ssize_t)strlen(bytes);
    return !close(fd) && ok;
}

static int check_display_settings(void)
{
    Settings old={0};
    CHECK(!unlink(PREFS) || errno==ENOENT);
    CHECK(!unlink(V3_PREFS) || errno==ENOENT);
    CHECK(!unlink(V2_PREFS) || errno==ENOENT);
    CHECK(!unlink(OLD_PREFS) || errno==ENOENT);
    CHECK(load_settings(&old)==0 && choice.scene && choice.icons);
    CHECK(put_pref(OLD_PREFS,"DC1 1010\n"));
    CHECK(load_settings(&old)==1 && old.face==CALENDAR && old.font==1 && old.rotation==CW90);
    CHECK(!old.twelve && !old.night && !old.no_colon && old.icons && old.scene);
    choice=old;
    choice.twelve=1; choice.night=AUTO_NIGHT;
    for (int hour=0;hour<24;hour++) {
        CHECK(shown_hour(hour)>=1 && shown_hour(hour)<=12);
        CHECK(!wcscmp(period(hour),hour<12?L"上午":L"下午"));
        CHECK(night_at(hour)==(hour<5 || hour>=23));
    }
    CHECK(shown_hour(0)==12 && shown_hour(12)==12 && shown_hour(23)==11);
    choice.face=FLAPS; choice.scene=1;
    save_settings();
    CHECK(!save_error && load_settings(&old)==1 && old.scene && old.twelve &&
          old.face==FLAPS && old.night==AUTO_NIGHT);
    CHECK(!unlink(PREFS));
    CHECK(put_pref(V2_PREFS,"DC2 161000010\n") && load_settings(&old)<0);
    CHECK(put_pref(V2_PREFS,"DC2 151000110\n") && load_settings(&old)==1 && old.face==MATRIX && !old.scene);
    choice=old; choice.face=TECH; save_settings();
    CHECK(!save_error && load_settings(&old)==1 && old.face==TECH && !old.scene);
    CHECK(!unlink(PREFS) && load_settings(&old)==1 && old.face==MATRIX && !old.scene);
    CHECK(!unlink(V2_PREFS));
    CHECK(put_pref(V3_PREFS,"DC3 103000110\n") && load_settings(&old)<0);
    save_settings();
    CHECK(save_error && access(PREFS,F_OK)<0 && errno==ENOENT);
    CHECK(put_pref(V3_PREFS,"DC3 101000110\n") && load_settings(&old)==1 && old.font==1);
    CHECK(!old.scene);
    choice=old; choice.font=FONT_ROMAN; save_settings();
    CHECK(!save_error && load_settings(&old)==1 && old.font==FONT_ROMAN &&
          old.night==AUTO_NIGHT && old.icons && old.rotation==CW90);
    CHECK(!unlink(PREFS) && load_settings(&old)==1 && old.font==1);
    CHECK(!unlink(V3_PREFS));
    const char *invalid[]={"DC4 191000010\n","DC4 101000310\n","DC4 101000010\n+","DC4 0","",
                           "DC4 104000110\n","DC3 101000110\n"};
    for (size_t i=0;i<sizeof invalid/sizeof invalid[0];i++) {
        CHECK(put_pref(PREFS,invalid[i]));
        save_settings();
        CHECK(save_error && load_settings(&old)==-1);
    }
    CHECK(!unlink(PREFS));
    CHECK(load_settings(&choice)==1 && choice.face==CALENDAR && !choice.twelve);
    save_error=0;
    puts("prefs-and-night=ok");
    return 0;
}

static int check_gallery(int r,struct tm t)
{
    static const char *files[][2]={{NULL,NULL},{NULL,NULL},{"pure-portrait","pure"},
        {"stack-portrait","stack"},{"flap-portrait","flap"},{"matrix-portrait","matrix"},
        {"pixel-portrait","pixel"},{"manga-portrait","manga"},{"tech-portrait","tech"}};
    choice=(Settings){.rotation=r,.icons=1,.font=1};
    panel.rotation=(Rotation)r;
    Point s=logical_size(panel);
    menu=CLOCK_VIEW;
    need_paint=force_all=1;
    int writes=fixture->writes;
    CHECK(render_test(&t,NULL));
    for (int face=0;face<FACE_COUNT;face++) {
        CHECK(!tap_menu(s,&t));
        Box b=card_box(s,face);
        CHECK(b.x>0 && b.y>0 && b.x+b.w<s.x && b.y+b.h<s.y);
        CHECK(b.y+b.h<item_box(s,SHOW_DISPLAY,0).y);
        CHECK(!tap(b) && !menu && choice.face==face && !save_error);
        CHECK(render_test(&t,r==2?NULL:files[face][r]));
        if (face>=PURE) {
            ++t.tm_min;
            CHECK(render_test(&t,NULL) && dw>0 && dh>0 && dw*dh<panel.w*panel.h/3);
            --t.tm_min;
        }
        Settings saved={0};
        CHECK(load_settings(&saved)==1 && saved.face==face);
    }
    CHECK(!tap_menu(s,&t) && !tap(item_box(s,SHOW_DISPLAY,0)) && render_test(&t,NULL));
    CHECK(!tap(item_box(s,HOURS,1)) && choice.twelve && render_test(&t,NULL));
    CHECK(!tap(item_box(s,COLON,1)) && choice.no_colon && render_test(&t,NULL));
    CHECK(!tap(item_box(s,NIGHT,1)) && choice.night==AUTO_NIGHT && render_test(&t,NULL));
    CHECK(!dark_frame && fixture->writes==writes);
    t.tm_hour=22; t.tm_min=59;
    CHECK(render_test(&t,NULL) && !dark_frame);
    t.tm_hour=23; t.tm_min=0;
    CHECK(render_test(&t,r==1?"night-settings":NULL) && dark_frame);
    CHECK(!tap(item_box(s,DONE,0)) && render_test(&t,NULL));
    CHECK(!tap(card_box(s,PURE)) && !menu && render_test(&t,r==1?"night-pure":NULL));
    t.tm_hour=0;
    CHECK(render_test(&t,NULL) && dark_frame);
    t.tm_hour=4; t.tm_min=59;
    CHECK(render_test(&t,NULL) && dark_frame);
    t.tm_hour=5; t.tm_min=0;
    CHECK(render_test(&t,NULL) && !dark_frame);
    t.tm_hour=12;
    CHECK(!tap_menu(s,&t) && !tap(card_box(s,CALENDAR)) && !menu);
    CHECK(render_test(&t,r==0?"twelve-portrait":r==1?"twelve":NULL));
    CHECK(!tap_menu(s,&t) && !tap(item_box(s,SHOW_DISPLAY,0)) && render_test(&t,NULL));
    CHECK(!tap(item_box(s,NIGHT,2)) && render_test(&t,NULL) && dark_frame);
    CHECK(!tap(item_box(s,DONE,0)) && render_test(&t,NULL));
    CHECK(!tap(item_box(s,POWER_PAGE,0)) && menu==POWER && render_test(&t,NULL));
    CHECK(fixture->writes==writes && !tap(light_box(s,BRIGHTER)) && fixture->level==8);
    CHECK(render_test(&t,r==1?"night-power":NULL));
    end_power();
    CHECK(fixture->level==7);
    fixture->writes=0;
    CHECK(!tap(light_box(s,BACK)) && render_test(&t,NULL));
    CHECK(!tap(item_box(s,SHOW_WEATHER,0)) && menu==WEATHER_PAGE && render_test(&t,NULL));
    CHECK(!tap(wx_box(s,WX_PREVIEW)) && menu==WEATHER_DEMO && render_test(&t,NULL));
    CHECK(!tap(weather_box(s,CONDITIONS+1)) && choice.scene && render_test(&t,NULL));
    for (int i=0;i<CONDITIONS;i++) {
        CHECK(!tap(weather_box(s,i)) && sample_weather==i);
        CHECK(render_test(&t,i==SNOW && r==1?"snow-night":NULL));
    }
    CHECK(!tap(weather_box(s,CONDITIONS)) && !choice.icons && render_test(&t,NULL));
    Settings saved={0};
    CHECK(load_settings(&saved)==1 && !saved.icons && saved.scene && saved.no_colon && saved.twelve);
    CHECK(!tap(item_box(s,DONE,0)) && menu==WEATHER_PAGE && render_test(&t,NULL));
    CHECK(!tap(item_box(s,DONE,0)) && menu==GALLERY && render_test(&t,NULL));
    CHECK(!tap(item_box(s,SHOW_DISPLAY,0)) && render_test(&t,NULL));
    CHECK(!tap(item_box(s,NIGHT,0)) && render_test(&t,NULL) && !dark_frame);
    CHECK(!tap(item_box(s,DONE,0)) && render_test(&t,NULL));
    CHECK(!tap(item_box(s,SHOW_WEATHER,0)) && render_test(&t,NULL));
    CHECK(!tap(wx_box(s,WX_PREVIEW)) && menu==WEATHER_DEMO && render_test(&t,NULL));
    CHECK(!tap(weather_box(s,CONDITIONS)) && choice.icons && render_test(&t,NULL));
    CHECK(!tap(weather_box(s,RAIN)) && render_test(&t,r==0?"rain-portrait":r==1?"rain":NULL));
    CHECK(!tap(item_box(s,DONE,0)) && menu==WEATHER_PAGE && render_test(&t,NULL));
    CHECK(!tap(item_box(s,DONE,0)) && render_test(&t,NULL));
    CHECK(!tap(item_box(s,DONE,0)) && !menu && render_test(&t,NULL));
    CHECK(!fixture->writes && choice.face==CALENDAR);
    if (r==1) {
        choice.night=NIGHT_ONLY;
        choice.face=FLAPS;
        CHECK(render_test(&t,"flap-night"));
    }
    printf("gallery=ok rotation=%d\n",r);
    return 0;
}

/* Draw a comparison sheet directly from the production vector paths. */
static int render_collection(struct tm t)
{
    const int w=507,h=375,gap=15;
    plutovg_surface_t *sheet=plutovg_surface_create(3*w+gap*4,3*h+gap*4);
    CHECK(sheet);
    Obj c=plutovg_canvas_create(sheet);
    CHECK(c);
    cairo_set_source_rgb(c,.75,.75,.75); cairo_paint(c);
    t.tm_hour=10;
    t.tm_min=28;
    for (int i=0;i<FACE_COUNT;i++) {
        choice=(Settings){.rotation=PORTRAIT,.face=i,.icons=1,.font=1};
        menu=CLOCK_VIEW;
        cairo_save(c);
        cairo_translate(c,gap+(w+gap)*(i%3),gap+(h+gap)*(i/3));
        plutovg_canvas_rect(c,0,0,w,h);
        plutovg_canvas_clip(c);
        cairo_scale(c,w/1448.,h/1072.);
        frame(c,(Display){1448,1072,PORTRAIT},&t);
        cairo_restore(c);
    }
    CHECK(plutovg_surface_write_to_png(sheet,"build/daily-collection.png"));
    plutovg_canvas_destroy(c);
    plutovg_surface_destroy(sheet);
    return 0;
}

/* Use the production window and renderer. The fixed, offline observation
 * only exists in the test process. Inspect the physical edges after each
 * palette change, including the opposite landscape orientation. */
static int check_face_comparison(void)
{
    const long long when=1797766920; /* 2026-12-20 19:42 UTC+8 */
    struct tm t,next;
    CHECK(civil_time(when,&t) && t.tm_hour==19 && t.tm_min==42);
    CHECK(civil_time(when+60,&next));
    CHECK(wx.pid==0 && wx.fd<0);
    choice=(Settings){.rotation=CW90,.face=MANGA,.font=1,.icons=1};
    panel.rotation=CW90;
    menu=GALLERY;
    CHECK(render_test(&t,"nine-menu"));
    choice.rotation=panel.rotation=PORTRAIT;
    CHECK(render_test(&t,"nine-menu-portrait"));
    wx=(WeatherState){.data={when,when,0,-20,-30,20},.view=SHOW_CURRENT,.fd=-1};
    menu=CLOCK_VIEW;
    unsigned frames=0;
    for (int r=0;r<3;r++) for (int face=0;face<FACE_COUNT;face++) {
        panel.rotation=(Rotation)r;
        choice=(Settings){.rotation=r,.face=face,.font=1,.icons=1};
        for (int night=0;night<2;night++) {
            char name[64];
            snprintf(name,sizeof name,"compare-%d-%s-%s",face+1,names[r],night?"night":"day");
            choice.night=night?NIGHT_ONLY:DAY_ONLY;
            need_paint=force_all=1;
            CHECK(render_test(&t,r==CW270?NULL:name) && dark_frame==night);
            CHECK(dw==panel.w && dh==panel.h);
            const unsigned char *pixels=plutovg_surface_get_data(surface);
            int stride=plutovg_surface_get_stride(surface),bg=night?0:255;
            for (int y=0;y<panel.h;y++) {
                const unsigned char *p=pixels+y*stride;
                CHECK(p[0]==bg && p[(panel.w-1)*4]==bg);
            }
            for (int x=0;x<panel.w;x++) {
                CHECK(pixels[x*4]==bg && pixels[(panel.h-1)*stride+x*4]==bg);
            }
            CHECK(draw(&t) && !need_copy && (dw<=0 || dh<=0));
            CHECK(render_test(&next,NULL) && dw>0 && dh>0 && dw*dh<panel.w*panel.h);
            printf("face-check=%d rotation=%d night=%d minute-area=%dx%d\n",face+1,r,night,dw,dh);
            frames++;
        }
    }
    CHECK(frames==3*2*FACE_COUNT);
    for (int r=0;r<3;r++) for (int face=FLAPS;face<FACE_COUNT;face++) {
        panel.rotation=(Rotation)r;
        choice=(Settings){.rotation=r,.face=face,.font=r,.twelve=1,.no_colon=1,.night=AUTO_NIGHT};
        struct tm late=t;
        late.tm_hour=23; late.tm_min=59;
        CHECK(render_test(&late,NULL) && dark_frame);
        late.tm_hour=0; late.tm_min=0;
        CHECK(render_test(&late,NULL) && dark_frame && shown_hour(late.tm_hour)==12);
        late.tm_hour=12;
        CHECK(render_test(&late,NULL) && !dark_frame && dw==panel.w && dh==panel.h);
    }
    printf("face-comparison=ok frames=%u\n",frames);
    return 0;
}
