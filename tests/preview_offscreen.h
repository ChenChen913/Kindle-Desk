/* Build only for Linux desktop. Use GTK's own offscreen window and event loop. */
static int run_test(Obj data)
{
    (void)data;
    static int step;
    if (!shown || display.rotation != (Rotation)(step%3)) {
        failed=1; finish("test-rotation"); return 0;
    }
    char file[90];
    snprintf(file,sizeof file,"build/preview-%s.png",orientation[display.rotation]);
    Obj pix=gtk_offscreen_window_get_pixbuf(window);
    if (!pix || !gdk_pixbuf_save(pix,file,"png",NULL,NULL)) {
        failed=1; finish("test-save"); return 0;
    }
    g_object_unref(pix);
    if (step == 1) {
        /* Render a second view upright for comparison with the rotated device. */
        Obj surface=cairo_image_surface_create(0,1448,1072);
        Obj c=cairo_create(surface);
        cairo_translate(c,0,1072);
        cairo_rotate(c,-pi/2);
        struct tm t=local_clock();
        frame(c,display,&t);
        cairo_destroy(c);
        if (cairo_surface_write_to_png(surface,"build/preview-landscape.png")) failed=1;
        cairo_surface_destroy(surface);
    }
    /* Fixed expected physical points, calculated independently for 1072 x 1448. */
    const Point taps[]={{395,1176},{200,583},{870,865},{677,1176}};
    tap((Point){536,724});
    if (!shown) { failed=1; finish("test-center"); return 0; }
    tap(taps[step++]);
    return step < 4;
}
