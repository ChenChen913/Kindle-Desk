/* Convert opaque gray pixels to the server's native ZPixmap, keeping each
 * upload below the core X11 request limit. Composite via one pixmap copy. */
#ifndef CLOCK_PIXELS_H
#define CLOCK_PIXELS_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <xcb.h>

typedef struct {
    xcb_connection_t *conn;
    xcb_screen_t *screen;
    xcb_window_t win;
    xcb_pixmap_t buffer;
    xcb_gcontext_t gc;
    xcb_atom_t wm_delete, wm_protocols;
    int bytes, align, reverse;
    uint32_t gray[256];
} Graphics;

static uint32_t level(uint32_t mask, unsigned i)
{
    if (!mask) return 0;
    uint32_t unit=mask & (0u-mask);
    return ((uint32_t)(((uint64_t)(mask/unit)*i+127)/255)*unit) & mask;
}

static int pixel_format(Graphics *g)
{
    const xcb_setup_t *setup=xcb_get_setup(g->conn);
    xcb_screen_t *s=g->screen;
    xcb_format_iterator_t it=xcb_setup_pixmap_formats_iterator(setup);
    while (it.rem && it.data->depth != s->root_depth) xcb_format_next(&it);
    if (!it.rem || it.data->bits_per_pixel%8 || it.data->scanline_pad%8) return 0;
    g->bytes=it.data->bits_per_pixel/8;
    g->align=it.data->scanline_pad/8;
    g->reverse=setup->image_byte_order == XCB_IMAGE_ORDER_MSB_FIRST;
    if (g->bytes<1 || g->bytes>4 || g->align<1 || g->align>8) return 0;
    xcb_visualtype_t *v=NULL;
    for (xcb_depth_iterator_t d=xcb_screen_allowed_depths_iterator(s);d.rem;xcb_depth_next(&d))
        for (xcb_visualtype_iterator_t t=xcb_depth_visuals_iterator(d.data);t.rem;xcb_visualtype_next(&t))
            if (t.data->visual_id==s->root_visual) v=t.data;
    if (!v) return 0;
    printf("pixel=depth%u-bpp%u-class%u\n",s->root_depth,g->bytes*8,v->_class);
    for (unsigned i=0;i<256;i++) {
        if (v->_class == XCB_VISUAL_CLASS_TRUE_COLOR || v->_class == XCB_VISUAL_CLASS_DIRECT_COLOR) {
            g->gray[i]=level(v->red_mask,i)|level(v->green_mask,i)|level(v->blue_mask,i);
        } else if (v->_class == XCB_VISUAL_CLASS_STATIC_GRAY) {
            g->gray[i]=(s->black_pixel*(255-i)+s->white_pixel*i+127)/255;
        } else {
            g->gray[i]=i<128 ? s->black_pixel : s->white_pixel;
        }
    }
    return 1;
}

static int upload(Graphics *g, const unsigned char *pixels,int stride,int left,int top,int w,int h)
{
    int pitch=(w*g->bytes+g->align-1)/g->align*g->align;
    unsigned max_bytes=(unsigned)xcb_get_setup(g->conn)->maximum_request_length*4;
    if (max_bytes>61440) max_bytes=61440;
    if (max_bytes<64u+(unsigned)pitch) return 0;
    int chunk=(int)(max_bytes-64)/pitch;
    unsigned char *buf=calloc(chunk,pitch);
    if (!buf) return 0;
    for (int y=0;y<h;y+=chunk) {
        int rows=chunk<h-y ? chunk:h-y;
        for (int j=0;j<rows;j++) {
            const unsigned char *src=pixels+(top+y+j)*stride+4*left;
            unsigned char *out=buf+j*pitch;
            for (int x=0;x<w;x++) {
                uint32_t value=g->gray[src[4*x]];
                for (int b=0;b<g->bytes;b++) {
                    int shift=g->reverse ? g->bytes-1-b : b;
                    *out++=(unsigned char)(value>>(8*shift));
                }
            }
        }
        xcb_put_image(g->conn,XCB_IMAGE_FORMAT_Z_PIXMAP,g->buffer,g->gc,w,rows,left,top+y,
                      0,g->screen->root_depth,pitch*rows,buf);
    }
    free(buf);
    return xcb_connection_has_error(g->conn)==0;
}
#endif
