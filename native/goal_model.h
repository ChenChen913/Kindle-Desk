#ifndef DESK_GOAL_MODEL_H
#define DESK_GOAL_MODEL_H

#define GOAL_FILE TIMING_PATH "goal-v1.cfg"
enum { GOAL_YEAR, GOAL_MONTH, GOAL_DAY, GOAL_HOUR, GOAL_MINUTE, GOAL_FIELDS };
enum { GOAL_NONE, GOAL_CUSTOM, GOAL_EXAM, GOAL_BIRTHDAY, GOAL_LABELS };
typedef struct { int label, field[GOAL_FIELDS]; } Goal;
static const int goal_min[]={2000,1,1,0,0}, goal_max[]={2099,12,31,23,59};

/* A date-only DG2 record has no associated UTC instant. Its internal
 * sentinel is never accepted in a DG1 timestamp. */
static int calendar_goal(Goal g) { return g.label && g.field[GOAL_HOUR]==-1; }

static int goal_valid(Goal g)
{
    if (!g.label) {
        for (int i=0;i<GOAL_FIELDS;i++) if (g.field[i]) return 0;
        return 1;
    }
    if (g.label<1 || g.label>=GOAL_LABELS) return 0;
    if (calendar_goal(g)) {
        if (g.field[GOAL_MINUTE]) return 0;
        g.field[GOAL_HOUR]=0;
    }
    for (int i=0;i<GOAL_FIELDS;i++)
        if (g.field[i]<goal_min[i] || g.field[i]>goal_max[i]) return 0;
    int month=g.field[GOAL_MONTH];
    static const int days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    return g.field[GOAL_DAY]<=days[month-1]+(month==2 && leap(g.field[GOAL_YEAR]));
}

/* DG1 is always stored as UTC+8, independent of the current display. */
static long long goal_epoch(Goal g)
{
    static const int before[]={0,31,59,90,120,151,181,212,243,273,304,334};
    int year=g.field[GOAL_YEAR],month=g.field[GOAL_MONTH];
    long long days=before[month-1]+g.field[GOAL_DAY]-1+(month>2 && leap(year));
    for (int y=1970;y<year;y++) days+=365+leap(y);
    return ((days*24+g.field[GOAL_HOUR]-8)*60+g.field[GOAL_MINUTE])*60;
}

static Goal goal_at(Goal g,unsigned id,long long epoch)
{
    PlaceClock t;
    if (!g.label || !local_clock(id,epoch,&t)) return g;
    struct tm v=t.local;
    return (Goal){g.label,{1900+v.tm_year,1+v.tm_mon,v.tm_mday,v.tm_hour,v.tm_min}};
}

static Goal goal_local(Goal g)
{
    return g.label && !calendar_goal(g)?goal_at(g,active_place,goal_epoch(g)):g;
}

/* A local minute can occur zero or two times. Never silently choose an
 * instant for an ambiguous entry. Existing DG1 values remain exact. */
enum { GOAL_OK, GOAL_DATE, GOAL_GAP, GOAL_FOLD, GOAL_RANGE };
static int goal_resolve(Goal local,Goal *stored)
{
    if (!local.label || !goal_valid(local)) return GOAL_DATE;
    if (calendar_goal(local) || !here()->zone) { *stored=local;return GOAL_OK; }
    long long civil=goal_epoch(local)+28800;
    struct ZoneSpan span=zone_spans[here()->zone];
    long long found=0;
    for (unsigned n=0;n<span.length;n++) {
        unsigned i=span.first+n;
        long long t=civil-zone_steps[i].minutes*60;
        long long next=n+1<span.length?zone_steps[i+1].start:ZONE_END;
        if (t<zone_steps[i].start || t>=next) continue;
        if (found) return GOAL_FOLD;
        found=t;
    }
    if (!found) return GOAL_GAP;
    *stored=goal_at(local,0,found);
    return goal_valid(*stored)?GOAL_OK:GOAL_RANGE;
}

/* DG1 <label> YYYYMMDDHHMM LF. A cleared record has 13 zero digits. */
enum { GOAL_BYTES=19 };
static int goal_read(Goal *out)
{
    char b[GOAL_BYTES+1];
    int status=read_record(GOAL_FILE,b,GOAL_BYTES);
    if (status!=1) return status;
    int date=!memcmp(b,"DG2 ",4);
    if ((!date && memcmp(b,"DG1 ",4)) || b[5]!=' ' || b[18]!='\n') return -1;
    Goal g={.label=(int)timer_decimal(b+4,1)};
    g.field[0]=(int)timer_decimal(b+6,4);
    for (int i=1;i<GOAL_FIELDS;i++) g.field[i]=(int)timer_decimal(b+8+i*2,2);
    if (date) {
        if (!g.label || memcmp(b+14,"0000",4)) return -1;
        g.field[GOAL_HOUR]=-1;
    } else if (calendar_goal(g)) return -1;
    if (!goal_valid(g)) return -1;
    *out=g;
    return 1;
}

static int goal_write(Goal g)
{
    Goal old;
    if (storage_active() || !goal_valid(g) || goal_read(&old)<0) return 0;
    char buf[GOAL_BYTES+1];
    int date=calendar_goal(g);
    if (date) g.field[GOAL_HOUR]=0;
    int n=snprintf(buf,sizeof buf,"DG%d %d %04d%02d%02d%02d%02d\n",date?2:1,
            g.label,g.field[0],g.field[1],g.field[2],g.field[3],g.field[4]);
    return n==GOAL_BYTES && write_record(GOAL_FILE,buf,n);
}
#endif
