#ifndef DESK_NOTE_INPUT_H
#define DESK_NOTE_INPUT_H
/* Typed text is transient until the user explicitly adds it to the day. */
typedef struct { char spelling[17]; unsigned short first,count; } Spelling;
#include "note_words.h"
enum { W_BACKSPACE, W_CLEAR, W_PREV, W_NEXT, W_ADD, W_CANCEL, W_KEEP, W_DISCARD,
       W_CHOICE=10, W_CANDIDATES=5, W_KEY=20 };
static const char note_keys[]="1234567890QWERTYUIOPASDFGHJKLZXCVBNM";
static int writing;
static struct {
    char letters[17];
    wchar_t text[NOTE_LIMIT+1];
    int page,discard,too_long;
} compose;

static void write_open(void)
{
    memset(&compose,0,sizeof compose);
    writing=1;
    note_status=0;
}

static const Spelling *spell_find(const char *s)
{
    size_t lo=0,hi=sizeof spell_groups/sizeof spell_groups[0];
    while (lo<hi) {
        size_t mid=(lo+hi)/2;
        int cmp=strcmp(s,spell_groups[mid].spelling);
        if (!cmp) return spell_groups+mid;
        if (cmp<0) hi=mid;
        else lo=mid+1;
    }
    return NULL;
}

static Box write_box(Point s,int id)
{
    if (id>=W_KEY) {
        int k=id-W_KEY;
        if (k<20) return picker_grid(s,k,10,.479,.091,.08);
        if (k<29) return picker_grid(s,k-20,10,.661,0,.08);
        return picker_grid(s,k-29,10,.752,0,.08);
    }
    if (id>=W_CHOICE) {
        const Spelling *g=spell_find(compose.letters);
        int cols=g && g->count<W_CANDIDATES?g->count:W_CANDIDATES;
        return picker_grid(s,id-W_CHOICE,cols,.364,0,.096);
    }
    if (id==W_BACKSPACE) return picker_grid(s,9,10,.661,0,.08);
    if (id==W_CLEAR) {
        Box b=picker_grid(s,7,10,.752,0,.08);
        b.w=s.x*.948-b.x;
        return b;
    }
    if (id==W_KEEP || id==W_DISCARD) return picker_grid(s,id==W_DISCARD,2,.645,0,.115);
    if (id==W_CANCEL) return item_box(s,DONE,0);
    if (id==W_ADD) return (Box){s.x*.516,s.y*.855,s.x*.432,s.y*.102};
    return (Box){s.x*(id==W_PREV?.052:.328),s.y*.855,s.x*.156,s.y*.102};
}

static const wchar_t *write_candidate(const Spelling *g,int i)
{
    static const wchar_t *const common[]={L"明早",L"下午",L"取快递",L"图书馆",L"打电话"};
    if (!*compose.letters) return common[i];
    int n=compose.page*W_CANDIDATES+i;
    return g && n<g->count?spell_words[g->first+n]:NULL;
}

