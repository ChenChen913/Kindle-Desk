/* Keep the same outline and hit regions in both previews. The new target
 * uses a compiled-in vector backend, without a GTK or Cairo dependency. */
#ifndef DESK_STATIC_DRAW_H
#define DESK_STATIC_DRAW_H
#include <plutovg.h>
#include "clock.h"
typedef plutovg_canvas_t *Obj;
#define cairo_save plutovg_canvas_save
#define cairo_restore plutovg_canvas_restore
#define cairo_translate plutovg_canvas_translate
#define cairo_scale plutovg_canvas_scale
#define cairo_rotate plutovg_canvas_rotate
#define cairo_move_to plutovg_canvas_move_to
#define cairo_line_to plutovg_canvas_line_to
#define cairo_curve_to plutovg_canvas_cubic_to
#define cairo_close_path plutovg_canvas_close_path
#define cairo_fill plutovg_canvas_fill
#define cairo_stroke plutovg_canvas_stroke
#define cairo_set_line_width plutovg_canvas_set_line_width
#define cairo_set_source_rgb plutovg_canvas_set_rgb
#define cairo_paint plutovg_canvas_paint
#define cairo_arc(c,x,y,r,a,b) plutovg_canvas_arc(c,x,y,r,a,b,false)
#include "preview_draw.h"
#ifdef CLOCK_DAILY
#include "daily_ui.h"
#endif
#endif
