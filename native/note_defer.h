#ifndef DESK_NOTE_DEFER_H
#define DESK_NOTE_DEFER_H
/* Source stays untouched. Only the two existing, independently readable
 * destination files can change. Recheck each half before committing it. */
static NoteList tomorrow_list;
static int carry_indices[NOTE_SLOTS],carry_count,carry_picked,carry_error;
static unsigned carry_selected;

static int already_tomorrow(const Note *a,const Note *b)
{
    if (same_note(a,b)) return 1;
    if (!!a->unit==!!b->unit) return 0;
    const Note *timed=a->unit?a:b;
    wchar_t text[32];
    swprintf(text,32,L"%ls%d分钟",note_title(timed),note_units[timed->unit]);
    return !wcscmp(text,note_title(a->unit?b:a));
}

static void carry_open(void)
{
    carry_count=carry_picked=carry_selected=0;
    notes_settings=3;
    tomorrow_list=(NoteList){0};
    carry_error=note_status<0 || read_notes(book_day+1,&tomorrow_list)<0;
    if (carry_error || tomorrow_list.count>=NOTE_SLOTS) return;
    for (int i=0;i<sheet.count;i++) {
        const Note *n=sheet.rows+i;
        if (n->done) continue;
        int dup=0;
        for (int j=0;j<tomorrow_list.count;j++)
            if (already_tomorrow(n,tomorrow_list.rows+j)) dup=1;
        for (int j=0;j<carry_count;j++)
            if (already_tomorrow(n,sheet.rows+carry_indices[j])) dup=1;
        if (!dup) carry_indices[carry_count++]=i;
    }
}

static int carry_capacity(void)
{
    int room=NOTE_SLOTS-tomorrow_list.count;
    return carry_count<room?carry_count:room;
}

static void carry_face(Obj c,Point s)
{
    double w=s.x,h=s.y;
    struct tm from=day_parts(book_day),to=day_parts(book_day+1);
    wchar_t buf[72];
    int room=NOTE_SLOTS-tomorrow_list.count;
    swprintf(buf,72,L"%d月%d日    →    %d月%d日",from.tm_mon+1,from.tm_mday,to.tm_mon+1,to.tm_mday);
    label(c,buf,w*.5,h*.206,42);
    if (!carry_count || carry_error) {
        const wchar_t *msg=carry_error==2?L"部分已复制，请核对次日清单":
            carry_error?L"请返回清单，核对两个日期的记录":
            tomorrow_list.count>=NOTE_SLOTS?L"次日已满六项":L"没有需要顺延的事项";
        label(c,msg,w*.5,h*.453,43);
        label(c,L"原日保留，已完成和重复项自动跳过",w*.5,h*.585,35);
        return;
    }
    for (int i=0;i<carry_count;i++) {
        const Note *n=sheet.rows+carry_indices[i];
        if (n->unit) swprintf(buf,72,L"%ls    %d 分钟",note_title(n),note_units[n->unit]);
        else swprintf(buf,72,L"%ls",note_title(n));
        note_choice(c,s,i,buf,(carry_selected>>i)&1u);
    }
    swprintf(buf,72,L"次日可加 %d 项    ·    已选 %d 项    ·    原日保留",room,carry_picked);
    label(c,buf,w*.5,h*.785,33);
    const wchar_t *action=carry_picked?L"取消勾选":L"全选";
    if (!carry_picked && carry_count>room) {
        swprintf(buf,72,L"选前 %d 项",room);
        action=buf;
    }
    caption(c,item_box(s,RESTORE_BUTTON,0),action,0,39);
    if (carry_picked) {
        swprintf(buf,72,L"复制 %d 项到次日",carry_picked);
        caption(c,item_box(s,RETRY_BUTTON,0),buf,1,40);
    } else {
        Box b=item_box(s,RETRY_BUTTON,0);
        label(c,L"请勾选待办",b.x+b.w/2,b.y+b.h/2,39);
    }
}

static int carry_input(Point s,Point p)
{
    if (carry_error || !carry_count) return 0;
    int limit=carry_capacity();
    if (inside_box(p,item_box(s,RESTORE_BUTTON,0))) {
        carry_picked=carry_picked?0:limit;
        carry_selected=(1u<<carry_picked)-1;
        return 1;
    }
    for (int i=0;i<carry_count;i++) if (inside_box(p,import_box(s,i))) {
        unsigned bit=1u<<i;
        if (carry_selected&bit) carry_picked--;
        else if (carry_picked<limit) carry_picked++;
        else return 0;
        carry_selected^=bit;
        return 1;
    }
    if (!carry_picked || carry_picked>limit || !inside_box(p,item_box(s,RETRY_BUTTON,0))) return 0;
    NoteList source={0};
    if (storage_active() || read_notes(book_day,&source)!=1 || source.count!=sheet.count ||
        memcmp(source.rows,sheet.rows,sheet.count*sizeof(Note))) { carry_error=1;return 1; }
    int from=book_day,committed=0;
    book_day++;
    sheet=tomorrow_list;
    for (int text=0;text<=1;text++) {
        NoteList next=sheet;
        for (int i=0;i<carry_count;i++) {
            Note item=source.rows[carry_indices[i]];
            if ((carry_selected&(1u<<i)) && (item.kind==NOTE_TEXT)==text)
                next.rows[next.count++]=item;
        }
        if (next.count==sheet.count) continue;
        note_save(next);
        if (note_status) {
            open_day(from);
            carry_error=committed?2:1;
            return 1;
        }
        committed=1;
    }
    notes_settings=0;
    return 1;
}
#endif
