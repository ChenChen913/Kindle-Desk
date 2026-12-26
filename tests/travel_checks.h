/* Private test directories only. Never exercise the device store. */
static unsigned first_city(unsigned zone)
{
    for (unsigned i=1;i<PLACE_COUNT;i++) if (places[i].zone==zone) return i;
    return PLACE_COUNT;
}

static int check_geo_job(long long wall,int result)
{
    geo_due=0;
    weather_service(monotonic_ms(),wall,1);
    CHECK(wx.pid && geo_busy && geo_status==WX_PENDING);
    struct pollfd job={wx.fd,POLLIN,0};
    CHECK(poll(&job,1,6000)>0);
    weather_service(monotonic_ms(),wall,1);
    CHECK(!wx.pid && !geo_busy && geo_status==result && geo_due>wall);
    return 0;
}

static int check_travel(void)
{
    const long long now=1797748080;
    TimerNow sim={now*1000,50000};
    timer_fixture=&sim;
    unsigned ny=first_city(3),nepal=first_city(4);
    CHECK(ny<PLACE_COUNT && nepal<PLACE_COUNT);
    CHECK(!unlink(GEO_PREF) || errno==ENOENT);
    CHECK(!geo_read() && !geo_enabled && REGIONS>=70 && PLACE_COUNT>600);
    CHECK(!unlink(PLACE_FILE) || errno==ENOENT);
    CHECK(!unlink(LEGACY_PLACE_FILE) || errno==ENOENT);
    CHECK(!unlink(WEATHER_PREF) || errno==ENOENT);
    CHECK(!unlink(GOAL_FILE) || errno==ENOENT);
    for (unsigned i=0;i<PLACE_COUNT;i++) {
        active_place=i;
        char path[96];
        CHECK(!unlink(weather_path(path)) || errno==ENOENT);
        for (int year=2024;year<=2025;year++) {
            for (int n=0;n<365+leap(year);n++) {
                struct tm date={.tm_year=year-1900,.tm_yday=n};
                int rise,set;
                if (!i) continue;
                CHECK(travel_sun(i,&date,n+(leap(year)?365:0),&rise,&set));
                CHECK(rise>=0 && rise<720 && set>720 && set<1440);
            }
        }
    }
    place_load(now);
    CHECK(!active_place && !place_error && !last_located);
    CHECK(put_pref(LEGACY_PLACE_FILE,"DP1 0000000000000000\n"));
    place_load(now);
    CHECK(!active_place && !place_error && !last_located);
    char legacy[22];
    snprintf(legacy,sizeof legacy,"DP1 %s\n",places[ny].key);
    CHECK(put_pref(LEGACY_PLACE_FILE,legacy));
    place_load(now);
    CHECK(active_place==ny && !place_error && !last_located);
    CHECK(!unlink(LEGACY_PLACE_FILE));
    CHECK(put_pref(PLACE_FILE,"broken\n"));
    place_load(now);
    CHECK(place_error && !place_change(ny,now));
    char bad[8];
    CHECK(read_record(PLACE_FILE,bad,7)==1 && !memcmp(bad,"broken\n",7));
    CHECK(!unlink(PLACE_FILE));
    place_load(now);
    CHECK(weather_set(1));
    weather_load(now);
    Weather original={now,now,61,100,85,170};
    CHECK(!weather_write(original) && !place_change(0,now));
    CHECK(place_change(3,now) && weather_write(original));
    CHECK(place_change(1,now) && wx.view==SHOW_DAYLIGHT && wx.enabled);
    original.temp=105;
    CHECK(weather_write(original));
    CHECK(place_change(2,now) && wx.view==SHOW_DAYLIGHT);
    CHECK(place_change(1,now) && wx.view==SHOW_CURRENT && wx.data.temp==105);
    fixture->usb=1;
    CHECK(!place_change(ny,now) && active_place==1 && wx.data.temp==105);
    fixture->usb=0;
    fixture->battery=82;
    fixture->wireless=fixture->wifi=1; fixture->inactive=fixture->radio_unreadable=0;
    fixture->weather_status=WX_TIMEOUT;
    CHECK(weather_spawn(monotonic_ms()) && wx.pid>0);
    CHECK(place_change(ny,now) && !wx.pid && wx.fd<0 && !wx.data.fetched);
    fixture->weather_status=0; fixture->wireless=0;
    int calls=fixture->weather_calls;
    menu=CLOCK_VIEW;
    covered=0;
    choice=(Settings){.face=CALENDAR,.night=AUTO_NIGHT};
    countdown=timer_ready(5);
    CHECK(!test_weather_job(WX_RADIO) && fixture->weather_calls==calls);

    /* A Beijing New Year appointment falls on the previous date in New York. */
    Goal g={GOAL_EXAM,{2027,1,1,2,10}},canonical;
    Goal fixed={GOAL_BIRTHDAY,{2027,1,1,-1,0}};
    CHECK(goal_write(fixed));
    goal_open();
    sim.utc=goal_epoch(g)*1000;
    CHECK(calendar_goal(goal) && goal_left(sim,1)==86400 && goal_local(goal).field[2]==1);
    wchar_t impact[80];
    PlaceClock destination;
    CHECK(local_clock(ny,goal_epoch(g),&destination));
    CHECK(travel_target(impact,ny,destination,fixed) && wcsstr(impact,L"还剩 1 天"));
    CHECK(travel_target(impact,ny,destination,g) && wcsstr(impact,L"2026年12月31日"));
    CHECK(local_clock(3,goal_epoch(g),&destination));
    CHECK(travel_target(impact,3,destination,fixed) && wcsstr(impact,L"已到达"));
    CHECK(!travel_target(impact,3,destination,(Goal){0}));
    CHECK(place_change(3,now) && goal_left(sim,1)==0 && goal_local(goal).field[2]==1);
    CHECK(place_change(ny,now));
    sim.utc=now*1000;
    CHECK(goal_write(g));
    goal_open();
    long long left=goal_left(sim,1);
    Goal display=goal_local(goal);
    CHECK(display.field[0]==2026 && display.field[1]==12 && display.field[2]==31 && display.field[3]==13);
    CHECK(goal_resolve(display,&canonical)==GOAL_OK && goal_epoch(canonical)==goal_epoch(g));
    CHECK(goal_resolve((Goal){GOAL_EXAM,{2026,3,8,2,30}},&canonical)==GOAL_GAP);
    CHECK(goal_resolve((Goal){GOAL_EXAM,{2026,11,1,1,30}},&canonical)==GOAL_FOLD);
    CHECK(goal_resolve((Goal){GOAL_EXAM,{2026,3,8,3,30}},&canonical)==GOAL_OK);
    CHECK(local_offset(goal_epoch(canonical))==-240);
    CHECK(goal_resolve((Goal){GOAL_EXAM,{2099,12,31,23,59}},&canonical)==GOAL_RANGE);
    open_day(notes_day());open_month();
    CHECK(goal_dot==31);
    const int ny_day=notes_day();
    CHECK(ny_day==local_day(now));
    sim.utc=goal_epoch(g)*1000;
    CHECK(day_parts(notes_day()).tm_mday==31);
    CHECK(place_change(3,now) && wx.data.temp==100);
    CHECK(day_parts(notes_day()).tm_mday==1);
    sim.utc=now*1000;
    CHECK(goal_left(sim,1)==left);
    CHECK(place_change(ny,now));
    struct tm target;
    CHECK(civil_time(now,&target) && night_at(target.tm_hour));
    panel.rotation=PORTRAIT;
    goal_open();
    CHECK(render_test(&target,"travel-goal-portrait"));
    goal_begin_edit();
    draft_goal=(Goal){GOAL_EXAM,{2026,11,1,1,30}};
    CHECK(render_test(&target,"travel-fold-portrait"));
    CHECK(!tap(item_box(logical_size(panel),RETRY_BUTTON,0)) && menu==GOAL_EDIT);
    CHECK(goal_read(&canonical)==1 && goal_epoch(canonical)==goal_epoch(g));
    CHECK(place_change(1,now));
    CHECK(!unlink(GOAL_FILE));
    CHECK(weather_set(0));
    weather_load(now);
    CHECK(!wx.enabled);
    CHECK(!unlink(PLACE_FILE));
    place_load(now);
    CHECK(!active_place && !last_located && !geo_read());
    unsigned ids[PLACE_COUNT],seen[PLACE_COUNT]={0};
    for (continent=0;continent<6;continent++) {
        picker_mode=PICK_COUNTRY;
        unsigned countries[PLACE_COUNT];
        int n=picker_ids(countries);
        CHECK(n>0 && n<=REGIONS);
        for (int i=0;i<n;i++) {
            region=countries[i];
            picker_mode=PICK_CITY;
            int m=picker_ids(ids);
            CHECK(m>0);
            for (int j=0;j<m;j++) {
                CHECK(ids[j] && ids[j]<PLACE_COUNT && places[ids[j]].region==region);
                seen[ids[j]]++;
            }
        }
    }
    for (unsigned i=1;i<PLACE_COUNT;i++) CHECK(seen[i]==1);
    for (unsigned i=0;i<6;i++) CHECK(common_id(i));
    strcpy(city_term,"BEIJING");
    CHECK(local_matches(ids)>0 && ids[0]==1);
    strcpy(city_term,"BEIJING,FR");
    CHECK(!local_matches(ids));
    strcpy(city_term,"BEIJING,CN");
    CHECK(local_matches(ids)>0 && ids[0]==1);
    strcpy(city_term,"NEW YORK");
    CHECK(local_matches(ids)>0 && ids[0]==ny);
    for (int r=0;r<3;r++) {
        panel.rotation=(Rotation)r;
        Point s=logical_size(panel);
        struct tm t;
        choice=(Settings){.rotation=r,.face=CALENDAR,.icons=1,.font=1,.twelve=r==CW270};
        menu=GALLERY;
        save_error=0; force_all=need_paint=1;
        CHECK(civil_time(now,&t) && render_test(&t,NULL));
        CHECK(!tap(item_box(s,SHOW_WEATHER,0)) && menu==WEATHER_PAGE && render_test(&t,r==PORTRAIT?"city-unset":NULL));
        CHECK(!tap(wx_box(s,WX_PLACES)) && menu==PLACE_LIST);
        CHECK(render_test(&t,r==PORTRAIT?"travel-list-portrait":r==CW90?"travel-list":"travel-list-reverse"));
        CHECK(!tap(pick_box(s,P_CONTINENT)) && picker_mode==PICK_COUNTRY &&
              render_test(&t,r==PORTRAIT?"city-asia":NULL));
        CHECK(!tap(pick_box(s,P_ITEM)) && picker_mode==PICK_CITY && render_test(&t,r==CW90?"city-china":NULL));
        CHECK(!tap(pick_box(s,P_NEXT)) && picker_page==1 && render_test(&t,NULL));
        CHECK(!tap(pick_box(s,P_ITEM)) && preview_id==21 && render_test(&t,NULL));
        CHECK(!tap(item_box(s,DONE,0)) && menu==PLACE_LIST && picker_page==1 && render_test(&t,NULL));
        CHECK(!tap(item_box(s,DONE,0)) && picker_mode==PICK_COUNTRY && render_test(&t,NULL));
        CHECK(!tap(item_box(s,DONE,0)) && picker_mode==PICK_HOME && render_test(&t,NULL));
        CHECK(!tap(item_box(s,CLOSE,0)) && menu==GEO_PAGE && !geo_enabled && !geo_read());
        CHECK(render_test(&t,r==PORTRAIT?"travel-geo-portrait":r==CW90?"travel-geo":"travel-geo-reverse"));
        CHECK(!tap(item_box(s,RESTORE_BUTTON,0)) && menu==PLACE_LIST && !geo_enabled && render_test(&t,NULL));
        CHECK(!tap(pick_box(s,P_COMMON+4)) && menu==PLACE_PREVIEW && preview_id==ny && !active_place);
        CHECK(goal_write(g));
        CHECK(render_test(&t,r==PORTRAIT?"travel-preview-portrait":r==CW90?"travel-preview":"travel-preview-reverse"));
        CHECK(goal_read(&canonical)==1 && goal_epoch(canonical)==goal_epoch(g));
        CHECK(goal_write(fixed));
        CHECK(render_test(&t,r==PORTRAIT?"travel-fixed-portrait":r==CW90?"travel-fixed":"travel-fixed-reverse"));
        CHECK(!unlink(GOAL_FILE));
        CHECK(!tap(item_box(s,RESTORE_BUTTON,0)) && menu==PLACE_LIST && !active_place && render_test(&t,NULL));
        CHECK(!tap(pick_box(s,P_SEARCH)) && picker_mode==PICK_FIND &&
              render_test(&t,r==PORTRAIT?"city-empty-portrait":r==CW90?"city-empty":NULL));
        CHECK(!tap(pick_box(s,P_KEY)) && render_test(&t,r==CW90?"city-pages":NULL));
        CHECK(!tap(pick_box(s,P_NEXT)) && picker_page==1 && render_test(&t,NULL));
        CHECK(!tap(pick_box(s,P_CLEAR)) && !*city_term && !picker_page && render_test(&t,NULL));
        for (const char *q="JDMD";*q;q++)
            CHECK(!tap(pick_box(s,P_KEY+(int)(strchr(keys,*q)-keys))) &&
                  render_test(&t,q[1]?NULL:r==PORTRAIT?"city-search-portrait":r==CW90?"city-search":"city-search-reverse"));
        CHECK(!strcmp(city_term,"JDMD") && !wx.pid);
        CHECK(!tap(pick_box(s,P_ITEM)) && preview_id==nepal && render_test(&t,NULL));
        countdown=timer_start(timer_ready(5),sim);
        long long deadline=countdown.due_utc;
        CHECK(!tap(item_box(s,RETRY_BUTTON,0)) && !menu && active_place==nepal && !wx.enabled);
        CHECK(countdown.due_utc==deadline && timer_remaining(countdown,sim)==300000);
        countdown=timer_ready(5);
        active_place=0;
        place_load(now);
        CHECK(active_place==nepal && !place_error && local_offset(now)==345);
        CHECK(civil_time(now,&t) && t.tm_gmtoff==20700);
        CHECK(render_test(&t,r==PORTRAIT?"travel-clock-portrait":r==CW90?"travel-clock":"travel-clock-reverse"));
        choice.face=TECH;
        CHECK(render_test(&t,r==PORTRAIT?"travel-tech-portrait":NULL));
        choice.face=CALENDAR;
        menu=WEATHER_PAGE;
        wx.data=original;wx.view=SHOW_CURRENT;wx.enabled=1;
        CHECK(render_test(&t,r==PORTRAIT?"travel-weather-portrait":NULL));
        menu=CLOCK_VIEW;
        CHECK(render_test(&t,r==CW90?"travel-live":NULL));
        wx.enabled=0;wx.view=SHOW_DAYLIGHT;
        CHECK(!wx.enabled && !weather_pref() && !last_located && active_place==nepal);
        CHECK(!unlink(PLACE_FILE));
        place_load(now);
        CHECK(!active_place && !last_located);
    }
    menu=GEO_PAGE;
    CHECK(!geo_enabled && !wx.enabled);
    CHECK(geo_set(1) && geo_enabled && geo_read()==1);
    fixture->wireless=0;
    CHECK(!check_geo_job(now,WX_RADIO) && !active_place);
    fixture->wireless=fixture->wifi=1;
    fixture->weather_status=WX_DATA;
    CHECK(!check_geo_job(now,WX_DATA) && !active_place);
    fixture->weather_status=WX_WORKER;
    geo_due=0;
    weather_service(monotonic_ms(),now,1);
    CHECK(geo_busy && wx.pid);
    stop_worker();
    weather_complete((WeatherReply){.result=WX_TIMEOUT},now);
    CHECK(!geo_busy && geo_status==WX_TIMEOUT && !active_place && geo_due>now);
    fixture->weather_status=0;
    CHECK(!check_geo_job(now,WX_OK) && active_place==1 && !wx.enabled);
    weather_service(monotonic_ms(),now+1,1);
    CHECK(!wx.pid && geo_due==now+21600);
    geo_due=0;
    weather_service(monotonic_ms(),now,0);
    CHECK(!wx.pid);
    weather_service(monotonic_ms(),now,1);
    CHECK(geo_busy && geo_set(0) && !geo_busy && !wx.pid && !geo_read());
    CHECK(geo_set(1));
    place_open();
    Point s=logical_size(panel);
    struct tm local;
    CHECK(civil_time(now,&local) && render_test(&local,NULL));
    CHECK(last_located==1 && !tap(pick_box(s,P_COMMON+1)) && render_test(&local,NULL));
    CHECK(!tap(item_box(s,RETRY_BUTTON,0)) && active_place==2 && !geo_enabled && !geo_read());
    place_load(now);
    CHECK(last_located==1 && active_place==2);
    place_open();
    CHECK(render_test(&local,NULL) && !tap(pick_box(s,P_LAST)) && preview_id==1 && render_test(&local,NULL));
    CHECK(!tap(item_box(s,DONE,0)) && render_test(&local,NULL));
    CHECK(!tap(pick_box(s,P_SEARCH)) && picker_mode==PICK_FIND);
    strcpy(city_term,"REYKJAVIK,IS");
    CHECK(render_test(&local,"city-no-match"));
    for (int online=0;online<=1;online++) {
        fixture->wireless=online;
        CHECK(!tap(pick_box(s,P_WEB)) && wx.pid && geo_busy==NET_SEARCH && picker_mode==PICK_WEB);
        struct pollfd job={wx.fd,POLLIN,0};
        CHECK(poll(&job,1,6000)>0);
        weather_service(monotonic_ms(),now,1);
        CHECK(!wx.pid && !geo_busy && active_place==2 && last_located==1);
        CHECK(render_test(&local,online?"city-found":"city-offline"));
        /* Search completion runs once. Repaint the result and error states in
         * every orientation without issuing another network request. */
        Rotation saved_rotation=panel.rotation;
        for (int dir=0;dir<3;dir++) {
            panel.rotation=(Rotation)dir;
            CHECK(render_test(&local,NULL));
        }
        panel.rotation=saved_rotation;
        if (!online) {
            CHECK(lookup_status==WX_RADIO && !city_results.count);
            CHECK(!tap(item_box(s,DONE,0)) && picker_mode==PICK_FIND && render_test(&local,NULL));
        }
    }
    CHECK(lookup_status==WX_OK && city_results.count==1);
    CHECK(!tap(pick_box(s,P_ITEM)) && preview_id==PREVIEW_CITY && render_test(&local,"city-custom-preview"));
    CHECK(active_place==2 && !custom_city[0].place.name);
    CHECK(!tap(item_box(s,RETRY_BUTTON,0)) && active_place==SAVED_CITY && !menu);
    place_load(now);
    CHECK(last_located==1 && active_place==SAVED_CITY && !wcscmp(here()->name,L"Reykjavik") && !local_offset(now));
    CHECK(place_change(2,now) && custom_city[0].place.name);
    place_open();
    CHECK(render_test(&local,"city-saved") && !tap(pick_box(s,P_SAVED)) && preview_id==SAVED_CITY);
    CHECK(render_test(&local,NULL) && !tap(item_box(s,RETRY_BUTTON,0)) && active_place==SAVED_CITY);
    int32_t deg;
    CHECK(!parse_degrees("90.00001",90,&deg) && !parse_degrees("nan",90,&deg));
    CHECK(parse_degrees("-180",180,&deg) && deg==-18000000);
    CHECK(!parse_degrees("1.000001",90,&deg) && !parse_degrees("+",90,&deg));
    CHECK(point_received("78.22,15.64",11));
    CHECK(polar_day(place_at(PREVIEW_CITY),171)==-2 && polar_day(place_at(PREVIEW_CITY),354)==-3);
    CHECK(!point_received("100,100",7));
    CHECK(active_place==SAVED_CITY);
    choice.night=0;
    for (int r=0;r<3;r++) {
        choice.rotation=r;panel.rotation=(Rotation)r;s=logical_size(panel);
        place_open();
        CHECK(render_test(&local,NULL) && !tap(pick_box(s,P_COORD)) && picker_mode==PICK_COORD);
        CHECK(render_test(&local,NULL));
        CHECK(!tap(coord_box(s,5)) && coordinates.field[0][0]=='3' && render_test(&local,NULL));
        CHECK(!tap(coord_box(s,1)) && coordinates.focus==1);
        strcpy(coordinates.field[0],"35.6812");
        strcpy(coordinates.field[1],"139.7671");
        CHECK(render_test(&local,r==CW90?"coord":r==PORTRAIT?"coord-portrait":"coord-reverse"));
        CHECK(!tap(coord_box(s,18)) && choosing_zone && picker_mode==PICK_FIND && render_test(&local,NULL));
        CHECK(!tap(item_box(s,DONE,0)) && !choosing_zone && !coordinates.manual && picker_mode==PICK_COORD && render_test(&local,NULL));
        CHECK(!tap(coord_box(s,18)) && choosing_zone);
        strcpy(city_term,"JDMD");
        CHECK(render_test(&local,r==CW90?"zone-find":r==PORTRAIT?"zone-find-portrait":"zone-find-reverse"));
        CHECK(!tap(pick_box(s,P_WEB)) && !wx.pid && choosing_zone && picker_mode==PICK_FIND);
        CHECK(!tap(pick_box(s,P_ITEM)) && picker_mode==PICK_COORD && !choosing_zone && coordinates.manual==nepal && render_test(&local,NULL));
        CHECK(!tap(item_box(s,RETRY_BUTTON,0)) && coordinates.reference==nepal &&
              preview_id==PREVIEW_CITY && place_at(PREVIEW_CITY)->zone==place_at(nepal)->zone);
        CHECK(draft_city.latitude==3568120 && draft_city.longitude==13976710 && active_place==SAVED_CITY && render_test(&local,NULL));
        CHECK(!tap(item_box(s,DONE,0)) && menu==PLACE_LIST && render_test(&local,NULL));
        CHECK(!tap(coord_box(s,2)) && !coordinates.manual && !coordinates.use_current && render_test(&local,NULL));
        CHECK(!tap(item_box(s,CLOSE,0)) && phone.mode==SHARE_POINT);
        CHECK(render_test(&local,r==CW90?"point-phone":r==PORTRAIT?"point-phone-portrait":NULL));
        CHECK(!tap(item_box(s,RETRY_BUTTON,0)) && phone.state==PHONE_WAIT && share.mode==SHARE_POINT);
        CHECK(phone_encode("http://127.0.0.1:54321/#p0123456789abcdef0123456789abcdef"));
        CHECK(render_test(&local,NULL) && !phone.permit && !share.access.guard);
        CHECK(!tap(item_box(s,DONE,0)) && !phone.mode && render_test(&local,NULL));
        CHECK(!tap(item_box(s,RETRY_BUTTON,0)) && preview_id==PREVIEW_CITY);
        CHECK(render_test(&local,r==CW90?"coord-preview":r==PORTRAIT?"coord-preview-portrait":"coord-preview-reverse"));
        CHECK(active_place==SAVED_CITY && !tap(item_box(s,DONE,0)));
    }
    CHECK(geo_enabled==0 && point_received("78.22,15.64",11));
    CHECK(render_test(&local,"polar-night") && !tap(item_box(s,RETRY_BUTTON,0)));
    place_load(now);
    CHECK(active_place==SAVED_CITY && here()->lat>78 && !wx.data.fetched);
    CHECK(put_pref(GEO_PREF,"bad\n") && !geo_set(1) && !geo_enabled && geo_read()<0);
    CHECK(!unlink(GEO_PREF));
    geo_status=WX_IDLE;
    for (unsigned id=1;id<PLACE_COUNT;id++) {
        CHECK(place_change(id,now) && !wx.enabled);
        struct tm t;
        CHECK(civil_time(now,&t) && civil_day(&t)==local_day(now));
        CHECK(goal_resolve(goal_local(g),&canonical)==GOAL_OK && goal_epoch(canonical)==goal_epoch(g));
        Calendar c=calendar_for(&t);
        CHECK(c.rise>0 && c.rise<c.set);
        if (here()->zone) CHECK(wcsstr(c.lunar,L"UTC"));
        char path[96];
        CHECK(!unlink(weather_path(path)) || errno==ENOENT);
    }
    CHECK(place_change(1,now));
    CHECK(!unlink(PLACE_FILE) && !unlink(WEATHER_PREF));
    place_load(now);
    timer_fixture=NULL;
    menu=CLOCK_VIEW;
    printf("travel=ok %d places x 731 days, %d regions, 6 continents, search, custom, opt-in IP, cancel, DST, local dates, offline, 3 rotations\n",PLACE_COUNT-1,REGIONS);
    return 0;
}
