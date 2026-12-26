static int check_focus(int r,struct tm t)
{
    TimerNow now={1800000000000LL,30000};
    timer_fixture=&now;
    choice=(Settings){.rotation=r,.font=r,.icons=1};
    panel.rotation=(Rotation)r;
    Point s=logical_size(panel);
    menu=TIMER_PAGE;
    force_all=need_paint=1;
    CHECK(render_test(&t,NULL));
    CHECK(!tap(timer_tab(s,FOCUS_TAB)) && countdown.round==1 && !countdown.rest);
    CHECK(render_test(&t,r==0?"focus-portrait":r==1?"focus":NULL));
    CHECK(!tap(timer_box(s,TIMER_PRIMARY)) && countdown.state==TIMER_RUNNING);
    CHECK(render_test(&t,r==1?"focus-running":NULL));
    CHECK(!tap(timer_tab(s,FOCUS_TAB)) && countdown.round==1 && countdown.state==TIMER_RUNNING);
    now.utc+=1234; now.boot+=1234;
    CHECK(!tap(timer_box(s,TIMER_PRIMARY)) && countdown.state==TIMER_PAUSED);
    CHECK(render_test(&t,NULL));
    timer_load();
    CHECK(countdown.round==1 && countdown.paused_ms==25*ONE_MINUTE-1234 && !timer_error);
    CHECK(!tap(timer_box(s,TIMER_PRIMARY)) && render_test(&t,NULL));
    for (int i=1;i<=4;i++) {
        CHECK(countdown.round==i && countdown.minutes==25 && !countdown.rest);
        now.utc+=86400000; now.boot+=86400000;
        timer_load();
        CHECK(countdown.state==TIMER_FINISHED && countdown.round==i && !countdown.rest);
        CHECK(!timer_tick() && !timer_error && timer_stays_open());
        CHECK(render_test(&t,i==4 && r==1?"focus-long":NULL));
        CHECK(!tap(timer_box(s,TIMER_PRIMARY)) && countdown.state==TIMER_RUNNING);
        CHECK(countdown.rest && countdown.round==i && countdown.minutes==(i==4?15:5));
        CHECK(render_test(&t,NULL));
        if (i==2) {
            CHECK(!tap(timer_box(s,TIMER_AGAIN)) && timer_prompt && render_test(&t,NULL));
            CHECK(!tap(timer_box(s,TIMER_CONFIRM)) && countdown.state==TIMER_READY);
            CHECK(countdown.round==3 && !countdown.rest && render_test(&t,NULL));
        } else {
            now.utc+=900000; now.boot+=900000;
            CHECK(timer_tick() && countdown.state==TIMER_FINISHED && countdown.rest);
            CHECK(render_test(&t,i==4 && r==0?"focus-end-portrait":NULL));
        }
        CHECK(!tap(timer_box(s,TIMER_PRIMARY)) && countdown.state==TIMER_RUNNING && !timer_error);
        CHECK(render_test(&t,NULL));
    }
    CHECK(countdown.round==1 && !countdown.rest);
    now.utc+=1500000; now.boot+=1500000;
    CHECK(timer_tick() && render_test(&t,NULL));
    CHECK(!tap(timer_box(s,TIMER_AGAIN)) && countdown.state==TIMER_READY && countdown.round==2);
    CHECK(render_test(&t,NULL));
    CHECK(!tap(timer_tab(s,FOCUS_RESET)) && timer_prompt && render_test(&t,NULL));
    CHECK(!tap(timer_box(s,TIMER_CONFIRM)) && countdown.round==1 && render_test(&t,NULL));
    CHECK(!tap(timer_tab(s,FOCUS_EDIT)) && menu==FOCUS_PREFS && render_test(&t,NULL));
    CHECK(!tap(step_box(s,duration_y(s,0),duration_height(s),0)) && render_test(&t,NULL));
    CHECK(!tap(item_box(s,DONE,0)) && countdown.minutes==25 && render_test(&t,NULL));
    CHECK(!tap(timer_tab(s,FOCUS_EDIT)) && menu==FOCUS_PREFS && render_test(&t,NULL));
    for (int i=0;i<3;i++) {
        CHECK(!tap(step_box(s,duration_y(s,i),duration_height(s),i==1?1:3)));
        CHECK(render_test(&t,NULL));
    }
    CHECK(render_test(&t,r==0?"durations-portrait":r==1?"durations":NULL));
    fixture->usb=1;
    CHECK(!tap(item_box(s,RETRY_BUTTON,0)) && duration_error && countdown.minutes==25 && render_test(&t,NULL));
    fixture->usb=0;
    CHECK(!tap(item_box(s,RETRY_BUTTON,0)) && menu==TIMER_PAGE && !duration_error);
    timer_load();
    CHECK(countdown.minutes==30 && focus_length(2,1)==4 && focus_length(4,1)==20);
    CHECK(render_test(&t,r==1?"focus-custom":NULL));
    CHECK(!tap(timer_box(s,TIMER_PRIMARY)) && timer_remaining(countdown,now)==1800000);
    for (int i=1;i<=4;i++) {
        now.utc+=1800000; now.boot+=1800000;
        CHECK(timer_tick() && render_test(&t,NULL));
        CHECK(!tap(timer_box(s,TIMER_PRIMARY)) && !timer_error && countdown.round==i && countdown.rest);
        timer_load();
        CHECK(timer_remaining(countdown,now)==(i==4?20:4)*ONE_MINUTE);
        now.utc+=1200000; now.boot+=1200000;
        CHECK(timer_tick() && render_test(&t,NULL));
        CHECK(!tap(timer_box(s,TIMER_PRIMARY)) && countdown.minutes==30 && !countdown.rest);
    }
    timer_change(focus_ready(1,0));
    CHECK(render_test(&t,NULL) && !tap(timer_tab(s,FOCUS_EDIT)) && render_test(&t,NULL));
    draft_plan.minutes[0]=2; draft_plan.minutes[1]=97;
    CHECK(!tap(step_box(s,duration_y(s,0),duration_height(s),0)) && render_test(&t,NULL));
    CHECK(!tap(step_box(s,duration_y(s,1),duration_height(s),3)) && render_test(&t,NULL));
    CHECK(draft_plan.minutes[0]==1 && draft_plan.minutes[1]==99);
    CHECK(!tap(item_box(s,RESTORE_BUTTON,0)) && render_test(&t,NULL));
    CHECK(!tap(item_box(s,RETRY_BUTTON,0)) && countdown.minutes==25 && render_test(&t,NULL));
    CHECK(focus_length(1,1)==5 && focus_length(4,1)==15);
    printf("duration-plan=ok rotation=%d\n",r);
    CHECK(!tap(timer_tab(s,SHORT_TAB)) && !countdown.round && !timer_error);
    CHECK(!unlink(TIMER_FILE));
    timer_fixture=NULL;
    printf("focus-4-rounds=ok rotation=%d\n",r);
    return 0;
}
