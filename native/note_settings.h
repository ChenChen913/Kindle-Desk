#ifndef DESK_NOTE_SETTINGS_H
#define DESK_NOTE_SETTINGS_H
#define NOTES_VIEW_FILE TIMING_PATH "notes-view-v1.cfg"
enum { NV_FOLLOW, NV_UP, NV_RIGHT, NV_LEFT, NV_DEFAULT, NV_PENDING, NV_IMPORT, NV_HELP, NV_PHONE, NV_DEFER };
static int notes_pending_first,notes_pref_error;

static int notes_prefs_read(int *direction,int *pending)
{
    char b[8];
    int ok=read_record(NOTES_VIEW_FILE,b,7);
    if (ok==0) { *direction=*pending=0; return 1; }
    if (ok<0 || memcmp(b,"NV1 ",4) || b[4]<'0' || b[4]>'3' ||
        b[5]<'0' || b[5]>'1' || b[6]!='\n') return 0;
    *direction=b[4]-'0';*pending=b[5]-'0';
    return 1;
}

static void notes_prefs_load(void)
{
    notes_settings=notes_direction=notes_pending_first=0;
    notes_pref_error=!notes_prefs_read(&notes_direction,&notes_pending_first);
}

static void notes_prefs_save(int direction,int pending)
{
    int d,p;
    const char b[]={'N','V','1',' ','0'+direction,'0'+pending,'\n'};
    notes_pref_error=storage_active() || !notes_prefs_read(&d,&p) ||
        !write_record(NOTES_VIEW_FILE,b,sizeof b) || !notes_prefs_read(&d,&p) ||
        d!=direction || p!=pending;
    /* Even when storage is unavailable the user can rotate this session. */
    notes_direction=direction;
    notes_pending_first=pending;
}

/* Display order is never written back. Use this same mapping for taps. */
static int notes_index(int visible)
{
    if (notes_pending_first)
        for (int done=0;done<=1;done++)
            for (int i=0;i<sheet.count;i++)
                if (sheet.rows[i].done==done && visible--==0) return i;
    return visible;
}

#include "note_defer.h"

static Box notes_pref_box(Point s,int id)
{
    if (id<NV_DEFAULT) return picker_grid(s,id,4,.272,0,.112);
    if (id<NV_IMPORT) return picker_grid(s,id-NV_DEFAULT,2,.526,0,.112);
    return picker_grid(s,id-NV_IMPORT,2,.714,.123,.105);
}

static void notes_prefs_face(Obj c,Point s)
{
    double w=s.x,h=s.y,left=w*.052;
    label(c,notes_settings==3?L"顺延待办":L"手记设置",left+106,h*.087,51);
    caption(c,item_box(s,DONE,0),L"返回",0,42);
    if (notes_pref_error) label(c,L"本次有效，未保存",w*.53,h*.087,33);
    line(c,left,h*.148,w-left,h*.148,3);
    if (notes_settings==3) { carry_face(c,s);return; }
    if (notes_settings==2) { import_help(c,s);return; }
    const wchar_t *items[]={L"跟随时钟",L"竖屏",L"横屏",L"反向横屏",
        L"默认顺序",L"未完成优先",L"电脑导入",L"传输说明",L"手机直传",L"顺延待办"};
    label(c,L"屏幕方向",left+82,h*.213,40);
    label(c,L"清单顺序",left+82,h*.469,40);
    label(c,L"清单工具",left+82,h*.674,37);
    for (int i=0;i<=NV_DEFER;i++)
        picker_button(c,notes_pref_box(s,i),items[i],i==notes_direction || i==NV_DEFAULT+notes_pending_first,42);
}

static int notes_prefs_input(Point s,Point point,int back)
{
    if (back) { notes_settings=notes_settings==1?0:1;return 1; }
    if (notes_settings==3) return carry_input(s,point);
    if (notes_settings==2) return 0;
    for (int id=0;id<=NV_DEFER;id++) {
        if (!inside_box(point,notes_pref_box(s,id))) continue;
        if (id==NV_HELP) notes_settings=2;
        else if (id==NV_DEFER) carry_open();
        else if (id==NV_PHONE) phone_open(SHARE_NOTES);
        else if (id==NV_IMPORT) {
            open_day(book_day);
            notes_settings=0;
            if (!note_status) {
                menu=NOTES_ADD;
                note_duration=show_recent=0;
                import_preview();
            }
        } else if (id<NV_DEFAULT) notes_prefs_save(id,notes_pending_first);
        else notes_prefs_save(notes_direction,id-NV_DEFAULT);
        return 1;
    }
    return 0;
}
#endif
