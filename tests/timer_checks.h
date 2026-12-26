/* Deterministic clocks, never wait an hour or adjust the computer's time. */
static int check_countdown(void)
{
    TimerNow now={1800000000000LL,11000};
    Countdown run=timer_start(timer_ready(24),now);
    CHECK(timer_remaining(run,now)==1440000);
    TimerNow later={now.utc-7200000,now.boot+60501};
    CHECK(timer_remaining(run,later)==1379499);
    CHECK(timer_minutes(60001)==2 && timer_minutes(60000)==1 && !timer_minutes(0));
    CHECK(timer_delay(60001,1,15000)==1 && timer_delay(60001,0,15000)==15000);
    CHECK(timer_delay(1234,0,15000)==1234 && timer_delay(0,1,15000)==1);
    Countdown paused=timer_pause(run,later);
    CHECK(paused.state==TIMER_PAUSED && !paused.due_boot && !paused.due_utc);
    later.boot+=86400000; later.utc+=86400000;
    CHECK(timer_remaining(paused,later)==1379499 && !timer_remaining(run,later));
    CHECK(timer_pause(run,later).state==TIMER_FINISHED);
    CHECK(timer_restore(run,later).state==TIMER_FINISHED);
    CHECK(timer_remaining(timer_start(paused,later),later)==1379499);
    TimerNow reboot={now.utc+40001,300};
    CHECK(timer_remaining(timer_restore(run,reboot),reboot)==1440000-40001);
    reboot.utc=now.utc-60000;
    CHECK(timer_remaining(timer_restore(run,reboot),reboot)==1440000);
    now.boot=-1;
    run=timer_start(timer_ready(1),now);
    CHECK(!run.due_boot);
    now.utc+=59999;
    CHECK(timer_remaining(run,now)==1);
    ++now.utc;
    CHECK(!timer_remaining(run,now));
    Countdown saved;
    CHECK(!unlink(OLD_TIMER_FILE) || errno==ENOENT);
    CHECK(!unlink(DT2_FILE) || errno==ENOENT);
    CHECK(!unlink(DT3_FILE) || errno==ENOENT);
    CHECK(!unlink(DT4_FILE) || errno==ENOENT);
    CHECK(!unlink(TIMER_FILE) || errno==ENOENT);
    CHECK(timer_read(&saved)==0);
    CHECK(put_pref(OLD_TIMER_FILE,"DT1 0 01 0000000000000 0000000\n"));
    CHECK(timer_read(&saved)==1 && saved.minutes==1 && !saved.round);
    CHECK(timer_write(paused) && timer_read(&saved)==1 && saved.paused_ms==paused.paused_ms);
    CHECK(!unlink(TIMER_FILE) && timer_read(&saved)==1 && saved.minutes==1);
    CHECK(put_pref(DT2_FILE,"DT2 0 25 0000000000000 0000000 10\n"));
    timer_load();
    CHECK(!timer_error && countdown.round==1 && countdown.minutes==25 && !countdown.rest);
    CHECK(put_pref(DT2_FILE,"DT2 0 26 0000000000000 0000000 10\n"));
    CHECK(timer_read(&saved)==-1 && !timer_write(run));
    CHECK(!unlink(DT2_FILE));
    CHECK(!unlink(OLD_TIMER_FILE));
    CHECK(put_pref(DT3_FILE,"DT3 0 25 0000000000000 0000000 10 250515\n"));
    CHECK(timer_read(&saved)==1 && saved.round==1 && !saved.watch);
    CHECK(timer_write(saved) && timer_read(&saved)==1 && !unlink(TIMER_FILE));
    CHECK(!unlink(DT3_FILE));
    CHECK(put_pref(DT4_FILE,"DT4 0 05 0000000000000 0000000000000 00 250515 10\n"));
    timer_load(); timer_entry();
    CHECK(!timer_error && countdown.round==1 && !countdown.watch && !unlink(DT4_FILE));
    menu=CLOCK_VIEW;
    CHECK(timer_write(run) && timer_read(&saved)==1 && saved.due_utc==run.due_utc && !saved.due_boot);
    CHECK(timer_write(timer_ready(99)) && timer_read(&saved)==1 && saved.minutes==99);
    CHECK(!timer_write(timer_ready(0)) && !timer_write(timer_ready(100)));
    const char *bad[]={
        "DT4 0 25 0000000000000 0000000000000 10 250515 10\n",
        "DT4 0 25 0000000000000 0000000000000 00 250515 02\n",
        "DT4 0 25 0000000000000 0000000000001 00 250515 10\n","", "DT1 1", "DT1 0 00 0000000000000 0000000\n",
        "DT1 4 60 0000000000000 0000000\n", "DT1 1 60 0000000000000 0000000\n",
        "DT1 2 01 0000000000000 0060001\n", "DT1 2 01 0000000000000 0000000\n",
        "DT1 3 01 1234567890123 0000000\n", "DT1 0 0x 0000000000000 0000000\n",
        "DT1 1 99 1234567890123 0000000\n+", "DT2 0 01 0000000000000 0000000 01\n",
        "DT2 1 25 1234567890123 0000000 50\n", "DT2 2 25 0000000000000 0030000 11\n",
        "DT2 3 05 0000000000000 0000000 41\n", "DT2 2 25 0000000000000 0000000 10\n",
        "DT2 1 00 0000000000000 0000000 00\n", "DT2 0 05 0000000000000 0000000 11\n",
        "DT3 0 25 0000000000000 0000000 10 250015\n","DT3 0 25 0000000000000 0000000 10 260515\n",
        "DT3 1 05 1234567890123 0000000 41 250515\n","DT3 0 25 0000000000000 0000000 10 2505x5\n"};
    for (size_t i=0;i<sizeof bad/sizeof *bad;i++) {
        CHECK(put_pref(TIMER_FILE,bad[i]) && timer_read(&saved)==-1);
        CHECK(!timer_write(run) && timer_read(&saved)==-1);
    }
    timer_load();
    CHECK(timer_error && countdown.state==TIMER_READY);
    CHECK(!unlink(TIMER_FILE));
    timer_load();
    CHECK(!timer_error);
    puts("timer-model-storage=ok");
    return 0;
}

