#include <math.h>

/* Exercise IPC, real gate queries against the existing power fixture and
 * persistence. This executable never calls the public API. */
static int test_weather_job(int expect)
{
    long long now=monotonic_ms();
    wx.due=wx.manual_after=0;
    weather_service(now,time(NULL),1);
    CHECK(wx.pid>0 && wx.fd>=0 && wx.status==WX_PENDING);
    struct pollfd job={wx.fd,POLLIN,0};
    CHECK(poll(&job,1,6000)>0);
    weather_service(monotonic_ms(),time(NULL),1);
    CHECK(!wx.pid && wx.fd<0 && wx.status==expect);
    return 0;
}

static int check_weather_jobs(void)
{
    active_place=1;
    char cache[96];
    weather_path(cache);
    CHECK(!unlink(cache) || errno==ENOENT);
    CHECK(!unlink(WEATHER_PREF) || errno==ENOENT);
    choice=(Settings){.face=CALENDAR};
    menu=CLOCK_VIEW;
    covered=0;
    long long now=monotonic_ms(),wall=time(NULL);
    weather_load(wall);
    CHECK(!wx.enabled && !weather_service(now,wall,1) && !wx.pid);
    CHECK(put_pref(WEATHER_PREF,"DWN 2\n") && weather_pref()<0 && !weather_set(1));
    CHECK(!unlink(WEATHER_PREF) && weather_set(1));
    weather_load(wall);
    CHECK(wx.enabled && wx.view==SHOW_DAYLIGHT);
    fixture->usb=1;
    CHECK(!weather_service(now,wall,1) && !wx.pid);
    fixture->usb=0;
    CHECK(!weather_service(now,wall,0) && !wx.pid);
    choice.lite=1;
    CHECK(!weather_service(now,wall,1) && !wx.pid);
    choice.lite=0;
    for (int i=PURE;i<FACE_COUNT;i++) {
        choice.face=i;
        CHECK(!weather_service(now,wall,1) && !wx.pid);
    }
    choice.face=HANDS;
    fixture->battery=10;
    CHECK(!test_weather_job(WX_POWER));
    fixture->battery=81;
    fixture->inactive=1;
    CHECK(!test_weather_job(WX_POWER));
    fixture->inactive=0;
    CHECK(!test_weather_job(WX_RADIO));
    CHECK(!fixture->typed_reads && !wx.manual_after);
    fixture->radio_unreadable=2;
    CHECK(!test_weather_job(WX_RADIO_UNKNOWN) && fixture->typed_reads==1);
    fixture->wireless=1;
    fixture->radio_unreadable=0;
    CHECK(!test_weather_job(WX_OFFLINE) && !wx.manual_after);
    CHECK(!fixture->weather_calls && wx.failures==4 && wx.due>=wall+2400);
    fixture->wifi=2;
    fixture->radio_unreadable=1;
    CHECK(!test_weather_job(WX_OK) && fixture->weather_calls==1 && wx.failures==0);
    CHECK(fixture->typed_reads==2);
    fixture->wifi=1;
    fixture->radio_unreadable=0;
    Weather check;
    CHECK(wx.view==SHOW_CURRENT && weather_read(&check,time(NULL)) && check.temp==73);
    long long received=check.fetched;
    weather_load(time(NULL));
    CHECK(wx.view==SHOW_CURRENT && wx.due==received+1200);
    CHECK(!weather_service(now,received+1199,1) && !wx.pid);
    fixture->weather_status=WX_TLS;
    CHECK(!test_weather_job(WX_TLS) && wx.view==SHOW_CURRENT && wx.failures==1 && wx.manual_after>0);
    CHECK(weather_read(&check,time(NULL)) && check.fetched==received);
    CHECK(!test_weather_job(WX_TLS) && wx.failures==2);
    CHECK(!test_weather_job(WX_TLS) && wx.failures==3);
    CHECK(!test_weather_job(WX_TLS) && wx.failures==4);
    fixture->weather_status=WX_WORKER;
    CHECK(!test_weather_job(WX_WORKER) && wx.view==SHOW_CURRENT);
    fixture->weather_status=WX_TIMEOUT;
    wx.due=wx.manual_after=0;
    now=monotonic_ms();
    weather_service(now,time(NULL),1);
    CHECK(wx.pid && wx.status==WX_PENDING);
    weather_service(now+15001,time(NULL),1);
    CHECK(!wx.pid && wx.status==WX_TIMEOUT);
    wx.due=wx.manual_after=0;
    weather_service(now,time(NULL),1);
    CHECK(wx.pid);
    weather_service(now,time(NULL),0);
    CHECK(!wx.pid && wx.fd<0);
    fixture->weather_status=0;
    long long t=1797748080;
    Weather sample={t,t,75,-30,-45,60};
    CHECK(weather_write(sample) && weather_read(&check,t+2700) && check.temp==-30);
    CHECK(!weather_read(&check,t-1) && !weather_read(&check,t+10800));
    char buf[WX_BYTES+1];
    CHECK(weather_pack(buf,sample));
    buf[4]=buf[4]=='0'?'1':'0';
    CHECK(put_pref(cache,buf) && !weather_read(&check,t));
    CHECK(put_pref(cache,"bad\n") && !weather_read(&check,t));
    CHECK(!unlink(WEATHER_PREF) && !unlink(cache));
    weather_load(time(NULL));
    puts("weather-jobs=ok");
    return 0;
}

