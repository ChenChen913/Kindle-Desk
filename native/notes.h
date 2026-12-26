#ifndef DESK_NOTES_H
#define DESK_NOTES_H

/* The day key is a civil day number. No conversion through device local time. */
enum { NOTE_SLOTS=6, NOTE_TYPES=8, NOTE_UNITS=5, NOTE_BYTES=4+3*NOTE_SLOTS+1 };
static const wchar_t *note_types[]={L"读书",L"散步",L"练字",L"学习",L"运动",L"整理",L"写作",L"喝水"};
static const int note_units[]={0,10,20,30,60};
enum { NOTE_TEXT=NOTE_TYPES, NOTE_LIMIT=16, TEXT_ROW=2+NOTE_LIMIT*2, TEXT_BYTES=4+NOTE_SLOTS*TEXT_ROW };
typedef struct { int kind,unit,done; wchar_t text[NOTE_LIMIT+1]; } Note;
typedef struct { int count; Note rows[NOTE_SLOTS]; } NoteList;
static int notes_settings, book_day, book_today, note_status, remove_note=-1, note_duration;
static NoteList sheet;
enum { RECENT_PAGE=6 };
static Note recent[NOTE_SLOTS*7];
static int recent_count,recent_page,show_recent;
static unsigned marked_dates;
static int goal_dot;
enum { N_PREVIOUS, N_NEXT, N_TODAY, N_ACTION, N_SECOND, N_PREFS, N_ROW=10, N_REMOVE=20,
       N_TASK=30, N_DURATION=40, N_DATE=50, N_PRESETS=100, N_RECENT, N_PREV_PAGE, N_NEXT_PAGE,
       N_WRITE, N_IMPORT, N_REUSE=110 };

static const wchar_t *note_title(const Note *n)
{
    return n->kind==NOTE_TEXT?n->text:note_types[n->kind];
}

static int same_note(const Note *a,const Note *b)
{
    return a->unit==b->unit && !wcscmp(note_title(a),note_title(b));
}

static int note_contains(const NoteList *list,Note item)
{
    for (int i=0;i<list->count;i++)
        if (same_note(list->rows+i,&item)) return 1;
    return 0;
}

static int notes_day(void) { return (int)local_day(timer_now().utc/1000); }
static struct tm day_parts(int day)
{
    time_t stamp=(time_t)day*86400;
    struct tm t={0};
    gmtime_r(&stamp,&t);
    return t;
}

static int notes_name(int day,char path[96])
{
    struct tm t=day_parts(day);
    if (t.tm_year<100 || t.tm_year>199) return 0;
    int n=snprintf(path,96,TIMING_PATH "notes-%04d%02d%02d.cfg",1900+t.tm_year,t.tm_mon+1,t.tm_mday);
    return n>0 && n<96;
}

static int read_presets(int day,NoteList *out)
{
    char path[96],b[NOTE_BYTES+1];
    if (!notes_name(day,path)) return -1;
    int result=read_record(path,b,NOTE_BYTES);
    if (result!=1) return result;
    if (memcmp(b,"DN1 ",4) || b[NOTE_BYTES-1]!='\n') return -1;
    NoteList next={0};
    for (int i=0;i<NOTE_SLOTS;i++) {
        const char *p=b+4+3*i;
        if (!memcmp(p,"---",3)) continue;
        Note row={.kind=p[0]-'0',.unit=p[1]-'0',.done=p[2]-'0'};
        if (next.count!=i || row.kind<0 || row.kind>=NOTE_TYPES ||
            row.unit<0 || row.unit>=NOTE_UNITS || row.done<0 || row.done>1) return -1;
        for (int j=0;j<i;j++)
            if (row.kind==next.rows[j].kind && row.unit==next.rows[j].unit) return -1;
        next.rows[next.count++]=row;
    }
    *out=next;
    return 1;
}

/* DN1 stays byte-compatible. Only the changed half of a day is replaced.
 * Store Unicode values, never glyph indices, so font upgrades are harmless. */