static int check_timer_ui(int r,struct tm t)
{
    TimerNow now={1800000000000LL,300000};
    timer_fixture=&now;
    int writes=fixture->writes;
    choice=(Settings){.rotation=r,.font=r,.icons=1};
    panel.rotation=(Rotation)r;
    Point s=logical_size(panel);
    menu=CLOCK_VIEW;
    need_paint=force_all=1;
    CHECK(render_test(&t,NULL) && !tap_menu(s,&t));
    CHECK(!tap(item_box(s,SHOW_GOAL,0)) && menu==GOAL_VIEW && render_test(&t,NULL));
    CHECK(!tap(item_box(s,DONE,0)) && menu==GALLERY && render_test(&t,NULL));
    menu=TIMER_PAGE;
    CHECK(timer_stays_open());
    CHECK(render_test(&t,NULL));
    for (int i=0;i<6;i++) {
        CHECK(!tap(timer_box(s,TIMER_PRESET+i)) && countdown.minutes==presets[i]);
        CHECK(render_test(&t,NULL));
    }
    CHECK(!tap(timer_box(s,TIMER_PRESET+3)) && countdown.minutes==24);
    CHECK(render_test(&t,r==0?"timer-portrait":r==1?"timer":NULL));
    CHECK(!tap(timer_box(s,TIMER_MORE)) && countdown.minutes==25 && render_test(&t,NULL));
    CHECK(!tap(timer_box(s,TIMER_LESS)) && countdown.minutes==24 && render_test(&t,NULL));
    countdown.minutes=99;
    CHECK(!tap(timer_box(s,TIMER_MORE)) && countdown.minutes==99);
    countdown.minutes=1;
    CHECK(!tap(timer_box(s,TIMER_LESS)) && countdown.minutes==1);
    CHECK(!tap(timer_box(s,TIMER_PRESET+1)) && render_test(&t,NULL));
    CHECK(!tap(timer_box(s,TIMER_PRIMARY)) && timer_stays_open() && !timer_error);
    CHECK(countdown.state==TIMER_RUNNING && render_test(&t,r==1?"timer-running":NULL));
    CHECK(timer_shown==10);
    struct stat before,after;
    CHECK(!stat(TIMER_FILE,&before));
    now.utc+=60000; now.boot+=60000;
    CHECK(!timer_tick() && render_test(&t,NULL) && timer_shown==9);
    CHECK(dw>0 && dh>0 && dw*dh<panel.w*panel.h/4);
    printf("timer-region=%dx%d\n",dw,dh);
    CHECK(!stat(TIMER_FILE,&after) && before.st_ino==after.st_ino);
    now.utc+=12340; now.boot+=12340;
    CHECK(!tap(timer_box(s,TIMER_PRIMARY)) && countdown.state==TIMER_PAUSED);
    CHECK(countdown.paused_ms==527660 && !timer_error);
    CHECK(render_test(&t,r==0?"timer-paused-portrait":r==1?"timer-paused":NULL));
    now.utc+=3600000; now.boot+=3600000;
    timer_load();
    CHECK(countdown.paused_ms==527660);
    CHECK(!tap(timer_box(s,TIMER_PRIMARY)) && countdown.state==TIMER_RUNNING && render_test(&t,NULL));
    now.utc-=7200000;
    timer_exit();
    timer_load();
    CHECK(timer_remaining(countdown,now)==527660);
    CHECK(!tap(timer_box(s,TIMER_CANCEL)) && timer_prompt==TIMER_CANCEL && render_test(&t,NULL));
    CHECK(!tap(timer_box(s,TIMER_KEEP)) && !timer_prompt && render_test(&t,NULL));
    CHECK(!tap(timer_box(s,TIMER_AGAIN)) && timer_prompt==TIMER_AGAIN);
    CHECK(render_test(&t,r==1?"timer-confirm":NULL));
    CHECK(!tap(timer_box(s,TIMER_CONFIRM)) && timer_remaining(countdown,now)==600000);
    CHECK(render_test(&t,NULL));
    CHECK(!tap(item_box(s,DONE,0)) && !menu && render_test(&t,NULL));
    now.utc+=540001; now.boot+=540001;
    CHECK(!tap_menu(s,&t) && !tap(item_box(s,RESUME_TIMER,0)));
    choice.night=NIGHT_ONLY;
    CHECK(render_test(&t,r==0?"timer-night-portrait":r==1?"timer-night":NULL) && timer_shown==1);
    CHECK(!tap(item_box(s,DONE,0)) && !menu && render_test(&t,NULL));
    covered=1;
    now.utc+=70000; now.boot+=70000;
    CHECK(!timer_tick() && countdown.state==TIMER_RUNNING);
    covered=0;
    CHECK(timer_tick() && timer_stays_open() && countdown.state==TIMER_FINISHED);
    CHECK(render_test(&t,r==0?"timer-end-portrait":NULL));
    menu=CLOCK_VIEW; timer_load();
    CHECK(menu==TIMER_PAGE && countdown.state==TIMER_FINISHED);
    CHECK(!tap(item_box(s,DONE,0)) && menu==TIMER_PAGE);
    choice.night=DAY_ONLY;
    CHECK(render_test(&t,r==1?"timer-end":NULL));
    CHECK(!tap(timer_box(s,TIMER_AGAIN)) && countdown.state==TIMER_RUNNING && render_test(&t,NULL));
    now.utc+=600000; now.boot+=600000;
    CHECK(!tap(timer_box(s,TIMER_PRIMARY)) && countdown.state==TIMER_FINISHED && render_test(&t,NULL));
    CHECK(!tap(timer_box(s,TIMER_PRIMARY)) && menu==TIMER_PAGE && countdown.state==TIMER_READY);
    CHECK(render_test(&t,NULL));
    CHECK(tap(item_box(s,DONE,0))==1);
    CHECK(!tap(timer_box(s,TIMER_PRIMARY)) && render_test(&t,NULL));
    CHECK(!tap(timer_box(s,TIMER_CANCEL)) && render_test(&t,NULL));
    CHECK(!tap(timer_box(s,TIMER_CONFIRM)) && timer_stays_open() && render_test(&t,NULL));
    CHECK(!timer_error && countdown.state==TIMER_READY && fixture->writes==writes);
    CHECK(timer_write(timer_start(timer_ready(1),now)));
    now.utc+=60001; now.boot=1;
    menu=CLOCK_VIEW; timer_load();
    CHECK(menu==TIMER_PAGE && countdown.state==TIMER_FINISHED);
    CHECK(!unlink(TIMER_FILE));
    timer_load();
    timer_fixture=NULL;
    printf("timer-ui=ok rotation=%d\n",r);
    return 0;
}
