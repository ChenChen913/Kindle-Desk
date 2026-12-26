#ifndef DESK_STUDY_H
#define DESK_STUDY_H

/* Immutable, local typesetting cache. All reading positions refer to characters,
 * never page numbers, so a turn of the device keeps the passage on screen. */
#include <stdint.h>
#include "guide_index.h"
#include "guide_handoff.h"
#define STUDY_DATA TIMING_PATH "study-v1.dat"
#define STUDY_FILE TIMING_PATH "study-v1.cfg"
#define TOOL_FILE TIMING_PATH "tools-v1.cfg"
#define TOOL_HELP TIMING_PATH "help-v1.dat"
#define STUDY_SIZE_FILE TIMING_PATH "study-size-v1.cfg"
enum { S_HOME, S_READ, S_TOC, S_MARKS, S_HELP, S_GUIDE_INFO, S_NEWS };
enum { S_CLOCK=31, S_TIMER, S_NOTES, S_GUIDE, S_ROTATE,
       S_EXIT, S_RETURN, S_INDEX, S_SELECT, S_PREV, S_NEXT, S_SIZE, S_READ_ROTATE,
       S_QUICK, S_LEAVE, S_BRIEF, S_ROW=60 };
enum { S_FIRST_HELP=102, S_SECTIONS=S_FIRST_HELP+GUIDE_TOPICS, S_MAX_MARKS=64, S_CELL=46 };
typedef struct {
    char magic[8];
    uint32_t count,offset[S_SECTIONS+1];
    uint16_t text[];
} StudyData;
typedef struct {
    uint32_t magic,rotation,position,count;
    struct { uint32_t start,length; } marks[S_MAX_MARKS];
} StudyPrefs;
static struct {
    StudyData *data;
    StudyPrefs pref;
    int view,section,selecting,group,warn,readonly,dirty,help_only;
    int lines,page,cols,rows,em,turns;
    int size,size_dirty,size_readonly,size_warn;
    uint32_t anchor;
    uint32_t starts[32001];
} study;

#include "news_ui.h"

static int study_valid(StudyData *d,size_t n)
{
    if (n<sizeof *d || memcmp(d->magic,study.help_only?"DSHELP01":"DSBOOK01",8) || d->count>8192 || !d->count || d->offset[0]) return 0;
    int first=study.help_only?S_FIRST_HELP:0;
    for (int i=0;i<=first;i++) if (d->offset[i]) return 0;
    for (int i=first;i<S_SECTIONS;i++) {
        if (d->offset[i]>=d->offset[i+1] || d->offset[i+1]-d->offset[i]>32000) return 0;
    }
    uint32_t size=d->offset[S_SECTIONS];
    if (sizeof *d+2*size+S_CELL*S_CELL*d->count!=n) return 0;
    for (uint32_t i=0;i<size;i++) {
        uint16_t glyph=d->text[i]&0x3fff;
        if (glyph>d->count || (!glyph && d->text[i])) return 0;
    }
    return 1;
}

static int study_prefs_valid(StudyPrefs *p)
{
    const uint32_t *off=study.data->offset;
    if (p->magic!=0x53543101 || p->rotation>2 || p->position>=off[S_FIRST_HELP] ||
        p->count>S_MAX_MARKS) return 0;
    for (unsigned i=0;i<p->count;i++) {
        unsigned start=p->marks[i].start, len=p->marks[i].length;
        if (!len || len>29 || start>=off[S_FIRST_HELP] || start+len>off[S_FIRST_HELP]) return 0;
    }
    return 1;
}