/* Diffing with accents disabled isolates the weather text. Neither sunrise
 * nor sunset may change even by one pixel in the rotated framebuffer. */
static int check_solar_region(Point s,struct tm *t)
{
    WeatherView restore=wx.view;
    choice.scene=0;
    wx.view=SHOW_DAYLIGHT;
    CHECK(render_test(t,NULL));
    wx.view=restore;
    CHECK(render_test(t,NULL) && dw>0 && dh>0);
    Point a,b;
    CHECK(to_logical(panel,(Point){dx,dy},&a) && to_logical(panel,(Point){dx+dw-1,dy+dh-1},&b));
    if (s.x>s.y) CHECK(a.x<s.x*.425 && b.x<s.x*.425);
    else CHECK(a.y<s.y*.885 && b.y<s.y*.885);
    choice.scene=1;
    return 0;
}

static int check_weather_row(Point s)
{
    int wide=s.x>s.y;
    const wchar_t *titles[]={L"0 °C",L"北京   25 °C",L"一二三四   -90 °C"};
    const wchar_t *values[]={L"",L"缓存 08:16",L"缓存 下午11:59"};
    for (int icons=0;icons<=1;icons++) for (int i=0;i<3;i++) for (int j=0;j<3;j++) {
        WeatherRow row=weather_row(s.x,wide,icons,titles[i],values[j]);
        double a=label_width(titles[i],row.main_em)/2;
        double b=label_width(values[j],row.detail_em)/2;
        double left=icons?row.icon_x-row.icon_size/2:row.main_x-a;
        double right=row.detail_x+b;
        CHECK(left>=s.x*.061 && right<=s.x*(wide?.403:.939));
        CHECK(fabs((left+right)/2-s.x*(wide?.232:.5))<.1);
        CHECK(!icons || row.icon_x+row.icon_size/2+10<row.main_x-a);
        CHECK(j ? row.main_x+a+12<row.detail_x-b : fabs(row.main_x+a-right)<.1);
        CHECK(row.main_em>row.detail_em && row.detail_em>=20);
    }
    return 0;
}