static int text_name(int day,char path[96])
{
    struct tm t=day_parts(day);
    if (t.tm_year<100 || t.tm_year>199) return 0;
    int n=snprintf(path,96,TIMING_PATH "sentences-%04d%02d%02d.cfg",1900+t.tm_year,t.tm_mon+1,t.tm_mday);
    return n>0 && n<96;
}

static int read_notes(int day,NoteList *out)
{
    NoteList next={0};
    int old=read_presets(day,&next);
    char path[96];
    unsigned char buf[TEXT_BYTES+1];
    if (old<0 || !text_name(day,path)) return -1;
    int status=read_record(path,(char *)buf,TEXT_BYTES);
    if (status<0 || (status && memcmp(buf,"DNS1",4))) return -1;
    int blank=0;
    for (int i=0;status && i<NOTE_SLOTS;i++) {
        const unsigned char *p=buf+4+i*TEXT_ROW;
        int n=p[0];
        if (!n) {
            for (int j=1;j<TEXT_ROW;j++) if (p[j]) return -1;
            blank=1;
            continue;
        }
        if (blank || next.count==NOTE_SLOTS || n>NOTE_LIMIT || p[1]>1) return -1;
        Note item={.kind=NOTE_TEXT,.done=p[1]};
        for (int j=0;j<NOTE_LIMIT;j++) {
            int cp=p[2+j*2]+256*p[3+j*2];
            if (j>=n) { if (cp) return -1; continue; }
            if (!(cp>='0' && cp<='9') && !(cp>=0x4e00 && cp<=0x9fff)) return -1;
            if (!label_glyph(cp)) return -1;
            item.text[j]=cp;
        }
        if (note_contains(&next,item)) return -1;
        next.rows[next.count++]=item;
    }
    *out=next;
    return status || old;
}

/* The seven dates preceding the selected date, including across year ends.
 * Keep the original duration and never copy a completion state. */
static void load_recent(void)
{
    recent_count=recent_page=0;
    for (int ago=1;ago<=7;ago++) {
        NoteList source;
        if (read_notes(book_day-ago,&source)!=1) continue;
        for (int i=source.count-1;i>=0;i--) {
            Note n=source.rows[i];
            int seen=0;
            for (int j=0;j<recent_count;j++) if (same_note(&n,recent+j)) seen=1;
            if (seen) continue;
            n.done=0;
            recent[recent_count++]=n;
        }
    }
}

static void pack_notes(const NoteList *list,char b[NOTE_BYTES],unsigned char text[TEXT_BYTES])
{
    memset(b,'-',NOTE_BYTES);
    memcpy(b,"DN1 ",4);
    b[NOTE_BYTES-1]='\n';
    memset(text,0,TEXT_BYTES);
    memcpy(text,"DNS1",4);
    int presets=0,sentences=0;
    for (int i=0;i<list->count;i++) {
        const Note *item=list->rows+i;
        if (item->kind==NOTE_TEXT) {
            unsigned char *p=text+4+TEXT_ROW*sentences++;
            p[0]=(unsigned char)wcslen(item->text);
            p[1]=item->done;
            for (int j=0;j<p[0];j++) {
                p[2+2*j]=item->text[j]&255;
                p[3+2*j]=item->text[j]>>8;
            }
        } else {
            char *p=b+4+3*presets++;
            p[0]='0'+item->kind;
            p[1]='0'+item->unit;
            p[2]='0'+item->done;
        }
    }
}

static void note_save(NoteList next)
{
    char path[96],old_pre[NOTE_BYTES],pre[NOTE_BYTES];
    unsigned char old_text[TEXT_BYTES],text[TEXT_BYTES];
    NoteList old={0};
    note_status=-1;
    if (storage_active() || read_notes(book_day,&old)<0 || old.count!=sheet.count ||
        memcmp(old.rows,sheet.rows,old.count*sizeof(Note))) return;
    pack_notes(&old,old_pre,old_text);
    pack_notes(&next,pre,text);
    int custom=memcmp(old_text,text,sizeof text)!=0;
    if (custom==(memcmp(old_pre,pre,sizeof pre)!=0)) return;
    if (!(custom?text_name(book_day,path):notes_name(book_day,path)) ||
        storage_active() || !write_record(path,custom?(const char *)text:pre,custom?TEXT_BYTES:NOTE_BYTES)) return;
    if (read_notes(book_day,&old)!=1 || old.count!=next.count) return;
    pack_notes(&old,old_pre,old_text);
    if (memcmp(old_text,text,sizeof text) || memcmp(old_pre,pre,sizeof pre)) return;
    sheet=old; note_status=0; menu=NOTES_DAY; remove_note=-1;
}

