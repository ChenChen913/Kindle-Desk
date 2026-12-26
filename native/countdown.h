#ifndef DESK_COUNTDOWN_H
#define DESK_COUNTDOWN_H

/* Milliseconds. A running countdown has a deadline, a paused one only a
 * duration. Never use the number of event-loop iterations as elapsed time. */
enum { TIMER_READY, TIMER_RUNNING, TIMER_PAUSED, TIMER_FINISHED };
enum { TIMER_MAX_MINUTES=99, ONE_MINUTE=60000 };
typedef struct {
    int state, minutes, watch;
    /* For a stopwatch these are the start of the current segment and
       elapsed time in prior segments. A stopwatch never has an alarm. */
    long long due_utc, paused_ms;
    long long due_boot; /* process local, zero if CLOCK_BOOTTIME is unavailable */
    int round, rest; /* round 0 is a plain countdown, 1..4 are focus rounds */
} Countdown;
typedef struct { long long utc, boot; } TimerNow;

static Countdown timer_ready(int minutes)
{
    return (Countdown){.minutes=minutes};
}

enum { FOCUS_WORK, FOCUS_SHORT, FOCUS_LONG, FOCUS_FIELDS };
typedef struct { int minutes[FOCUS_FIELDS]; } FocusPlan;
static const FocusPlan focus_defaults={{25,5,15}};
static FocusPlan focus_plan={{25,5,15}};

static int plan_length(FocusPlan plan,int round,int rest)
{
    return plan.minutes[!rest?FOCUS_WORK:round==4?FOCUS_LONG:FOCUS_SHORT];
}

static int focus_length(int round,int rest)
{
    return plan_length(focus_plan,round,rest);
}

static Countdown focus_ready(int round,int rest)
{
    return (Countdown){.minutes=focus_length(round,rest),.round=round,.rest=rest};
}

static Countdown next_focus(Countdown t)
{
    return focus_ready(t.round%4+1,0);
}

static long long timer_remaining(Countdown t,TimerNow now)
{
    if (t.state==TIMER_PAUSED) return t.paused_ms;
    if (t.state!=TIMER_RUNNING) return 0;
    long long left=t.due_boot && now.boot>=0 ? t.due_boot-now.boot : t.due_utc-now.utc;
    long long limit=t.minutes*ONE_MINUTE;
    return left<0?0:left>limit?limit:left;
}

static long long watch_elapsed(Countdown t,TimerNow now)
{
    long long elapsed=t.paused_ms;
    if (t.state==TIMER_RUNNING) {
        long long delta=t.due_boot>=0 && now.boot>=0?now.boot-t.due_boot:now.utc-t.due_utc;
        if (delta>0) elapsed+=delta;
    }
    return elapsed>9999999999999LL?9999999999999LL:elapsed;
}

static Countdown timer_start(Countdown t,TimerNow now)
{
    if (t.watch) {
        t.state=TIMER_RUNNING;
        t.due_utc=now.utc;
        t.due_boot=now.boot;
        return t;
    }
    long long left=t.state==TIMER_PAUSED?t.paused_ms:t.minutes*ONE_MINUTE;
    t.state=TIMER_RUNNING;
    t.paused_ms=0;
    t.due_utc=now.utc+left;
    t.due_boot=now.boot<0?0:now.boot+left;
    return t;
}

static Countdown timer_finished(Countdown t)
{
    t.state=TIMER_FINISHED;
    t.paused_ms=t.due_boot=t.due_utc=0;
    return t;
}

static Countdown timer_pause(Countdown t,TimerNow now)
{
    if (t.watch) {
        t.paused_ms=watch_elapsed(t,now);
        t.due_utc=t.due_boot=0;
        t.state=TIMER_PAUSED;
        return t;
    }
    long long left=timer_remaining(t,now);
    if (!left) return timer_finished(t);
    t.state=TIMER_PAUSED;
    t.due_utc=t.due_boot=0;
    t.paused_ms=left;
    return t;
}

/* A previous boot's clock cannot be compared with this boot. Reconstruct a
 * fresh interval from the saved UTC deadline and cap it after a clock reset. */
static Countdown timer_restore(Countdown t,TimerNow now)
{
    if (t.state!=TIMER_RUNNING) return t;
    t.due_boot=t.watch?-1:0;
    Countdown paused=timer_pause(t,now);
    return paused.state==TIMER_FINISHED?paused:timer_start(paused,now);
}

static int timer_minutes(long long left)
{
    return (int)((left+ONE_MINUTE-1)/ONE_MINUTE);
}

/* The face has no timer digits. Only the open timer page needs minute edges. */
static int timer_delay(long long left,int show_minutes,int delay)
{
    if (left<=0) return 1;
    long long next=show_minutes?(left-1)%ONE_MINUTE+1:left;
    return next<delay?(int)next:delay;
}
#endif
