#ifndef DESK_MANGA_FACE_H
#define DESK_MANGA_FACE_H

/* Original pen drawing in a 900 x 440 coordinate space. The dark hood and
 * white face keep their contrast in both palettes. No image files at runtime. */
static void pen_path(Obj c,const char *path,int fill,double pen)
{
    plutovg_path_t *p=plutovg_path_create();
    if (!p) return;
    if (plutovg_path_parse(p,path,-1)) {
        plutovg_canvas_add_path(c,p);
        if (fill>=0) {
            cairo_set_source_rgb(c,fill,fill,fill);
            if (pen) plutovg_canvas_fill_preserve(c);
            else cairo_fill(c);
        }
        if (pen) {
            cairo_set_source_rgb(c,0,0,0);
            cairo_set_line_width(c,pen);
            cairo_stroke(c);
        }
    }
    plutovg_path_destroy(p);
}

static void glint(Obj c,double x,double y,double r)
{
    cairo_move_to(c,x,y-r);
    for (int i=0;i<4;i++) {
        const double axis[]={0,1,0,-1,0,1};
        cairo_curve_to(c,x+axis[i]*r*.16,y-axis[i+1]*r*.16,
                        x+axis[i+1]*r*.16,y-axis[i+2]*r*.16,
                        x+axis[i+1]*r,y-axis[i+2]*r);
    }
    cairo_fill(c);
}

static void manga_eye(Obj c,double x,double y,int mirror)
{
    cairo_save(c); cairo_translate(c,x,y); cairo_scale(c,mirror,1);
    pen_path(c,"M-48 -12 Q-49 -27 -62 -39 L-44 -35 L-49 -49 L-31 -41 "
               "Q-3 -55 22 -39 Q40 -30 44 -10 Q8 -48 -33 -21 L-43 -3Z",0,0);
    pen_path(c,"M-33 -22 Q-9 -41 26 -25 C48 6 32 48 0 48 C-37 48 -42 7 -33 -22Z",0,2);
    pen_path(c,"M-27 13 Q-3 38 26 14 Q24 39 0 40 Q-22 40 -27 13Z",1,0);
    cairo_set_source_rgb(c,1,1,1);
    dot(c,-14,-15,12); dot(c,-23,1,4.2); glint(c,18,5,12);
    pen_path(c,"M-37 40 L-31 43 M-23 49 L-17 50 M-34 -66 Q-9 -85 21 -66",-1,4);
    for (int i=0;i<4;i++) line(c,-66+10*i,55,-73+10*i,66,3.5);
    cairo_restore(c);
}

static void manga_art(Obj c,double cx,double base,double width)
{
    cairo_save(c);
    cairo_translate(c,cx-width/2,base-430*width/900);
    cairo_scale(c,width/900,width/900);
    plutovg_canvas_set_line_join(c,PLUTOVG_LINE_JOIN_ROUND);
    plutovg_canvas_set_line_cap(c,PLUTOVG_LINE_CAP_ROUND);
    ink(c,0);
    glint(c,90,202,43); glint(c,123,157,16); glint(c,787,230,27); glint(c,824,179,17);
    line(c,100,324,144,341,7); line(c,122,294,151,321,6);
    line(c,752,341,797,312,7); line(c,741,321,759,289,6);
    line(c,46,430,854,430,5);
    const char *hood="M222 426 Q180 388 198 272 Q202 222 225 191 "
        "Q196 64 216 29 Q246 13 350 84 Q444 45 550 84 Q652 14 684 29 "
        "Q703 73 675 191 Q724 279 700 381 Q695 411 674 426Z";
    if (dark_frame) {
        plutovg_path_t *p=plutovg_path_create();
        if (p && plutovg_path_parse(p,hood,-1)) {
            plutovg_canvas_add_path(c,p); cairo_set_line_width(c,22); cairo_stroke(c);
        }
        if (p) plutovg_path_destroy(p);
    }
    pen_path(c,hood,0,8);
    for (int side=0;side<2;side++) {
        cairo_save(c);
        if (side) { cairo_translate(c,900,0); cairo_scale(c,-1,1); }
        pen_path(c,"M239 58 Q259 58 319 98 Q279 117 245 161 Q229 88 239 58Z",1,0);
        pen_path(c,"M249 76 L290 100 L271 98 L247 123Z",0,0);
        pen_path(c,"M221 276 Q214 320 226 353 L234 308Z",1,0);
        cairo_restore(c);
    }
    pen_path(c,"M305 393 Q228 341 269 215 C306 96 547 86 614 189 "
               "Q688 301 584 393 Q449 461 305 393Z",1,7);
    pen_path(c,"M280 286 Q238 131 416 114 Q577 89 637 213 Q661 255 627 343 "
               "L604 306 Q597 254 555 203 Q561 224 556 239 Q498 204 483 159 "
               "Q473 217 430 248 Q433 227 426 208 Q396 249 346 253 "
               "Q373 231 376 199 Q322 266 295 263Z",0,4);
    pen_path(c,"M449 149 Q445 204 424 218 Q441 190 439 152Z "
               "M320 189 Q341 149 409 143 L394 154 L398 160 L363 164 L358 159Z "
               "M509 146 Q557 154 582 183 L563 178 L553 178 L544 168 L537 171Z",1,0);
    pen_path(c,"M287 259 Q319 284 297 353 L310 346 L301 390 L272 364Z "
               "M611 259 Q591 278 599 342 L584 338 L604 390 L626 360Z",0,3);
    pen_path(c,"M365 235 Q397 239 418 207 M476 189 Q492 221 529 235",-1,4);
    manga_eye(c,362,296,1); manga_eye(c,538,296,-1);
    pen_path(c,"M433 360 Q448 368 467 360 Q465 385 450 385 Q435 385 433 360Z",0,2);
    pen_path(c,"M440 375 Q451 368 460 375 Q450 390 440 375Z",1,0);
    pen_path(c,"M444 334 L448 332",-1,3);
    cairo_set_source_rgb(c,1,1,1);
    line(c,570,210,612,185,8); line(c,580,186,602,217,8);
    glint(c,304,200,23); glint(c,285,223,11);
    for (int side=0;side<2;side++) {
        cairo_save(c);
        if (side) { cairo_translate(c,900,0); cairo_scale(c,-1,1); }
        pen_path(c,"M242 424 C229 395 251 370 277 383 Q289 365 312 378 "
                   "C341 370 356 410 339 429 Q327 444 305 434 Q292 446 275 435 "
                   "Q252 447 242 424Z",1,7);
        pen_path(c,"M275 435 Q267 425 272 406 M305 434 Q298 421 303 405",-1,4);
        cairo_restore(c);
    }
    cairo_restore(c);
}
#endif
