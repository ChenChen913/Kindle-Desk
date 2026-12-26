#ifndef DESK_AWAKE_H
#define DESK_AWAKE_H
#include <dirent.h>

/* The original display-v1.cfg stays byte compatible with daily-v1 and v2. */
#ifdef CLOCK_HOST_TEST
#define IDLE_PREF "build/test-awake.cfg"
#else
#define IDLE_PREF "/mnt/us/DeskClock/awake-v1.cfg"
#endif
static KeepAwake awake_mode=IN_CLOCK;
static int timer_hold;
static int awake_unsaved, covered;
static long long next_idle_check;
static unsigned resets;
enum { IDLE_DEFAULT, IDLE_SENT, IDLE_WAITING, IDLE_LOW, IDLE_OTHER,
       IDLE_UNAVAILABLE, IDLE_HIDDEN, IDLE_ASLEEP, IDLE_USB };
static int idle_result=IDLE_UNAVAILABLE;

static int load_idle(KeepAwake *value)
{
    int fd=open(IDLE_PREF,O_RDONLY|O_NONBLOCK|O_NOFOLLOW);
    if (fd<0) return errno==ENOENT?0:-1;
    struct stat st;
    char buf[7];
    int valid=!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_size==6 &&
        read(fd,buf,sizeof buf)==6 && !memcmp(buf,"DCA1",4) &&
        buf[4]>='0' && buf[4]<='2' && buf[5]=='\n';
    close(fd);
    if (!valid) return -1;
    *value=(KeepAwake)(buf[4]-'0');
    return 1;
}

static int save_idle(KeepAwake value)
{
    KeepAwake previous=IN_CLOCK;
    int status=load_idle(&previous);
    if (status<0 || value>IN_CLOCK) return 0;
    if (status>0 && previous==value) return 1;
    char name[]=IDLE_PREF ".XXXXXX", data[]="DCA10\n";
    data[4]+=(char)value;
    int fd=mkstemp(name);
    if (fd<0) return 0;
    int ok=write(fd,data,6)==6 && fsync(fd)==0;
    if (close(fd) || !ok || rename(name,IDLE_PREF)) { unlink(name); return 0; }
    return load_idle(&previous)==1 && previous==value;
}

#ifdef CLOCK_HOST_TEST
static int storage_active(void) { return !fixture || fixture->usb; }
static int external_supply(int charging) { return charging==1?1:fixture->online; }
#else
static int storage_active(void)
{
    struct stat st;
    return stat("/mnt/us/DeskClock/clock-preview",&st) || !S_ISREG(st.st_mode);
}

static int supply_field(const char *entry,const char *key,char *out,size_t cap)
{
    char path[384];
    int n=snprintf(path,sizeof path,"/sys/class/power_supply/%s/%s",entry,key);
    if (n<=0 || (size_t)n>=sizeof path) return 0;
    int fd=open(path,O_RDONLY|O_NONBLOCK|O_NOFOLLOW);
    if (fd<0) return 0;
    ssize_t size=read(fd,out,cap-1);
    close(fd);
    if (size<=0) return 0;
    out[size]=0; out[strcspn(out,"\r\n")]=0;
    return 1;
}

/* A full battery may stop charging even though a power supply is online. */
static int external_supply(int charging)
{
    if (charging==1) return 1;
    DIR *dir=opendir("/sys/class/power_supply");
    if (!dir) return charging;
    struct dirent *e;
    int found=charging;
    while ((e=readdir(dir))) {
        char field[48];
        if (e->d_name[0]=='.' || !supply_field(e->d_name,"type",field,sizeof field)) continue;
        if (strncmp(field,"USB",3) && strcmp(field,"Mains")) continue;
        if (!supply_field(e->d_name,"online",field,sizeof field)) continue;
        if (!strcmp(field,"1")) { found=1; break; }
        if (!strcmp(field,"0")) found=0;
    }
    closedir(dir);
    return found;
}
#endif

/* Timer override is temporary. No persistent system inhibit or simulated key. */
static int check_idle(int visible)
{
    if (!visible) return IDLE_HIDDEN;
    if (storage_active()) return IDLE_USB;
    int legacy=legacy_flag();
    if (legacy==1) return IDLE_OTHER;
    if (legacy<0) return IDLE_UNAVAILABLE;
    KeepAwake effective=timer_hold?IN_CLOCK:awake_mode;
    if (effective==FOLLOW_SYSTEM) return IDLE_DEFAULT;
    int hold=property("preventScreenSaver",-1,1);
    if (hold==1) return IDLE_OTHER;
    if (hold<0) return IDLE_UNAVAILABLE;
    int level=property("battLevel",-1,100);
    int online=external_supply(property("isCharging",-1,1));
    if (level<0 || (online<0 && effective==ON_CHARGER)) return IDLE_UNAVAILABLE;
    Session session={.foreground=visible,.external_power=online==1,
        .low_battery=level<=10,.legacy_flag=legacy};
    if (hold_request(effective,session)!=REQUEST_HOLD)
        return session.low_battery?IDLE_LOW:IDLE_WAITING;
    int active=property("state",-1,1);
    if (active!=POWER_ACTIVE) return active<0?IDLE_UNAVAILABLE:IDLE_ASLEEP;
    if (storage_active()) return IDLE_USB;
    if (property("touchScreenSaverTimeout",1,1)!=1) return IDLE_UNAVAILABLE;
    ++resets;
    return IDLE_SENT;
}

static void refresh_idle(long long now,int visible)
{
    if (now<next_idle_check) return;
    next_idle_check=now+60000;
    int previous=idle_result;
    idle_result=check_idle(visible);
    if (previous!=idle_result || (resets==1 && idle_result==IDLE_SENT) || menu==POWER)
        printf("awake mode=%d result=%d renewals=%u saved=%d\n",
               awake_mode,idle_result,resets,!awake_unsaved);
}

static void select_idle(KeepAwake value,long long now)
{
    awake_mode=value;
    awake_unsaved=!save_idle(value);
    next_idle_check=0;
    refresh_idle(now,!covered);
}
#endif
