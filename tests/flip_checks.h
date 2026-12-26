/* Read back the actual X11 pixmap. A shifted or short partial upload must
 * fail even when the source vectors and their exported PNGs look correct. */
static int compare_pixmap(void)
{
    xcb_get_image_cookie_t request=xcb_get_image(g.conn,XCB_IMAGE_FORMAT_Z_PIXMAP,
        g.buffer,0,0,panel.w,panel.h,UINT32_MAX);
    xcb_get_image_reply_t *reply=xcb_get_image_reply(g.conn,request,NULL);
    CHECK(reply);
    int pitch=(panel.w*g.bytes+g.align-1)/g.align*g.align;
    CHECK(xcb_get_image_data_length(reply)>=pitch*panel.h);
    unsigned char *data=xcb_get_image_data(reply);
    uint32_t mask=g.screen->root_depth<32?(1u<<g.screen->root_depth)-1:UINT32_MAX;
    for (int y=0;y<panel.h;y++) {
        unsigned char *src=plutovg_surface_get_data(surface)+y*plutovg_surface_get_stride(surface);
        for (int x=0;x<panel.w;x++) {
            uint32_t actual=0;
            for (int b=0;b<g.bytes;b++)
                actual|=(uint32_t)data[y*pitch+x*g.bytes+b]<<(8*(g.reverse?g.bytes-1-b:b));
            CHECK((actual&mask)==g.gray[src[x*4]]);
        }
    }
    free(reply);
    return 0;
}

static int check_flip(void)
{
    const time_t base=1797766920; /* 19:42 */
    struct tm old,t;
    mapped=1; /* logical flag only, the test window stays offscreen */
    covered=pressed=menu=wake.sleeping=0;
    idle_result=IDLE_SENT;
    for (int r=0;r<3;r++) for (int night=0;night<=1;night++) {
        choice=(Settings){.rotation=r,.face=FLAPS,.font=r==CW270?night*2:1,
                          .night=night?NIGHT_ONLY:DAY_ONLY};
        panel.rotation=(Rotation)r;
        time_t wall=base+(r==CW270?18:1)*60;
        CHECK(civil_time(wall-60,&old) && civil_time(wall,&t));
        last_epoch_min=wall/60-1;
        force_all=1;
        CHECK(render_test(&old,NULL));
        flip_tick(monotonic_ms(),wall,&t);
        CHECK(flip.phase==FOLD_UPPER && flip.old_hour==19 && flip.old_min==old.tm_min);
        last_epoch_min=wall/60;
        for (int i=1;i<=3;i++) {
            char name[64];
            snprintf(name,sizeof name,"turn-%s-%s-%d",names[r],night?"night":"day",i);
            CHECK(render_test(&t,name));
            CHECK(dw>0 && dh>0 && dx>=0 && dy>=0 && dx+dw<=panel.w && dy+dh<=panel.h);
            if (r!=CW270) CHECK(dy>=panel.h/2 && dw*dh<panel.w*panel.h/3);
            else CHECK(dy<panel.h/2 && dy+dh>panel.h/2);
            printf("turn=%d r=%d dark=%d region=%d,%d %dx%d\n",i,r,night,dx,dy,dw,dh);
            if (night==0) CHECK(compare_pixmap()==0);
            if (i==3) break;
            flip_tick(flip.due-1,wall,&t);
            CHECK(flip.phase==i && !need_paint);
            flip_tick(flip.due,wall,&t);
            CHECK(flip.phase==(i==1?UNFOLD_LOWER:FLAT) && need_paint);
        }
        CHECK(draw(&t) && !need_copy && (dw<=0 || dh<=0));
    }
    CHECK(flip_frames==12 && flip_starts==6);
    /* On a redraw or missed minute, a stale half must never be left up. */
    choice=(Settings){.face=FLAPS,.rotation=CW270,.twelve=1,.night=AUTO_NIGHT};
    time_t wall=base+258*60; /* midnight */
    CHECK(civil_time(wall,&t) && t.tm_hour==0 && t.tm_min==0);
    dark_frame=1;
    last_epoch_min=wall/60-2;
    flip_tick(10,wall,&t);
    CHECK(!flip.phase);
    last_epoch_min=wall/60-1;
    idle_result=IDLE_LOW;
    flip_tick(10,wall,&t);
    CHECK(!flip.phase);
    idle_result=IDLE_SENT;
    dark_frame=0;
    flip_tick(10,wall,&t);
    CHECK(!flip.phase);
    dark_frame=1;
    for (int stop=0;stop<5;stop++) {
        last_epoch_min=wall/60-1;
        flip_tick(10,wall,&t);
        CHECK(flip.phase==FOLD_UPPER && flip.old_hour==11 && flip.old_min==59);
        last_epoch_min=wall/60;
        flip.due=330;
        menu=stop==0?GALLERY:0;
        covered=stop==1;
        wake.sleeping=stop==2;
        need_paint=stop==3;
        flip_tick(stop==4?900:20,wall,&t);
        CHECK(!flip.phase && need_paint);
        menu=covered=wake.sleeping=need_paint=0;
    }
    mapped=0;
    last_epoch_min=-1;
    puts("flip=ok steps, pixel readback, rollover, cancellation");
    return 0;
}