static void study_load(int help_only)
{
    menu=STUDY;
    memset(&study,0,sizeof study);
    study_launch=study_rotation=0;
    study.help_only=help_only;
    if (help_only) {
        /* Keep tool settings independent of the legacy reader. Its old
         * rotation and size are read once as defaults, never rewritten. */
        char b[sizeof(StudyPrefs)+1];
        int state=read_record(TOOL_FILE,b,3);
        if (state==1 && b[0]>='0' && b[0]<='2' && b[1]>='0' && b[1]<='2' && b[2]=='\n') {
            study_rotation=b[0]-'0';
            study.size=b[1]-'0';
        } else if (!state) {
            StudyPrefs old;
            if (read_record(STUDY_FILE,b,sizeof old)==1) {
                memcpy(&old,b,sizeof old);
                if (old.magic==0x53543101 && old.rotation<=2) study_rotation=old.rotation;
            }
            if (read_record(STUDY_SIZE_FILE,b,2)==1 && b[0]>='0' && b[0]<='2' && b[1]=='\n')
                study.size=b[0]-'0';
        } else study.readonly=study.warn=1;
        study.pref.rotation=study_rotation;
    }
    int fd=open(help_only?TOOL_HELP:STUDY_DATA,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if (fd<0) return;
    struct stat st;
    if (!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_size>=(off_t)sizeof(StudyData) && st.st_size<=24*1024*1024) {
        size_t len=(size_t)st.st_size, done=0;
        StudyData *data=malloc(len);
        while (data && done<len) {
            ssize_t n=read(fd,(char *)data+done,len-done);
            if (n<0 && errno==EINTR) continue;
            if (n<=0) break;
            done+=(size_t)n;
        }
        if (done==len && study_valid(data,len)) study.data=data;
        else free(data);
    }
    close(fd);
    if (!study.data) return;
    if (help_only) { puts("tools=ready");return; }
    study.pref=(StudyPrefs){.magic=0x53543101,.position=study.data->offset[1]};
    char buf[sizeof(StudyPrefs)+1];
    int ok=read_record(STUDY_FILE,buf,sizeof(StudyPrefs));
    StudyPrefs p;
    if (ok==1) memcpy(&p,buf,sizeof p);
    if (ok==1 && study_prefs_valid(&p)) study.pref=p;
    else if (ok) study.readonly=study.warn=1;
    study_rotation=(int)study.pref.rotation;
    ok=read_record(STUDY_SIZE_FILE,buf,2);
    if (ok==1 && buf[0]>='0' && buf[0]<='2' && buf[1]=='\n') study.size=buf[0]-'0';
    else if (ok) study.size_warn=study.size_readonly=1;
    puts("study=ready");
}

static void study_open(void) { study_load(1); }

static void study_save(void)
{
    if (study.help_only) {
        if (!study.dirty && !study.size_dirty) return;
        char data[3]={(char)('0'+study_rotation),(char)('0'+study.size),'\n'};
        study.warn=study.readonly || storage_active() || !write_record(TOOL_FILE,data,sizeof data);
        if (!study.warn) study.dirty=study.size_dirty=0;
        else puts("tools=settings-unavailable");
        return;
    }
    if (!study.data) return;
    if (study.size_dirty) {
        char data[2]={(char)('0'+study.size),'\n'};
        study.size_warn=study.size_readonly || storage_active() || !write_record(STUDY_SIZE_FILE,data,2);
        if (!study.size_warn) study.size_dirty=0;
        else puts("study=size-save-unavailable");
    }
    if (!study.dirty) return;
    study.warn=study.readonly || !study_prefs_valid(&study.pref) || storage_active() ||
        !write_record(STUDY_FILE,(const char *)&study.pref,sizeof study.pref);
    if (!study.warn) {
        study.dirty=study.turns=0;
        puts("study=saved");
    }
    else puts("study=save-unavailable");
}

static void study_close(void)
{
    news_stop();
    study_save();
    free(study.data);
    study.data=NULL;
}

static int study_section(uint32_t pos)
{
    int i=0;
    while (i+1<S_SECTIONS && pos>=study.data->offset[i+1]) i++;
    return i;
}

static void study_layout(Point s,uint32_t pos)
{
    StudyData *d=study.data;
    int section=study_section(pos);
    study.section=section;
    study.view=S_READ;
    study.selecting=0;
    /* Keep old line lengths at the smallest size for v19 excerpt compatibility. */
    static const int sizes[]={S_CELL,54,60};
    study.em=sizes[study.size];
    study.cols=(s.x-104)/study.em;
    if (study.cols<1) study.cols=1;
    if (study.cols>29) study.cols=29;
    study.rows=(s.y-326)/(62+11*study.size);
    if (study.rows<1) study.rows=1;
    study.anchor=pos;
    study.lines=study.page=0;
    uint32_t end=d->offset[section+1], at=d->offset[section];
    while (at<end) {
        if (at<=pos) study.page=study.lines/study.rows;
        study.starts[study.lines++]=at;
        uint32_t start=at;
        while (at<end && d->text[at] && at-start<(unsigned)study.cols) at++;
        if (at<end && !d->text[at]) ++at;
        else if (at<end) {
            while (at>start+1 && ((d->text[at]&0x8000) || (d->text[at-1]&0x4000))) --at;
        }
    }
    study.starts[study.lines]=end;
    if (section<S_FIRST_HELP && study.pref.position!=pos) {
        study.pref.position=pos;
        study.dirty=1;
    }
}

static uint32_t study_line_end(int line)
{
    uint32_t end=study.starts[line+1];
    if (!study.data->text[end-1]) --end;
    return end;
}

static void study_toggle(int line,int column)
{
    StudyPrefs *p=&study.pref;
    uint32_t at=study.starts[line],end=study_line_end(line);
    if (at>=end) return;
    /* Reflow can put two old underlines on the same row. A tap in the
     * unmarked gap must never erase the first one. */
    int i=-1;
    for (unsigned k=0;k<p->count;k++) {
        uint32_t a=p->marks[k].start,b=a+p->marks[k].length;
        if (b<=at || a>=end) continue;
        if (column>=0 && at+column<end && at+column>=a && at+column<b) {
            i=(int)k;
            break;
        }
        i=-2;
    }
    if (i==-2) return;
    if (i>=0) {
        --p->count;
        memmove(p->marks+i,p->marks+i+1,(p->count-i)*sizeof p->marks[0]);
        memset(p->marks+p->count,0,sizeof p->marks[0]);
    } else if (p->count<S_MAX_MARKS) {
        p->marks[p->count].start=at;
        p->marks[p->count++].length=end-at;
        study.anchor=p->position=at;
    } else return;
    study.dirty=1;
    study_save();
}

/* Only a single line of rasterized type needs a scratch surface. */
static void study_line(Obj c,uint32_t start,uint32_t limit,double x,double y,double size)
{
    StudyData *d=study.data;
    uint32_t end=start;
    while (end<limit && end<d->offset[S_SECTIONS] && d->text[end] && end-start<29) ++end;
    if (end==start) return;
    /* Enlarge the original glyph masks with bilinear sampling. The v19
     * atlas stays usable and no additional page-sized buffer is required. */
    int cell=size>S_CELL?(int)size:S_CELL;
    int width=(int)(end-start)*cell;
    plutovg_surface_t *row=plutovg_surface_create(width,cell);
    if (!row) return;
    int stride=plutovg_surface_get_stride(row);
    unsigned char *dst=plutovg_surface_get_data(row);
    const unsigned char *atlas=(const unsigned char *)(d->text+d->offset[S_SECTIONS]);
    int index[cell],weight[cell];
    for (int k=0;k<cell;k++) {
        int pos=((2*k+1)*S_CELL*128)/cell-128;
        if (pos<0) pos=0;
        if (pos>=(S_CELL-1)*256) { index[k]=S_CELL-2; weight[k]=256; }
        else { index[k]=pos/256; weight[k]=pos%256; }
    }
    for (unsigned i=start;i<end;i++) {
        int glyph=(d->text[i]&0x3fff)-1;
        const unsigned char *src=atlas+glyph*S_CELL*S_CELL;
        for (int j=0;j<cell;j++) {
            unsigned char *out=dst+j*stride+(i-start)*cell*4;
            for (int k=0;k<cell;k++,out+=4) {
                int alpha;
                if (cell==S_CELL) alpha=src[j*S_CELL+k];
                else {
                    const unsigned char *p=src+index[j]*S_CELL+index[k];
                    int u=weight[k],v=weight[j];
                    int a=(256-u)*p[0]+u*p[1], b=(256-u)*p[S_CELL]+u*p[S_CELL+1];
                    alpha=((256-v)*a+v*b+32768)/65536;
                }
                out[0]=out[1]=out[2]=dark_frame?alpha:255-alpha;
                out[3]=255;
            }
        }
    }
    cairo_save(c);
    cairo_translate(c,x,y);
    cairo_scale(c,size/cell,size/cell);
    plutovg_canvas_set_texture(c,row,PLUTOVG_TEXTURE_TYPE_PLAIN,1,NULL);
    plutovg_canvas_rect(c,0,0,width,cell);
    cairo_fill(c);
    cairo_restore(c);
    plutovg_surface_destroy(row);
}

static Box study_box(Point s,int id)
{
    double side=52,w=s.x-2*side,h=s.y;
    if (id==S_EXIT || id==S_SELECT) return (Box){s.x-side-186,38,186,90};
    if (id==S_ROTATE || id==S_INDEX) return (Box){s.x-side-394,38,186,90};
    if (id==S_RETURN) return (Box){side,38,172,90};
    if (id==S_LEAVE || id==S_QUICK)
        return (Box){(s.x-650)/2,h*.55+(id==S_QUICK?144:0),650,112};
    if (id==S_SIZE) return (Box){side+224,h-129,146,86};
    if (id==S_READ_ROTATE) return (Box){s.x-side-370,h-129,146,86};
    if (id==S_BRIEF) return (Box){side,h-(s.x>s.y?202:252),w,s.x>s.y?142:192};
    if (id>=S_CLOCK && id<=S_GUIDE) {
        int n=id-S_CLOCK;
        double gap=30,top=s.x>s.y?320:452,bw=(w-gap)/2,bh=(h-top-2*gap-(s.x>s.y?202:252))/2;
        return (Box){side+(n%2)*(bw+gap),top+(n/2)*(bh+gap),bw,bh};
    }
    if (id==S_PREV || id==S_NEXT) return (Box){id==S_PREV?side:s.x-side-204,h-129,204,86};
    if (id>=S_ROW) {
        int rows=10;
        if (study.view==S_HELP)
            rows=study.group?(int)guide_chapters[study.group-1].count:GUIDE_CHAPTERS;
        double rh=(h-333)/(rows<6?6:rows);
        return (Box){side,167+(id-S_ROW)*rh,w,rh};
    }
    return (Box){0};
}

static void study_icon(Obj c,int id,double x,double y)
{
    cairo_save(c);cairo_translate(c,x,y);
    if (id==S_CLOCK || id==S_TIMER) {
        cairo_arc(c,0,1,36,0,2*pi);cairo_set_line_width(c,5);cairo_stroke(c);
        if (id==S_TIMER) {line(c,-12,-44,12,-44,6);line(c,0,2,17,-17,5);}
        else {line(c,0,2,0,-22,5);line(c,0,2,18,11,5);}
        dot(c,0,2,4);
    } else if (id==S_NOTES) {
        plutovg_canvas_rect(c,-31,-35,62,72);cairo_set_line_width(c,5);cairo_stroke(c);
        line(c,-18,-3,-4,11,5);line(c,-4,11,19,-15,5);
    } else if (id==S_BRIEF) {
        plutovg_canvas_rect(c,-36,-32,72,64);cairo_set_line_width(c,5);cairo_stroke(c);
        line(c,-22,-15,22,-15,6);line(c,-22,1,22,1,4);line(c,-22,16,7,16,4);
    } else {
        for(int i=-1;i<=1;i+=2) {
            cairo_move_to(c,0,-27);cairo_line_to(c,39*i,-34);cairo_line_to(c,39*i,26);
            cairo_line_to(c,0,34);cairo_close_path(c);cairo_set_line_width(c,4);cairo_stroke(c);
        }
    }
    cairo_restore(c);
}

static void study_home(Obj c,Point s,const struct tm *t)
{
    int wide=s.x>s.y;
    wchar_t msg[64];
    label(c,L"日用工具",171,82,56);
    if (study.warn && study.help_only) label(c,L"设置未保存",445,83,32);
    caption(c,study_box(s,S_ROTATE),L"转屏",0,39);
    caption(c,study_box(s,S_EXIT),L"退出",0,39);
    line(c,52,163,s.x-52,163,3);
    swprintf(msg,64,L"%ls%02d:%02d",period(t->tm_hour),shown_hour(t->tm_hour),t->tm_min);
    label(c,msg,wide?s.x*.32:s.x*.5,wide?243:272,wide?86:120);
    swprintf(msg,64,L"%d 月 %d 日    星期%lc",t->tm_mon+1,t->tm_mday,(wint_t)L"日一二三四五六"[t->tm_wday]);
    label(c,msg,wide?s.x*.677:s.x*.5,wide?246:390,42);
    Box brief=study_box(s,S_BRIEF);
    box_outline(c,brief,0);
    study_icon(c,S_BRIEF,s.x*.5-196,brief.y+brief.h*.5);
    label(c,L"每日 AI 资讯",s.x*.5+60,brief.y+brief.h*.5,56);
    const wchar_t *tools[]={L"桌面时钟",L"专注计时",L"每日手记",L"图文指南"};
    for (int id=S_CLOCK;id<=S_GUIDE;id++) {
        Box b=study_box(s,id);
        box_outline(c,b,0);
        double x=b.x+b.w*(wide?.61:.5);
        cairo_save(c);
        cairo_translate(c,b.x+b.w*(wide?.233:.5),b.y+b.h*(wide?.50:.347));
        cairo_scale(c,1.55,1.55);
        study_icon(c,id,0,0);
        cairo_restore(c);
        label(c,tools[id-S_CLOCK],x,b.y+b.h*(wide?.50:.701),wide?60:57);
    }
}

static int study_groups(void)
{
    if (study.view==S_TOC) return 10;
    if (study.view==S_MARKS) return study.pref.count?(study.pref.count+9)/10:1;
    return 1;
}

static int guide_group(int topic)
{
    for (int i=1;i<GUIDE_CHAPTERS;i++)
        if (topic<(int)guide_chapters[i].first) return i;
    return GUIDE_CHAPTERS;
}

/* Group zero is the overview. A chapter and its links always fit on one page. */
static void study_guide(Obj c,Point s)
{
    int g=study.group-1;
    int rows=g<0?GUIDE_CHAPTERS:(int)guide_chapters[g].count;
    label(c,g<0?L"纯文字速查":guide_chapters[g].title,s.x*.5,83,48);
    if (g>=0) caption(c,study_box(s,S_EXIT),L"总目录",0,37);
    for (int i=0;i<rows;i++) {
        int topic=g<0?0:(int)guide_chapters[g].first+i;
        const wchar_t *title=g<0?guide_chapters[i].title:guide_topics[topic].title;
        const wchar_t *hint=g<0?guide_chapters[i].hint:guide_topics[topic].hint;
        Box b=study_box(s,S_ROW+i);
        double y=b.y+b.h*.5,x=b.x+b.w-35;
        wchar_t number[8];
        swprintf(number,8,L"%02d",i+1);
        label(c,number,b.x+41,y,32);
        double em=fit_em(title,43,b.w*.4);
        label(c,title,b.x+105+label_width(title,em)*.5,y,em);
        em=fit_em(hint,33,b.w*.39);
        label(c,hint,b.x+b.w*.53+label_width(hint,em)*.5,y,em);
        line(c,x-7,y-13,x+6,y,3);line(c,x-7,y+13,x+6,y,3);
        line(c,b.x,b.y+b.h,b.x+b.w,b.y+b.h,1.5);
    }
}

static void study_face(Obj c,Point s,const struct tm *t)
{
    if (study.view==S_NEWS) {news_face(c,s);return;}
    if (study.view==S_HOME) {study_home(c,s,t); return;}
    wchar_t msg[64];
    int read=study.view==S_READ, help=study.section>=S_FIRST_HELP;
    int chapter=study.section;
    int marks=study.view==S_MARKS;
    int group=study.group,total=study_groups();
    caption(c,study_box(s,S_RETURN),L"工具",0,38);
    line(c,52,151,s.x-52,151,3);
    if (study.view==S_GUIDE_INFO) {
        label(c,L"图文指南",s.x*.5,83,48);
        study_icon(c,S_GUIDE,s.x*.5,s.y*.266);
        label(c,L"暂时无法直接打开",s.x*.5,s.y*.366,52);
        label(c,L"退出工具后，请在图书馆点《使用指南》。",s.x*.5,s.y*.451,40);
        caption(c,study_box(s,S_LEAVE),L"退出工具",1,42);
        if (study.data) caption(c,study_box(s,S_QUICK),L"纯文字速查",0,40);
        return;
    }
    if (study.view==S_HELP) { study_guide(c,s); return; }
    if (read) {
        if (help) {
            int g=guide_group(chapter-S_FIRST_HELP)-1;
            swprintf(msg,64,L"%ls  %02d",guide_chapters[g].title,chapter-S_FIRST_HELP+1-(int)guide_chapters[g].first);
        }
        else if (chapter==0 || chapter==101) swprintf(msg,64,L"出版与许可");
        else swprintf(msg,64,L"第 %d 回",chapter);
        label(c,msg,411,83,help?fit_em(msg,40,322):40);
        caption(c,study_box(s,S_INDEX),help?L"本章":L"选回",0,38);
        if (help) caption(c,study_box(s,S_SELECT),L"总目录",0,38);
        if (!help) caption(c,study_box(s,S_SELECT),study.selecting?L"取消":L"摘一行",study.selecting,38);
        int em=study.em;
        double rh=(s.y-326.0)/study.rows,x=(s.x-study.cols*em)*.5;
        group=study.page;
        total=(study.lines+study.rows-1)/study.rows;
        for (int i=0;i<study.rows;i++) {
            int row=group*study.rows+i;
            if (row>=study.lines) break;
            uint32_t at=study.starts[row],end=study_line_end(row);
            double y=164+i*rh+(rh-em)/2;
            study_line(c,at,end,x,y,em);
            if (study.anchor>=at && study.anchor<study.starts[row+1] && i)
                line(c,x-20,y+5,x-20,y+em-5,5);
            for (unsigned k=0;k<study.pref.count;k++) {
                uint32_t first=study.pref.marks[k].start,last=first+study.pref.marks[k].length;
                if (first<end && last>at)
                    line(c,x+em*(first>at?first-at:0),y+em+3,x+em*((last<end?last:end)-at),y+em+3,3);
            }
        }
    } else {
        label(c,marks?L"我的摘录":L"西游记   ·   选回",s.x*.5,82,46);
        if (study.view==S_TOC) caption(c,study_box(s,S_EXIT),L"出版",0,37);
        if (marks && !study.pref.count) {
            label(c,L"还没有摘录",s.x*.5,s.y*.4,54);
            label(c,L"读书时点「摘一行」，再点正文中的一行。",s.x*.5,s.y*.53,37);
        }
        for (int i=0;i<10;i++) {
            int n=10*group+i;
            Box b=study_box(s,S_ROW+i);
            int sec=n+1;
            uint32_t start,end;
            if (marks) {
                if (n>=(int)study.pref.count) break;
                int idx=(int)study.pref.count-1-n;
                start=study.pref.marks[idx].start;
                end=start+study.pref.marks[idx].length;
                sec=study_section(start);
            } else {
                start=study.data->offset[sec];
                end=study.data->offset[sec+1];
            }
            swprintf(msg,64,L"%02d",marks?sec:n+1);
            label(c,msg,b.x+49,b.y+b.h/2,31);
            int limit=s.x>s.y?29:23;
            if (end>start+limit) end=start+limit;
            double em=s.x>s.y?39:36;
            study_line(c,start,end,b.x+115,b.y+(b.h-em)*.5,em);
            line(c,b.x,b.y+b.h,b.x+b.w,b.y+b.h,1.5);
        }
    }
    int first=help?S_FIRST_HELP:0,last=help?S_SECTIONS-1:101;
    if (group || (read && chapter>first))
        caption(c,study_box(s,S_PREV),group?L"上一页":help?L"上一节":L"上一回",0,36);
    if (group+1<total || (read && chapter<last))
        caption(c,study_box(s,S_NEXT),group+1<total?L"下一页":help?L"下一节":L"下一回",0,36);
    swprintf(msg,64,L"%d  /  %d",group+1,total);
    const wchar_t *foot=study.selecting?(study.pref.count==S_MAX_MARKS?L"已满，点划线可撤销":L"点一行保存或撤销"):msg;
    if (read && !study.selecting) {
        caption(c,study_box(s,S_SIZE),L"字号",0,36);
        caption(c,study_box(s,S_READ_ROTATE),L"转屏",0,36);
    }
    if (study.warn || study.size_warn) foot=study.help_only?L"设置未保存":study.warn?L"进度未保存":L"字号未保存";
    label(c,foot,s.x*.5,s.y-86,read && !study.selecting?30:35);
}

static void study_turn(Point s,int delta)
{
    if (study.view!=S_READ) {
        int n=study.group+delta;
        if (n>=0 && n<study_groups()) study.group=n;
        return;
    }
    int next=study.page+delta,sec=study.section;
    if (next>=0 && next*study.rows<study.lines) study.page=next;
    else {
        if (sec+delta<0 || sec+delta>=S_SECTIONS || (sec<S_FIRST_HELP)!=(sec+delta<S_FIRST_HELP)) return;
        study_layout(s,delta>0?study.data->offset[sec+1]:study.data->offset[sec]-1);
    }
    study.anchor=study.starts[study.page*study.rows];
    if (study.section<S_FIRST_HELP) {
        study.pref.position=study.anchor;
        study.dirty=1;
        if (++study.turns>=5 || sec!=study.section) {
            study.turns=0;
            study_save();
        }
    }
}

/* 2 requests a clean window close. Only the three explicit tool selections
 * produce a launcher exit code. A long press or system close launches nothing. */
static int study_input(Point s,Point p)
{
    if (study.view==S_NEWS) return news_input(s,p);
    if (study.view==S_HOME) {
        if (inside_box(p,study_box(s,S_EXIT))) return 2;
        if (inside_box(p,study_box(s,S_ROTATE))) {
            study_rotation=(study_rotation+1)%3;
            study.pref.rotation=study_rotation;
            study.dirty=1;
            return 1;
        }
        for (int i=S_CLOCK;i<=S_NOTES;i++) {
            if (inside_box(p,study_box(s,i))) {study_launch=i; return 2;}
        }
        if (inside_box(p,study_box(s,S_BRIEF))) {
            study.view=S_NEWS;
            news.tab=N_HOT;
            news.article=-1;
            news.qr=news.page=0;
            news_start(0);
            return 1;
        }
        if (inside_box(p,study_box(s,S_GUIDE))) {
            puts("guide=tap");
            if (guide_available()) {
                study_launch=S_GUIDE;
                return 2;
            }
            puts("guide=unavailable");
            study.view=S_GUIDE_INFO;
            return 1;
        }
        return 0;
    }
    if (inside_box(p,study_box(s,S_RETURN))) {
        study.selecting=study.group=0;
        study.view=S_HOME;
        study_save();
        return 1;
    }
    if (study.view==S_GUIDE_INFO) {
        if (inside_box(p,study_box(s,S_LEAVE))) return 2;
        if (!study.data || !inside_box(p,study_box(s,S_QUICK))) return 0;
        study.view=S_HELP;
        study.group=0;
        return 1;
    }
    if (study.view==S_HELP) {
        int g=study.group-1;
        if (g>=0 && inside_box(p,study_box(s,S_EXIT))) { study.group=0;return 1; }
        int rows=g<0?GUIDE_CHAPTERS:(int)guide_chapters[g].count;
        for (int i=0;i<rows;i++) if (inside_box(p,study_box(s,S_ROW+i))) {
            if (g<0) study.group=i+1;
            else study_layout(s,study.data->offset[S_FIRST_HELP+guide_chapters[g].first+i]);
            return 1;
        }
        return 0;
    }
    if (study.view==S_READ) {
        int help=study.section>=S_FIRST_HELP;
        if (!study.selecting && inside_box(p,study_box(s,S_SIZE))) {
            study.size=(study.size+1)%3;
            study.size_dirty=1;
            study_layout(s,study.anchor);
            study_save();
            return 1;
        }
        if (!study.selecting && inside_box(p,study_box(s,S_READ_ROTATE))) {
            study_rotation=(study_rotation+1)%3;
            study.pref.rotation=study_rotation;
            study.dirty=1;
            if ((s.x<s.y)!=(study_rotation==PORTRAIT)) s=(Point){s.y,s.x};
            study_layout(s,study.anchor);
            study_save();
            return 1;
        }
        int overview=help && inside_box(p,study_box(s,S_SELECT));
        if (overview || inside_box(p,study_box(s,S_INDEX))) {
            study.view=help?S_HELP:S_TOC;
            study.selecting=0;
            study.group=help?(overview?0:guide_group(study.section-S_FIRST_HELP)):
                study.section>0 && study.section<=100?(study.section-1)/10:0;
            return 1;
        }
        if (!help && inside_box(p,study_box(s,S_SELECT))) {
            study.selecting=!study.selecting;return 1;
        }
        if (p.y>=164 && p.y<s.y-162) {
            if (study.selecting) {
                int row=study.page*study.rows+(p.y-164)*study.rows/(s.y-326);
                int x=p.x-(s.x-study.cols*study.em)/2;
                if (row<study.lines) study_toggle(row,x<0?-1:x/study.em);
                study.selecting=0;
            } else study_turn(s,p.x<s.x/2?-1:1);
            return 1;
        }
    } else {
        if (study.view==S_TOC && inside_box(p,study_box(s,S_EXIT))) {
            study_layout(s,0); return 1;
        }
        for (int i=0;i<10;i++) if (inside_box(p,study_box(s,S_ROW+i))) {
            int n=study.group*10+i;
            if (study.view==S_MARKS) {
                if (n>=(int)study.pref.count) return 0;
                study_layout(s,study.pref.marks[study.pref.count-1-n].start);
            } else study_layout(s,study.data->offset[n+1]);
            return 1;
        }
    }
    if (inside_box(p,study_box(s,S_NEXT))) study_turn(s,1);
    else if (inside_box(p,study_box(s,S_PREV))) study_turn(s,-1);
    else return 0;
    study.selecting=0;
    return 1;
}
#endif