static void write_face(Obj c,Point s)
{
    double w=s.x,h=s.y,left=w*.052;
    wchar_t buf[56];
    struct tm date=day_parts(book_day);
    label(c,L"写一句",left+80,h*.087,51);
    swprintf(buf,56,L"%d 月 %d 日    ·    %d / %d",date.tm_mon+1,date.tm_mday,
             (int)wcslen(compose.text),NOTE_LIMIT);
    label(c,buf,w*.51,h*.087,35);
    caption(c,write_box(s,W_CANCEL),compose.discard?L"返回":L"取消",0,40);
    line(c,left,h*.148,w-left,h*.148,3);
    const wchar_t *text=*compose.text?compose.text:L"想记点什么？";
    double em=fit_em(text,*compose.text?52:38,w*.88);
    label(c,text,left+label_width(text,em)/2,h*.214,em);
    if (compose.discard) {
        label(c,L"放弃这条未保存的待办？",w*.5,h*.49,46);
        caption(c,write_box(s,W_KEEP),L"继续写",1,42);
        caption(c,write_box(s,W_DISCARD),L"放弃",0,42);
        return;
    }
    const Spelling *g=spell_find(compose.letters);
    int pages=g?(g->count+W_CANDIDATES-1)/W_CANDIDATES:0;
    const wchar_t *hint=note_status<0?L"未保存，请检查存储或清单":
        note_status==2?L"当天已有该项":compose.too_long?L"最多 16 个字，请先退格":
        !*compose.letters?L"输入拼音选字，ü 用 V 代替":g?L"点选字或词":L"请继续拼写或退格";
    swprintf(buf,56,L"%s",compose.letters);
    em=fit_em(buf,38,w*.40);
    label(c,buf,left+label_width(buf,em)*.5,h*.305,em);
    em=fit_em(hint,32,w*.47);
    label(c,hint,w-left-label_width(hint,em)/2,h*.305,em);
    for (int i=0;i<W_CANDIDATES;i++) {
        const wchar_t *word=write_candidate(g,i);
        if (!word) break;
        picker_button(c,write_box(s,W_CHOICE+i),word,0,44);
    }
    if (*compose.letters && !g)
        label(c,L"例如输入 MINGZAO 选「明早」",w*.5,h*.412,36);
    for (int i=0;note_keys[i];i++) {
        wchar_t key[2]={note_keys[i],0};
        caption(c,write_box(s,W_KEY+i),key,0,i<10?35:40);
    }
    picker_button(c,write_box(s,W_BACKSPACE),L"退格",0,33);
    caption(c,write_box(s,W_CLEAR),L"清空拼音",0,34);
    if (pages>1) {
        swprintf(buf,56,L"%d / %d",compose.page+1,pages);
        picker_label(c,buf,w*.268,h*.906,31,w*.11);
        caption(c,write_box(s,W_PREV),L"上一页",0,33);
        caption(c,write_box(s,W_NEXT),L"下一页",0,33);
    }
    Box b=write_box(s,W_ADD);
    if (*compose.text && !*compose.letters) caption(c,b,L"加入清单",1,42);
    else label(c,*compose.letters?L"请先选字或清空拼音":L"写好后加入清单",b.x+b.w/2,b.y+b.h/2,33);
}

static void write_append(const wchar_t *value)
{
    if (wcslen(compose.text)+wcslen(value)>NOTE_LIMIT) {
        compose.too_long=1;
        return;
    }
    wcscat(compose.text,value);
    compose.letters[0]=0;
    compose.page=0;
}

static int write_input(Point s,Point p,int back)
{
    size_t len=strlen(compose.letters),used=wcslen(compose.text);
    if (compose.discard) {
        if (back || inside_box(p,write_box(s,W_KEEP))) compose.discard=0;
        else if (inside_box(p,write_box(s,W_DISCARD))) { write_open(); writing=0; }
        else return 0;
        return 1;
    }
    if (back) {
        if (len || used) compose.discard=1;
        else { writing=0;note_status=0; }
        return 1;
    }
    const Spelling *g=spell_find(compose.letters);
    int pages=g?(g->count+W_CANDIDATES-1)/W_CANDIDATES:0;
    if (inside_box(p,write_box(s,W_ADD))) {
        if (!used || len || sheet.count>=NOTE_SLOTS) return 0;
        Note item={.kind=NOTE_TEXT};
        wcscpy(item.text,compose.text);
        note_add(item);
        if (menu==NOTES_DAY) { write_open();writing=0; }
        return 1;
    }
    if (pages>1) {
        for (int i=0;i<2;i++) if (inside_box(p,write_box(s,i?W_NEXT:W_PREV))) {
            compose.page=(compose.page+(i?1:pages-1))%pages;
            return 1;
        }
    }
    note_status=compose.too_long=0;
    if (inside_box(p,write_box(s,W_CLEAR))) {
        compose.letters[0]=0;compose.page=0;return 1;
    }
    if (inside_box(p,write_box(s,W_BACKSPACE))) {
        if (len) compose.letters[len-1]=0;
        else if (used) compose.text[used-1]=0;
        else return 0;
        compose.page=0;return 1;
    }
    for (int i=0;i<W_CANDIDATES;i++) {
        const wchar_t *word=write_candidate(g,i);
        if (!word) break;
        if (!inside_box(p,write_box(s,W_CHOICE+i))) continue;
        write_append(word);
        return 1;
    }
    for (int i=0;note_keys[i];i++) if (inside_box(p,write_box(s,W_KEY+i))) {
        if (i<10) {
            if (len) return 0;
            wchar_t digit[2]={note_keys[i],0};
            write_append(digit);
        } else {
            if (used==NOTE_LIMIT) { compose.too_long=1;return 1; }
            if (len>=sizeof compose.letters-1) return 0;
            compose.letters[len]=(char)(note_keys[i]-'A'+'a');
            compose.letters[len+1]=0;compose.page=0;
        }
        return 1;
    }
    return 0;
}
#endif
