#ifndef DESK_NOTE_IMPORT_H
#define DESK_NOTE_IMPORT_H

/* Only this explicit entry point reads the inbox. Never log the file contents. */
#define IMPORT_FILE TIMING_PATH "tasks.txt"
enum { IMPORT_LIMIT=16384, B_READY=1, B_MISSING, B_IO, B_BIG, B_ENCODING, B_CHAR,
       B_LENGTH, B_CAPACITY, B_EMPTY, B_REPEAT, B_CHANGED, B_SAVE };
static struct {
    int state,day,line,duplicates,size,picked,mobile;
    unsigned selected;
    NoteList add;
    char raw[IMPORT_LIMIT+1];
} batch;

static int import_read(char *data,int *size)
{
    if (storage_active()) return B_IO;
    int fd=open(IMPORT_FILE,O_RDONLY|O_NONBLOCK|O_NOFOLLOW);
    if (fd<0) return errno==ENOENT?B_MISSING:B_IO;
    struct stat st;
    int status=B_IO;
    if (!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_size>=0) {
        if (st.st_size>IMPORT_LIMIT) status=B_BIG;
        else if (read(fd,data,st.st_size+1)==st.st_size) {
            *size=(int)st.st_size;
            status=B_READY;
        }
    }
    close(fd);
    return status;
}

/* An existing timed preset such as 读书 + 20 分钟 is already on the list. */
static int import_duplicate(const Note *item)
{
    if (note_contains(&sheet,*item) || note_contains(&batch.add,*item)) return 1;
    for (int i=0;i<sheet.count;i++) {
        const Note *row=sheet.rows+i;
        if (row->unit) {
            wchar_t label[24];
            swprintf(label,24,L"%ls%d分钟",note_title(row),note_units[row->unit]);
            if (!wcscmp(item->text,label)) return 1;
        }
    }
    return 0;
}

static int import_parse(void)
{
    const char *p=batch.raw,*end=p+batch.size;
    if (end-p>=3 && !memcmp(p,"\xef\xbb\xbf",3)) p+=3;
    mbstate_t state={0};
    while (p<end) {
        Note row={.kind=NOTE_TEXT};
        int length=0;
        batch.line++;
        while (p<end && *p!='\r' && *p!='\n') {
            wchar_t ch;
            size_t n=mbrtowc(&ch,p,(size_t)(end-p),&state);
            if (n==(size_t)-1 || n==(size_t)-2) return B_ENCODING;
            if (!n) return B_CHAR;
            p+=n;
            if (ch==' ' || ch=='\t' || ch==0x3000) continue;
            if (ch>=0xff10 && ch<=0xff19) ch=ch-0xff10+'0';
            if (!((ch>='0' && ch<='9') || (ch>=0x4e00 && ch<=0x9fff)) || !label_glyph(ch))
                return B_CHAR;
            if (length==NOTE_LIMIT) return B_LENGTH;
            row.text[length++]=ch;
        }
        if (p<end && *p=='\r') p++;
        if (p<end && *p=='\n') p++;
        if (!length) continue;
        if (import_duplicate(&row)) { batch.duplicates++;continue; }
        if (batch.add.count>=NOTE_SLOTS) return B_CAPACITY;
        batch.add.rows[batch.add.count++]=row;
    }
    if (!batch.add.count) return batch.duplicates?B_REPEAT:B_EMPTY;
    /* If there is not enough room the user decides which rows matter. */
    if (batch.add.count+sheet.count<=NOTE_SLOTS) {
        batch.picked=batch.add.count;
        batch.selected=(1u<<batch.picked)-1;
    }
    return B_READY;
}

static void import_preview(void)
{
    memset(&batch,0,sizeof batch);
    batch.day=book_day;
    batch.state=import_read(batch.raw,&batch.size);
    if (batch.state==B_READY) batch.state=import_parse();
    note_status=0;
}

static int import_matches(void)
{
    char data[IMPORT_LIMIT+1];
    int size=0;
    return import_read(data,&size)==B_READY && size==batch.size && !memcmp(data,batch.raw,size);
}

/* Keep the original text after a successful, verified commit. Leave it in
 * place if the volume, source or destination is no longer as expected. */
