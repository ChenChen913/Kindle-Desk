#ifndef DESK_DAILY_MODEL_H
#define DESK_DAILY_MODEL_H
#include <sys/stat.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "daily_calendar.h"
#include "travel.h"

enum { CALENDAR, HANDS, PURE, STACK, FLAPS, MATRIX, PIXEL, MANGA, TECH, FACE_COUNT };
enum { CLOCK_VIEW, GALLERY, POWER, DISPLAY_PREFS, WEATHER_DEMO, TIMER_PAGE, FOCUS_PREFS,
       GOAL_VIEW, GOAL_EDIT, WEATHER_PAGE, NOTES_DAY, NOTES_ADD, NOTES_MONTH, STUDY,
       PLACE_LIST, PLACE_PREVIEW, GEO_PAGE };
static int study_rotation, study_launch;
static int notes_mode,notes_direction;
enum { DAY_ONLY, AUTO_NIGHT, NIGHT_ONLY };
enum { FONT_ROMAN=3, FONT_COUNT };
typedef struct {
    int rotation,face,font,lite,twelve,no_colon,night,icons,scene;
} Settings;
/* An absent scene flag means on. DC2 through DC4 store an explicit choice. */
#define DISPLAY_DEFAULTS { .rotation=CW90, .icons=1, .scene=1 }
static Settings choice=DISPLAY_DEFAULTS;
static int menu, save_error;
static long long dismiss_at;
static unsigned int pressed_at;
static int pressed;

#ifdef CLOCK_HOST_TEST
#define OLD_PREFS "build/test-daily.cfg"
#define V2_PREFS "build/test-display-v2.cfg"
#define V3_PREFS "build/test-display-v3.cfg"
#define PREFS "build/test-display-v4.cfg"
#else
#define OLD_PREFS "/mnt/us/DeskClock/display-v1.cfg"
#define V2_PREFS "/mnt/us/DeskClock/display-v2.cfg"
#define V3_PREFS "/mnt/us/DeskClock/display-v3.cfg"
#define PREFS "/mnt/us/DeskClock/display-v4.cfg"
#endif

