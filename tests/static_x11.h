/* Offscreen exercise of our own X11 resources. The test never maps a window. */
static int send_release(Point p)
{
    xcb_button_release_event_t tap={0};
    tap.response_type=XCB_BUTTON_RELEASE;
    tap.detail=1;
    tap.event=g.win;
    tap.event_x=p.x;
    tap.event_y=p.y;
    if (!checked(xcb_send_event_checked(g.conn,0,g.win,XCB_EVENT_MASK_BUTTON_RELEASE,
                                        (const char *)&tap),"test-release")) return -1;
    for (;;) {
        xcb_generic_event_t *e=xcb_wait_for_event(g.conn);
        if (!e) return -1;
        int button=(e->response_type&127)==XCB_BUTTON_RELEASE;
        int result=handle(e);
        free(e);
        if (result || button) return result;
    }
}

static int check_pixel(int x,int y,uint32_t expected)
{
    xcb_get_image_cookie_t ck=xcb_get_image(g.conn,XCB_IMAGE_FORMAT_Z_PIXMAP,
                                             g.buffer,x,y,1,1,UINT32_MAX);
    xcb_get_image_reply_t *reply=xcb_get_image_reply(g.conn,ck,NULL);
    if (!reply) return 0;
    unsigned char *b=xcb_get_image_data(reply);
    uint32_t got=0;
    for (int i=0;i<g.bytes;i++) got|=(uint32_t)b[i]<<(8*(g.reverse?g.bytes-1-i:i));
    free(reply);
    if (g.screen->root_depth<32) got&=(1u<<g.screen->root_depth)-1;
    return got==expected;
}

static int run(void)
{
    if (monotonic_ms()<0 || mapped) return 20;
    struct tm t={.tm_year=126,.tm_mon=11,.tm_mday=20,.tm_wday=0,.tm_hour=10,.tm_min=28};
    const Point taps[]={{395,1176},{200,583},{870,865},{677,1176}};
    for (int i=0;i<4;i++) {
        if (panel.rotation != (Rotation)(i%3) || !need_paint) return 21;
        if (!draw(&t) || !copy_area()) return 22;
        if (!check_pixel(10,10,g.gray[0]) || !check_pixel(110,50,g.gray[255])) return 23;
        if (i<3) {
            char name[128];
            snprintf(name,sizeof name,"build/static-%s.png",names[panel.rotation]);
            if (!plutovg_surface_write_to_png(surface,name)) return 24;
        }
        if (send_release((Point){536,724})!=0 || need_paint) return 25;
        if (send_release(taps[i])!=(i==3)) return 26;
        if (i==2) t.tm_min++;
    }
    return rendered && !mapped && last_min==29 ? 0:27;
}