static int import_archive(void)
{
    char dest[128];
    struct tm day=day_parts(batch.day);
    for (int i=1;i<=99;i++) {
        int n=snprintf(dest,sizeof dest,TIMING_PATH "tasks-%04d%02d%02d-%02d.txt",
                       day.tm_year+1900,day.tm_mon+1,day.tm_mday,i);
        if (n<0 || n>=(int)sizeof dest) return 0;
        struct stat st;
        if (!lstat(dest,&st)) continue;
        if (errno!=ENOENT || !import_matches() || storage_active()) return 0;
        return rename(IMPORT_FILE,dest)==0;
    }
    return 0;
}

static void import_confirm(void)
{
    if (batch.state!=B_READY && batch.state!=B_REPEAT) return;
    if (book_day!=batch.day || (!batch.mobile && !import_matches())) { batch.state=B_CHANGED;return; }
    if (batch.state==B_REPEAT) {
        if (batch.mobile) return;
        NoteList current={0};
        if (read_notes(book_day,&current)!=1 || current.count!=sheet.count ||
            memcmp(current.rows,sheet.rows,sheet.count*sizeof(Note))) { batch.state=B_SAVE;return; }
        if (!import_archive()) { batch.state=B_IO;return; }
        open_day(book_day);
        note_status=5;batch.state=0;
        return;
    }
    NoteList next=sheet;
    if (!batch.picked || next.count+batch.picked>NOTE_SLOTS) return;
    for (int i=0;i<batch.add.count;i++)
        if (batch.selected&(1u<<i)) next.rows[next.count++]=batch.add.rows[i];
    note_save(next);
    if (note_status) { batch.state=B_SAVE;return; }
    note_status=(batch.mobile || batch.picked<batch.add.count || import_archive())?3:4;
    batch.state=0;
}

static void import_help(Obj c,Point s)
{
    double w=s.x,h=s.y;
    label(c,L"从电脑传一份清单",w*.5,h*.26,49);
    label(c,L"常用汉字和数字，每行一项，最多 16 字",w*.5,h*.382,38);
    label(c,L"保存为 UTF-8 文本，放到 Kindle 盘中",w*.5,h*.47,38);
    label(c,L"DeskClock/tasks.txt",w*.5,h*.57,54);
    label(c,L"安全弹出后，选日期再点「电脑导入」",w*.5,h*.718,38);
    label(c,L"原有待办保留，每天合计六项",w*.5,h*.804,38);
}

static Box import_box(Point s,int i)
{
    return (Box){s.x*.052,s.y*(.253+i*.084),s.x*.896,s.y*.08};
}

static void note_choice(Obj c,Point s,int i,const wchar_t *text,int on)
{
    double w=s.x,left=w*.052;
    Box b=import_box(s,i);
    double y=b.y+b.h*.5;
    box_outline(c,(Box){left+10,y-26,52,52},on);
    if (on) {
        ink(c,1);
        line(c,left+20,y,left+33,y+12,6);
        line(c,left+33,y+12,left+52,y-12,6);
        ink(c,0);
    }
    double em=fit_em(text,45,w*.89-110);
    label(c,text,left+94+label_width(text,em)/2,y,em);
    line(c,left,b.y+b.h,w-left,b.y+b.h,1.5);
}