/* Short fixed-length record. Invalid input is never interpreted as commands. */
static int load_settings(Settings *out)
{
    /* Only a missing version permits fallback. Keep the previous file for rollback. */
    const char *files[]={OLD_PREFS,V2_PREFS,V3_PREFS,PREFS};
    const char *limits[]={"2121","252111211","282111211","283111211"};
    int version=3,fd;
    for (;;) {
        fd=open(files[version],O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
        if (fd>=0) break;
        if (errno!=ENOENT) return -1;
        if (!version) return 0;
        version--;
    }
    char b[15]={0};
    struct stat st;
    ssize_t n=fstat(fd,&st)==0 && S_ISREG(st.st_mode) ? read(fd,b,sizeof b) : -1;
    close(fd);
    const char *maxima=limits[version];
    if (n!=(version?14:9) || b[0]!='D' || b[1]!='C' || b[2]!='1'+version ||
        b[3]!=' ' || b[n-1]!='\n') return -1;
    const Settings defaults=DISPLAY_DEFAULTS;
    int field[9]={0,0,0,0,0,0,0,defaults.icons,defaults.scene};
    for (int i=0;maxima[i];i++) {
        if (b[i+4]<'0' || b[i+4]>maxima[i]) return -1;
        field[i]=b[i+4]-'0';
    }
    *out=(Settings){field[0],field[1],field[2],field[3],field[4],
                    field[5],field[6],field[7],field[8]};
    return 1;
}

static void save_settings(void)
{
    Settings old;
    int existed=load_settings(&old);
    save_error=1;
    if (existed<0) return;
    char path[]=PREFS ".XXXXXX", buf[16];
    int len=snprintf(buf,sizeof buf,"DC4 %d%d%d%d%d%d%d%d%d\n",choice.rotation,choice.face,
            choice.font,choice.lite,choice.twelve,choice.no_colon,choice.night,choice.icons,choice.scene);
    if (len!=14) return;
    int fd=mkstemp(path);
    if (fd<0) return;
    int ok=write(fd,buf,len)==len && fsync(fd)==0;
    if (close(fd) || !ok || rename(path,PREFS)) { unlink(path); return; }
    save_error=0;
}

static int night_at(int hour)
{
    return choice.night==NIGHT_ONLY || (choice.night==AUTO_NIGHT && (hour==23 || hour<5));
}

static int shown_hour(int h)
{
    return choice.twelve ? (h+11)%12+1 : h;
}

static const wchar_t *period(int h)
{
    return !choice.twelve ? L"" : h<12 ? L"上午" : L"下午";
}

static int civil_time(time_t utc, struct tm *result)
{
    PlaceClock t;
    if (!local_clock(active_place,utc,&t)) return 0;
    *result=t.local;
    /* Use the offset for this instant, including the repeated autumn hour. */
    result->tm_gmtoff=t.offset_minutes*60;
    return 1;
}

static int leap(int y) { return y%4==0 && (y%100!=0 || y%400==0); }

typedef struct { wchar_t date[32], week[8], lunar[48]; int rise,set; } Calendar;
static Calendar calendar_for(const struct tm *t)
{
    const wchar_t *terms_cn[]={L"小寒",L"大寒",L"立春",L"雨水",L"惊蛰",L"春分",L"清明",L"谷雨",
       L"立夏",L"小满",L"芒种",L"夏至",L"小暑",L"大暑",L"立秋",L"处暑",L"白露",L"秋分",
       L"寒露",L"霜降",L"立冬",L"小雪",L"大雪",L"冬至"};
    const wchar_t *month_cn[]={L"正月",L"二月",L"三月",L"四月",L"五月",L"六月",L"七月",L"八月",L"九月",L"十月",L"冬月",L"腊月"};
    int y=t->tm_year+1900, mo=t->tm_mon;
    Calendar cal={0};
    swprintf(cal.date,32,L"%d年%d月%d日",y,mo+1,t->tm_mday);
    swprintf(cal.week,8,L"星期%lc",(wint_t)L"日一二三四五六"[t->tm_wday]);
    int row=t->tm_yday+(leap(y)?365:0);
    if (!travel_sun(active_place,t,row,&cal.rise,&cal.set)) cal.rise=cal.set=active_place?polar_day(here(),row):-1;
    if (!active_place) { wcscpy(cal.lunar,L"未选城市   ·   UTC+08"); return cal; }
    if (here()->zone) {
        wchar_t offset[16];
        zone_label(offset,(int)(t->tm_gmtoff/60));
        swprintf(cal.lunar,48,L"%ls   ·   %ls",here()->name,offset);
        return cal;
    }
    if (y<2023 || y>2051) { wcscpy(cal.lunar,L"北京时间"); return cal; }
    int index=t->tm_yday;
    for (int k=2023;k<y;k++) index+=365+leap(k);
    size_t i=0, count=sizeof months/sizeof months[0];
    while (i+1<count && months[i+1][0]<=index) ++i;
    int a=months[i][1]-4, m=abs(months[i][2]), d=index-months[i][0]+1;
    /* A solar term labels one civil date in the UTC+08 calendar. */
    const wchar_t *solar=L"", *tag=L"";
    for (int slot=mo*2;slot<mo*2+2;slot++)
        if (t->tm_mday==terms[y-2023][slot]) solar=terms_cn[slot];
    if (months[i][2]>0) {
        switch (100*m+d) {
        case 101: tag=L"春节"; break;
        case 115: tag=L"元宵"; break;
        case 505: tag=L"端午"; break;
        case 707: tag=L"七夕"; break;
        case 815: tag=L"中秋"; break;
        case 909: tag=L"重阳"; break;
        case 1208: tag=L"腊八"; break;
        }
        if (m==12 && i+1<count && months[i+1][0]==index+1 && months[i+1][2]==1) tag=L"除夕";
    }
    wchar_t tens=d<=10 ? L'初' : d<20 ? L'十' : d<=29 ? L'廿':L'三';
    if (d==20) tens=L'二';
    swprintf(cal.lunar,48,L"%lc%lc%lc年  %ls%ls%lc%lc%ls%ls%ls%ls",
            (wint_t)L"甲乙丙丁戊己庚辛壬癸"[a%10],(wint_t)L"子丑寅卯辰巳午未申酉戌亥"[a%12],
            (wint_t)L"鼠牛虎兔龙蛇马羊猴鸡狗猪"[a%12],months[i][2]<0 ? L"闰":L"",month_cn[m-1],
            (wint_t)tens,(wint_t)L"十一二三四五六七八九"[d%10],
            *tag?L"   ·   ":L"",tag,*solar?L"   ·   ":L"",solar);
    return cal;
}
#endif
