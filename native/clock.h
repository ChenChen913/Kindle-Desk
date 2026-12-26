#ifndef DESK_CLOCK_H
#define DESK_CLOCK_H
#include <stdbool.h>

/* No device I/O. Coordinates are integer pixel indices, not geometric edges. */
typedef struct { int x, y; } Point;
typedef enum { PORTRAIT, CW90, CW270 } Rotation;
typedef struct { int w, h; Rotation rotation; } Display;
Point logical_size(Display d);
bool to_panel(Display d, Point logical, Point *panel);
bool to_logical(Display d, Point panel, Point *logical);

typedef enum { FOLLOW_SYSTEM, ON_CHARGER, IN_CLOCK } KeepAwake;
typedef struct {
    bool foreground, external_power, usb_storage, low_battery;
    bool manual_sleep, legacy_flag;
} Session;
typedef enum { RELEASE_OWN_HOLD, REQUEST_HOLD, LEGACY_CONFLICT } Hold;
Hold hold_request(KeepAwake mode, Session s);

/* Value -1 means unreadable. Only restore the last write that still belongs to us. */
int light_step(int current, int delta, int max_step);
bool restore_allowed(int before, int last_confirmed, int observed);
typedef enum { SHOW_DAYLIGHT, SHOW_CURRENT, SHOW_CACHED } WeatherView;
WeatherView weather_view(bool weather_enabled, bool same_day, long age_seconds);
bool may_fetch(bool enabled, bool full, bool foreground, bool airplane, bool connected);
unsigned retry_minutes(unsigned failures);
unsigned changed_digits(int old_minutes, int now_minutes);
#endif