static void note_add(Note row)
{
    if (sheet.count>=NOTE_SLOTS) return;
    if (note_contains(&sheet,row)) { note_status=2; return; }
    NoteList next=sheet;
    next.rows[next.count++]=row;
    note_save(next);
}

#include "note_input.h"

static void open_day(int day)
{
    char path[96];
    if (!notes_name(day,path)) return;
    book_day=day;
    writing=0;
    remove_note=-1; sheet=(NoteList){0};
    note_status=read_notes(day,&sheet)<0?-1:0;
    menu=NOTES_DAY;
}

static void open_month(void)
{
    struct tm t=day_parts(book_day);
    marked_dates=0;
    for (int n=1;n<=31;n++) {
        int day=book_day-t.tm_mday+n;
        NoteList test;
        if (day_parts(day).tm_mon!=t.tm_mon) break;
        if (read_notes(day,&test)==1 && test.count) marked_dates|=1u<<(n-1);
    }
    Goal saved={0};
    if (goal_read(&saved)==1) saved=goal_local(saved);
    goal_dot=saved.label && saved.field[0]==1900+t.tm_year &&
        saved.field[1]==t.tm_mon+1?saved.field[2]:0;
    menu=NOTES_MONTH;
}

static int notes_rollover(void)
{
    int today=notes_day();
    if (today==book_today) return 0;
    int follow=book_today==book_day && menu==NOTES_DAY && remove_note<0 && !notes_settings;
    book_today=today;
    if (follow) open_day(today);
    return menu==NOTES_DAY || menu==NOTES_MONTH;
}

static Box note_box(Point s,int id)
{
    double side=s.x*.052,w=s.x-2*side,h=s.y;
    if (id>=N_REUSE) return (Box){side,h*(.333+(id-N_REUSE)*.086),w,h*.076};
    if (id==N_PRESETS || id==N_RECENT || id==N_WRITE || id==N_IMPORT) {
        int col=id==N_PRESETS?0:id==N_WRITE?1:id==N_RECENT?2:3;
        return picker_grid(s,col,4,.166,0,.08);
    }
    if (id==N_PREV_PAGE || id==N_NEXT_PAGE)
        return (Box){id==N_PREV_PAGE?side:side+w-204,h*.865,204,h*.087};
    if (id>=N_DATE) {
        int idx=id-N_DATE;
        double cell=w/7,row=h*.079;
        return (Box){side+(idx%7)*cell+4,h*.339+(idx/7)*row,cell-8,row-6};
    }
    if (id>=N_DURATION) {
        double bw=(w-4*13)/5;
        return (Box){side+(id-N_DURATION)*(bw+13),h*.335,bw,h*.084};
    }
    if (id>=N_TASK) {
        int i=id-N_TASK,cols=s.x>s.y?4:2;
        double bw=(w-18*(cols-1))/cols,r=h*(cols==4?.251:.127);
        return (Box){side+(i%cols)*(bw+18),h*.455+(i/cols)*r,bw,r-17};
    }
    if (id>=N_ROW) {
        int i=id>=N_REMOVE?id-N_REMOVE:id-N_ROW;
        double y=h*(.288+i*.087);
        return (Box){id>=N_REMOVE?s.x-side-154:side,y,id>=N_REMOVE?154:w-175,h*.08};
    }
    if (id==N_PREFS) return (Box){s.x-side-400,h*.087-47,190,94};
    if (id==N_ACTION || id==N_SECOND) {
        double bw=(w-20)*.5;
        return (Box){side+(id==N_SECOND?bw+20:0),h*.85,bw,h*.106};
    }
    if (id==N_TODAY) return (Box){s.x*.5-225,h*.166,450,h*.097};
    return (Box){id==N_PREVIOUS?side:s.x-side-197,h*.166,197,h*.097};
}

