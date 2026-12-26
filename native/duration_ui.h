#ifndef DESK_DURATION_UI_H
#define DESK_DURATION_UI_H

static FocusPlan draft_plan;
static int duration_error;

/* Mirrored fine and coarse controls, shared with the date editor. */
static Box step_box(Point s,double y,double height,int col)
{
    static const double positions[]={.235,.382,.686,.833};
    return (Box){s.x*positions[col],y-height/2,s.x*.121,height};
}

static int step_amount(int col,int stride)
{
    return col==0?-stride:col==1?-1:col==2?1:stride;
}

static void step_row(Obj c,Point s,double y,double height,const wchar_t *name,
                     int value,int stride,int min,int max)
{
    int wide=s.x>s.y;
    wchar_t text[16];
    label(c,name,s.x*.132,y,wide?44:40);
    swprintf(text,16,L"%02d",value);
    label(c,text,s.x*.595,y,wide?62:49);
    for (int i=0;i<4;i++) {
        int step=step_amount(i,stride);
        swprintf(text,16,step<0?L"−%d":L"+%d",abs(step));
        if ((i<2 && value==min) || (i>=2 && value==max))
            cairo_set_source_rgb(c,.53,.53,.53);
        Box b=step_box(s,y,height,i);
        box_outline(c,b,0);
        label(c,text,b.x+b.w/2,y,wide?46:39);
        ink(c,0);
    }
}

static int step_input(Point s,Point p,double y,double height,int *value,
                      int stride,int min,int max)
{
    for (int i=0;i<4;i++) {
        if (!inside_box(p,step_box(s,y,height,i))) continue;
        int v=*value+step_amount(i,stride);
        v=v<min?min:v>max?max:v;
        if (v==*value) return 0;
        *value=v;
        return 1;
    }
    return 0;
}

static double duration_y(Point s,int i) { return s.y*(.29+i*.168); }
static int duration_height(Point s) { return s.x>s.y?121:155; }

static void duration_page(Obj c,Point s)
{
    static const wchar_t *names[]={L"专注",L"短休",L"长休"};
    header(c,s,L"时长设置");
    for (int i=0;i<FOCUS_FIELDS;i++)
        step_row(c,s,duration_y(s,i),duration_height(s),names[i],draft_plan.minutes[i],5,1,99);
    label(c,duration_error?L"保存失败，请重试":L"单位为分钟   ·   每四轮长休一次",s.x*.5,s.y*.761,37);
    caption(c,item_box(s,RESTORE_BUTTON,0),L"恢复默认",0,43);
    caption(c,item_box(s,RETRY_BUTTON,0),L"保存",1,45);
}

static int duration_input(Point s,Point p)
{
    if (inside_box(p,item_box(s,DONE,0))) { menu=TIMER_PAGE; return 1; }
    if (inside_box(p,item_box(s,RESTORE_BUTTON,0))) {
        draft_plan=focus_defaults;
        return 1;
    }
    if (inside_box(p,item_box(s,RETRY_BUTTON,0))) {
        if (countdown.state!=TIMER_READY || !countdown.round) return 0;
        FocusPlan old=focus_plan;
        focus_plan=draft_plan;
        Countdown next=focus_ready(countdown.round,0);
        if (storage_active() || !timer_write(next)) {
            focus_plan=old;
            duration_error=1;
        } else {
            countdown=next;
            menu=TIMER_PAGE;
            timer_error=duration_error=0;
        }
        printf("focus-settings saved=%d\n",!duration_error);
        return 1;
    }
    for (int i=0;i<FOCUS_FIELDS;i++)
        if (step_input(s,p,duration_y(s,i),duration_height(s),&draft_plan.minutes[i],5,1,99)) return 1;
    return 0;
}
#endif