static int check_weather_ui(int r,struct tm t)
{
    panel.rotation=(Rotation)r;
    choice=(Settings)DISPLAY_DEFAULTS;
    choice.rotation=r; choice.font=1;
    Point s=logical_size(panel);
    menu=CLOCK_VIEW;
    long long at=1797748080;
    Weather sample={at,at,61,164,80,211};
    CHECK(!check_weather_row(s));
    CHECK(render_test(&t,NULL) && !tap_menu(s,&t));
    CHECK(!tap(item_box(s,SHOW_WEATHER,0)) && menu==WEATHER_PAGE && !wx.enabled);
    CHECK(render_test(&t,r==1?"weather-off":NULL));
    CHECK(!tap(wx_box(s,WX_SWITCH)) && wx.enabled && weather_pref()==1 && render_test(&t,NULL));
    int problems[]={WX_RADIO,WX_RADIO_UNKNOWN,WX_OFFLINE,WX_DNS,WX_CONNECT,WX_HANDSHAKE_TIMEOUT,
                    WX_READ_TIMEOUT,WX_TLS,WX_WORKER,WX_TIMEOUT,WX_RANDOM,WX_ROOTS,WX_SETUP};
    for (size_t i=0;i<sizeof problems/sizeof *problems;i++) {
        wx.status=problems[i];
        CHECK(wcslen(weather_status())>0 && wcslen(weather_status())<26);
        CHECK(render_test(&t,r==0 && wx.status==WX_TLS?"weather-tls-portrait":
                          r==1 && wx.status==WX_DNS?"weather-dns":NULL));
    }
    wx.status=WX_IDLE;
    Settings saved_weather;
    CHECK(choice.scene && !tap(wx_box(s,WX_EDGES)) && !choice.scene && render_test(&t,NULL));
    CHECK(load_settings(&saved_weather)==1 && !saved_weather.scene);
    CHECK(!tap(wx_box(s,WX_EDGES)) && choice.scene && render_test(&t,NULL));
    CHECK(load_settings(&saved_weather)==1 && saved_weather.scene);
    CHECK(!tap(wx_box(s,WX_REFRESH)) && !wx.due);
    wx.data=sample;
    wx.due=at+7200;
    wx.status=WX_OK;
    CHECK(weather_service(100,at,1) && wx.view==SHOW_CURRENT);
    wchar_t title[48],value[48];
    CHECK(label_glyph(L'°') && label_glyph(L'C'));
    weather_lines(title,value,1);
    CHECK(wcsstr(title,L"16 °C") && !wcsstr(title,L"小雨") && !*value);
    weather_lines(title,value,0);
    CHECK(wcsstr(title,L"小雨") && !wcscmp(value,L"最低 8 °C   最高 21 °C"));
    CHECK(render_test(&t,r==0?"weather-portrait":r==1?"weather":NULL));
    CHECK(!tap(wx_box(s,WX_PREVIEW)) && render_test(&t,NULL));
    CHECK(!tap(weather_box(s,SNOW)) && sample_weather==SNOW && wx.data.code==61 && render_test(&t,NULL));
    CHECK(!tap(item_box(s,DONE,0)) && menu==WEATHER_PAGE && render_test(&t,NULL));
    CHECK(!tap(item_box(s,DONE,0)) && menu==GALLERY && render_test(&t,NULL));
    CHECK(!tap(item_box(s,DONE,0)) && menu==CLOCK_VIEW);
    struct tm evening=t;
    evening.tm_hour=19;
    evening.tm_min=42;
    wx.data=(Weather){at,at,0,-20,-30,20};
    CHECK(!check_solar_region(s,&evening));
    CHECK(render_test(&evening,r==0?"weather-clear-portrait":r==1?"weather-clear":"weather-clear-reverse"));
    choice.icons=0;
    weather_lines(title,value,1);
    CHECK(wcsstr(title,L"-2 °C") && wcsstr(title,L"晴") && !*value);
    CHECK(render_test(&evening,r==1?"weather-clear-text":NULL));
    choice.icons=1;
    wx.data=sample;
    /* Dedicated public layout fixtures. Only the local test model changes. */
    wx.data.code=r==0?75:95;
    wx.data.temp=r==0?-30:81;
    CHECK(!check_solar_region(s,&t));
    CHECK(render_test(&t,r==0?"weather-clock-portrait":r==1?"weather-clock":NULL));
    /* Same minute and same freshness: the next observation replaces the motif. */
    const int codes[]={61,75,0,3,45,65,95};
    const int accent[]={1,1,0,0,0,1,1};
    for (int k=0;k<7;k++) {
        wx.data.code=codes[k];
        CHECK(render_test(&t,NULL));
        choice.scene=0;
        CHECK(render_test(&t,NULL) && (dw>0 && dh>0)==accent[k]);
        choice.scene=1;
        CHECK(render_test(&t,NULL) && (dw>0 && dh>0)==accent[k]);
    }
    wx.data=sample;
    CHECK(render_test(&t,NULL));
    t.tm_min++;
    CHECK(render_test(&t,NULL) && dw*dh>0 && dw*dh<panel.w*panel.h/3);
    choice.face=HANDS;
    wx.data.code=75;
    choice.twelve=1; choice.night=NIGHT_ONLY;
    CHECK(!check_solar_region(s,&t));
    CHECK(render_test(&t,r==0?"weather-hands-portrait":r==1?"weather-hands":NULL));
    CHECK(weather_service(100,at+2700,1) && wx.view==SHOW_CACHED);
    CHECK(!check_solar_region(s,&t));
    CHECK(render_test(&t,r==1?"weather-cache-icons":NULL));
    choice.icons=0;
    CHECK(render_test(&t,r==0?"weather-cache-portrait":r==1?"weather-cache":NULL));
    choice.scene=0;
    CHECK(render_test(&t,NULL) && (dw<=0 || dh<=0));
    CHECK(weather_service(100,at+10800,0) && wx.view==SHOW_DAYLIGHT);
    CHECK(render_test(&t,NULL) && !tap_menu(s,&t));
    CHECK(!tap(item_box(s,SHOW_WEATHER,0)) && render_test(&t,NULL));
    CHECK(!tap(wx_box(s,WX_SWITCH)) && !wx.enabled && !weather_pref() && !wx.pid);
    CHECK(!unlink(WEATHER_PREF));
    menu=CLOCK_VIEW;
    printf("weather-ui=ok rotation=%d\n",r);
    return 0;
}