#include "note_import.h"
#include "note_settings.h"

static void notes_face(Obj c,Point s)
{
    if (notes_settings) { notes_prefs_face(c,s);return; }
    if (menu==NOTES_ADD && batch.state) { import_face(c,s);return; }
    if (menu==NOTES_ADD && writing) { write_face(c,s);return; }
    int month=menu==NOTES_MONTH,add=menu==NOTES_ADD;
    struct tm t=day_parts(book_day);
    wchar_t text[56];
    double w=s.x,h=s.y;
    const wchar_t *name=add?L"添加待办":month?L"每月日历":L"每日手记";
    label(c,name,w*.052+106,h*.087,51);
    line(c,w*.052,h*.148,w*.948,h*.148,3);
    caption(c,item_box(s,DONE,0),add || month || remove_note>=0?L"返回":L"退出",0,42);
    int day_view=!add && !month && remove_note<0;
    if (day_view) caption(c,note_box(s,N_PREFS),L"设置",0,42);
    double mid=day_view?w*.423:w*.54;
    if (note_status<0) label(c,L"读写失败",mid,h*.087,34);
    else if (note_status==2) label(c,L"当天已有该项",mid,h*.087,34);
    else if (note_status==3) {
        swprintf(text,56,L"已导入 %d 项",batch.picked);
        label(c,text,mid,h*.087,36);
    }
    else if (note_status==4) picker_label(c,L"已存，原稿未归档",mid,h*.087,33,w*.247);
    else if (note_status==5) label(c,L"原稿已归档",mid,h*.087,35);
    else if (!add && !month) {
        int done=0;
        for (int i=0;i<sheet.count;i++) done+=sheet.rows[i].done;
        swprintf(text,56,L"完成  %d / %d",done,sheet.count);
        label(c,text,mid,h*.087,36);
    }
    if (add) {
        caption(c,note_box(s,N_PRESETS),L"常用事项",!show_recent,38);
        caption(c,note_box(s,N_WRITE),L"写一句",0,38);
        picker_button(c,note_box(s,N_RECENT),L"复用前七天",show_recent,38);
        caption(c,note_box(s,N_IMPORT),L"电脑导入",0,38);
        swprintf(text,56,L"%d 月 %d 日   ·   %ls",t.tm_mon+1,t.tm_mday,
                 show_recent?L"点选一项，沿用时长":L"先选时长，再选事项");
        label(c,text,w*.5,h*.29,34);
        if (show_recent) {
            if (!recent_count) label(c,L"此前七天还没有待办",w*.5,h*.57,43);
            int pages=(recent_count+RECENT_PAGE-1)/RECENT_PAGE;
            for (int i=0;i<RECENT_PAGE && i+recent_page*RECENT_PAGE<recent_count;i++) {
                Note row=recent[i+recent_page*RECENT_PAGE];
                wchar_t unit[16]=L"不限";
                if (row.unit) swprintf(unit,16,L"%d 分钟",note_units[row.unit]);
                const wchar_t *added=note_contains(&sheet,row)?L"     已添加":L"";
                if (row.kind==NOTE_TEXT) swprintf(text,56,L"%ls%ls",row.text,added);
                else swprintf(text,56,L"%ls   ·   %ls%ls",note_title(&row),unit,added);
                picker_button(c,note_box(s,N_REUSE+i),text,0,38);
            }
            if (pages>1) {
                caption(c,note_box(s,N_PREV_PAGE),L"上一页",0,35);
                caption(c,note_box(s,N_NEXT_PAGE),L"下一页",0,35);
                swprintf(text,56,L"%d / %d",recent_page+1,pages);
                label(c,text,w*.5,h*.907,36);
            }
            return;
        }
        for (int i=0;i<NOTE_UNITS;i++) {
            swprintf(text,56,L"%d 分",note_units[i]);
            caption(c,note_box(s,N_DURATION+i),i?text:L"不限",i==note_duration,38);
        }
        for (int i=0;i<NOTE_TYPES;i++) caption(c,note_box(s,N_TASK+i),note_types[i],0,48);
        return;
    }
    if (remove_note>=0) {
        swprintf(text,56,L"移除「%ls」？",note_title(&sheet.rows[remove_note]));
        picker_label(c,text,w*.5,h*.464,69,w*.89);
        caption(c,note_box(s,N_ACTION),L"保留",1,43);
        caption(c,note_box(s,N_SECOND),L"确认移除",0,43);
        return;
    }
    caption(c,note_box(s,N_PREVIOUS),month?L"上月":L"前一天",0,39);
    caption(c,note_box(s,N_NEXT),month?L"下月":L"后一天",0,39);
    if (month) swprintf(text,56,L"%d 年 %d 月",1900+t.tm_year,t.tm_mon+1);
    else swprintf(text,56,L"%d 月 %d 日   %ls",t.tm_mon+1,t.tm_mday,
                  book_day==book_today?L"今天":calendar_for(&t).week);
    label(c,text,w*.5,h*.214,46);
    if (month) {
        for (int i=0;i<7;i++) {
            Box b=note_box(s,N_DATE+i);
            text[0]=L"一二三四五六日"[i];text[1]=0;
            label(c,text,b.x+b.w*.5,h*.302,36);
        }
        int first=book_day-t.tm_mday+1, offset=(day_parts(first).tm_wday+6)%7;
        for (int n=1;n<=31;n++) {
            int day=first+n-1;
            if (day_parts(day).tm_mon!=t.tm_mon) break;
            Box b=note_box(s,N_DATE+offset+n-1);
            int selected=day==book_day;
            if (selected || day==book_today) box_outline(c,b,selected);
            ink(c,selected);
            swprintf(text,56,L"%d",n);
            double x=b.x+b.w*.5;
            label(c,text,x,b.y+b.h*.47,41);
            if (marked_dates & (1u<<(n-1))) line(c,x-22,b.y+b.h-10,x+22,b.y+b.h-10,4);
            if (n==goal_dot) dot(c,b.x+b.w-18,b.y+17,7);
            ink(c,0);
        }
        caption(c,note_box(s,N_ACTION),L"设为目标日",0,43);
        caption(c,note_box(s,N_SECOND),L"查看待办",1,43);
        return;
    }
    if (!sheet.count) label(c,note_status<0?L"暂时无法读取":L"这一天还没有待办",w*.5,h*.532,51);
    for (int i=0;i<sheet.count;i++) {
        Box b=note_box(s,N_ROW+i);
        double cy=b.y+b.h*.5;
        Note row=sheet.rows[notes_index(i)];
        Box check={b.x+10,cy-27,54,54};
        box_outline(c,check,row.done);
        if (row.done) {
            ink(c,1);
            line(c,b.x+21,cy,b.x+34,cy+12,6);
            line(c,b.x+34,cy+12,b.x+54,cy-13,6);
            ink(c,0);
        }
        if (row.kind==NOTE_TEXT) {
            double em=fit_em(row.text,46,b.w-118);
            label(c,row.text,b.x+95+label_width(row.text,em)/2,cy,em);
        } else label(c,note_title(&row),b.x+95+label_width(note_title(&row),46)/2,cy,46);
        if (row.unit) {
            swprintf(text,56,L"%d 分钟",note_units[row.unit]);
            label(c,text,b.x+b.w-122,cy,38);
        }
        Box del=note_box(s,N_REMOVE+i);
        label(c,L"移除",del.x+del.w/2,cy,35);
        line(c,b.x,b.y+b.h+3,w-b.x,b.y+b.h+3,1.6);
    }
    caption(c,note_box(s,N_ACTION),L"月历",0,44);
    caption(c,note_box(s,N_SECOND),sheet.count==NOTE_SLOTS?L"当天已满":L"添加待办",1,44);
}

