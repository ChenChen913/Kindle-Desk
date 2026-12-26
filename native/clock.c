#include "clock.h"

Point logical_size(Display d) {
    if (d.w <= 0 || d.h <= 0) return (Point){0,0};
    switch (d.rotation) {
        case PORTRAIT: return (Point){d.w, d.h};
        case CW90: case CW270: return (Point){d.h, d.w};
        default: return (Point){0,0};
    }
}
static bool inside(Point p, int w, int h) {
    return p.x >= 0 && p.y >= 0 && p.x < w && p.y < h;
}
bool to_panel(Display d, Point p, Point *out) {
    Point size = logical_size(d);
    if (!out || !inside(p, size.x, size.y)) return false;
    switch (d.rotation) {
        case PORTRAIT: *out = p; break;
        case CW90: *out = (Point){d.w-1-p.y, p.x}; break;
        case CW270: *out = (Point){p.y, d.h-1-p.x}; break;
        default: return false;
    }
    return true;
}
bool to_logical(Display d, Point p, Point *out) {
    if (!out || !inside(p, d.w, d.h)) return false;
    switch (d.rotation) {
        case PORTRAIT: *out = p; break;
        case CW90: *out = (Point){p.y, d.w-1-p.x}; break;
        case CW270: *out = (Point){d.h-1-p.y, p.x}; break;
        default: return false;
    }
    return true;
}
Hold hold_request(KeepAwake mode, Session s) {
    if (!s.foreground || s.usb_storage || s.manual_sleep ||
        (!s.external_power && s.low_battery)) return RELEASE_OWN_HOLD;
    if (s.legacy_flag) return LEGACY_CONFLICT;
    return mode == IN_CLOCK || (mode == ON_CHARGER && s.external_power)
        ? REQUEST_HOLD : RELEASE_OWN_HOLD;
}
int light_step(int v, int delta, int max_step) {
    if (v < 0 || v > max_step) return -1;
    if (delta < -v) return 0;
    if (delta > max_step-v) return max_step;
    return v+delta;
}
bool restore_allowed(int before, int last_confirmed, int observed) {
    return before >= 0 && last_confirmed >= 0 && observed == last_confirmed &&
           observed != before;
}
WeatherView weather_view(bool enabled, bool same_day, long age) {
    if (!enabled || !same_day || age < -60 || age >= 10800) return SHOW_DAYLIGHT;
    return age >= 2700 ? SHOW_CACHED : SHOW_CURRENT;
}
bool may_fetch(bool enabled, bool full, bool foreground, bool airplane, bool connected) {
    return enabled && full && foreground && !airplane && connected;
}
unsigned retry_minutes(unsigned failures) {
    if (failures == 0) return 20;
    return failures >= 4 ? 40 : (5u << (failures-1));
}
static void split_digits(int minutes, int digit[4]) {
    digit[0]=minutes/600; digit[1]=minutes/60%10;
    digit[2]=minutes%60/10; digit[3]=minutes%10;
}
unsigned changed_digits(int old_minutes, int now_minutes) {
    if (old_minutes<0 || old_minutes>=1440 || now_minutes<0 || now_minutes>=1440)
        return 15u;
    int a[4], b[4];
    unsigned mask=0;
    split_digits(old_minutes,a);
    split_digits(now_minutes,b);
    for (int i=0;i<4;i++) if (a[i]!=b[i]) mask |= 1u<<i;
    return mask;
}