static void import_face(Obj c,Point s)
{
    double w=s.x,h=s.y,left=w*.052;
    wchar_t buf[64];
    struct tm date=day_parts(batch.day);
    label(c,batch.mobile?L"手机导入":L"电脑导入",left+106,h*.087,51);
    swprintf(buf,64,L"%d 年 %d 月 %d 日",date.tm_year+1900,date.tm_mon+1,date.tm_mday);
    label(c,buf,w-left-label_width(buf,37)*.5,h*.087,37);
    line(c,left,h*.148,w-left,h*.148,3);
    int room=NOTE_SLOTS-sheet.count;
    const wchar_t *action=NULL;
    if (batch.state==B_READY && room) {
        if (batch.duplicates)
            swprintf(buf,64,L"已有 %d 项    ·    可加 %d 项    ·    跳过重复 %d 项",sheet.count,room,batch.duplicates);
        else swprintf(buf,64,L"当天已有 %d 项    ·    还可加 %d 项",sheet.count,room);
        picker_label(c,buf,w*.5,h*.203,37,w*.89);
        for (int i=0;i<batch.add.count;i++) {
            note_choice(c,s,i,batch.add.rows[i].text,(batch.selected>>i)&1u);
        }
        if (batch.picked<batch.add.count) {
            const wchar_t *tip=!batch.picked?L"点选要添加的待办":
                batch.picked==room?L"已选满，可取消勾选换一项。原稿保留":L"只添加勾选项，原稿保留";
            if (batch.mobile && batch.picked) tip=L"仅保存勾选项，其他内容不会写入";
            picker_label(c,tip,w*.5,h*.804,33,w*.88);
        }
        swprintf(buf,64,L"添加 %d 项",batch.picked);
        if (batch.picked) action=buf;
    } else if (batch.state==B_REPEAT) {
        label(c,L"没有新待办",w*.5,h*.38,53);
        label(c,L"当天已有全部事项，无需重复添加",w*.5,h*.498,38);
        if (!batch.mobile) {
            label(c,L"归档会给原文件改名，保留原文",w*.5,h*.602,34);
            action=L"归档原稿";
        }
    } else {
        const wchar_t *title=L"暂时无法读取",*tip=L"请检查文件，安全弹出后再试";
        action=L"重新读取";
        switch (batch.state) {
        case B_READY: title=L"当天已有六项";tip=L"请返回清单，换一天再添加";action=NULL;break;
        case B_MISSING: title=L"还没有待导入的文件";tip=L"请把 tasks.txt 放进 Kindle 的 DeskClock 文件夹";break;
        case B_BIG: title=L"文件超过 16 KB";tip=L"请分成较小的清单，每天最多六项";break;
        case B_ENCODING: title=L"文字编码有误";tip=L"请用 UTF-8 编码重新保存";break;
        case B_CHAR: title=L"有不支持的字符";tip=L"请用常用汉字和数字，去掉标点及符号";break;
        case B_LENGTH: title=L"这条待办太长";tip=L"每项最多 16 个字，请缩短后再试";break;
        case B_CAPACITY: title=L"新待办超过六项";tip=L"请在电脑上分成两批";break;
        case B_EMPTY: title=L"文件里没有待办";tip=L"请在电脑上每行写一项";break;
        case B_CHANGED: title=L"文件已变化或不可用";tip=L"请重新读取并核对内容";break;
        case B_SAVE: title=L"请先核对清单";tip=L"返回当天清单确认保存情况";action=NULL;break;
        }
        if (batch.state==B_CHAR || batch.state==B_LENGTH || batch.state==B_ENCODING || batch.state==B_CAPACITY) {
            swprintf(buf,64,L"tasks.txt    ·    第 %d 行",batch.line);
            label(c,buf,w*.5,h*.314,36);
        }
        picker_label(c,title,w*.5,h*.44,51,w*.88);
        picker_label(c,tip,w*.5,h*.568,39,w*.88);
    }
    caption(c,note_box(s,N_ACTION),L"返回清单",!action,42);
    if (action) caption(c,note_box(s,N_SECOND),action,1,42);
}

static int import_input(Point s,Point p)
{
    if (inside_box(p,note_box(s,N_ACTION))) {
        if (batch.mobile) memset(&batch,0,sizeof batch);
        else batch.state=0;
        open_day(book_day);
    }
    else if (inside_box(p,note_box(s,N_SECOND))) {
        if (batch.mobile && batch.state!=B_READY) return 0;
        if (batch.state==B_READY && !batch.picked) return 0;
        if (batch.state==B_READY || batch.state==B_REPEAT) import_confirm();
        else if (batch.state==B_SAVE) return 0;
        else import_preview();
    } else if (batch.state==B_READY) {
        for (int i=0;i<batch.add.count;i++) if (inside_box(p,import_box(s,i))) {
            unsigned bit=1u<<i;
            if (batch.selected&bit) batch.picked--;
            else if (batch.picked+sheet.count<NOTE_SLOTS) batch.picked++;
            else return 0;
            batch.selected^=bit;
            return 1;
        }
        return 0;
    } else return 0;
    return 1;
}
#endif