static int notes_input(Point s,Point p)
{
    int back=inside_box(p,item_box(s,DONE,0));
    if (notes_settings) return notes_prefs_input(s,p,back);
    if (menu==NOTES_ADD && batch.state) return import_input(s,p);
    if (menu==NOTES_ADD && writing) return write_input(s,p,back);
    int a=inside_box(p,note_box(s,N_ACTION)), b=inside_box(p,note_box(s,N_SECOND));
    if (remove_note>=0) {
        if (back || a) remove_note=-1;
        else if (b) {
            NoteList next=sheet;
            --next.count;
            for (int i=remove_note;i<next.count;i++) next.rows[i]=next.rows[i+1];
            note_save(next);
        } else return 0;
        return 1;
    }
    if (back) {
        if (menu==NOTES_DAY) return 2;
        open_day(book_day);
        return 1;
    }
    if (menu==NOTES_ADD) {
        if (inside_box(p,note_box(s,N_IMPORT))) { import_preview();return 1; }
        if (inside_box(p,note_box(s,N_WRITE))) { write_open();return 1; }
        if (inside_box(p,note_box(s,N_RECENT))) {
            load_recent(); show_recent=1; note_status=0; return 1;
        }
        if (inside_box(p,note_box(s,N_PRESETS))) {
            show_recent=0; note_status=0; return 1;
        }
        if (show_recent) {
            int pages=(recent_count+RECENT_PAGE-1)/RECENT_PAGE;
            if (pages>1 && inside_box(p,note_box(s,N_PREV_PAGE))) recent_page=(recent_page+pages-1)%pages;
            else if (pages>1 && inside_box(p,note_box(s,N_NEXT_PAGE))) recent_page=(recent_page+1)%pages;
            else {
                for (int i=0;i<RECENT_PAGE && i+RECENT_PAGE*recent_page<recent_count;i++)
                    if (inside_box(p,note_box(s,N_REUSE+i))) {
                        note_add(recent[i+RECENT_PAGE*recent_page]); return 1;
                    }
                return 0;
            }
            note_status=0;
            return 1;
        }
        for (int i=0;i<NOTE_UNITS;i++) if (inside_box(p,note_box(s,N_DURATION+i))) {
            note_duration=i; note_status=0; return 1;
        }
        for (int i=0;i<NOTE_TYPES;i++) if (inside_box(p,note_box(s,N_TASK+i))) {
            note_add((Note){.kind=i,.unit=note_duration});
            return 1;
        }
        return 0;
    }
    int dir=inside_box(p,note_box(s,N_PREVIOUS))?-1:inside_box(p,note_box(s,N_NEXT))?1:0;
    int today=inside_box(p,note_box(s,N_TODAY));
    if (menu==NOTES_MONTH) {
        struct tm t=day_parts(book_day);
        int first=book_day-t.tm_mday+1;
        if (dir || today) {
            int next=dir<0?first-1:first+31;
            open_day(today?book_today:next-day_parts(next).tm_mday+1);
            open_month();
        } else if (b) open_day(book_day);
        else if (a) {
            goal_open();
            if (!goal_error) {
                goal_begin_edit();
                draft_goal.field[0]=t.tm_year+1900;
                draft_goal.field[1]=t.tm_mon+1;
                draft_goal.field[2]=t.tm_mday;
                if (!goal.label) draft_goal.field[3]=9,draft_goal.field[4]=0;
            }
        } else {
            int offset=(day_parts(first).tm_wday+6)%7;
            for (int n=0;n<31 && day_parts(first+n).tm_mon==t.tm_mon;n++)
                if (inside_box(p,note_box(s,N_DATE+offset+n))) { book_day=first+n;return 1; }
            return 0;
        }
        return 1;
    }
    if (inside_box(p,note_box(s,N_PREFS))) { notes_settings=1;return 1; }
    if (dir || today) open_day(today?book_today:book_day+dir);
    else if (a) open_month();
    else if (b && sheet.count<NOTE_SLOTS && note_status>=0) {
        menu=NOTES_ADD; note_duration=0; show_recent=writing=batch.state=0;
    } else {
        for (int i=0;i<sheet.count;i++) {
            int idx=notes_index(i);
            if (inside_box(p,note_box(s,N_REMOVE+i))) { remove_note=idx; return 1; }
            if (inside_box(p,note_box(s,N_ROW+i))) {
                NoteList next=sheet;
                next.rows[idx].done=!next.rows[idx].done;
                note_save(next); return 1;
            }
        }
        return 0;
    }
    return 1;
}
#endif
