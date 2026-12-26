static int check_goal_calendar(void)
{
    CHECK(!unlink(GOAL_FILE) || errno==ENOENT);
    Goal g={GOAL_EXAM,{2000,1,1,0,0}},saved;
    CHECK(goal_read(&saved)==0 && goal_epoch(g)==946656000);
    long long epoch=goal_epoch(g);
    int count=0;
    for (int year=2000;year<=2099;year++)
        for (int month=1;month<=12;month++)
            for (int day=1;day<=31;day++) {
                g=(Goal){GOAL_BIRTHDAY,{year,month,day,0,0}};
                if (!goal_valid(g)) continue;
                struct tm t;
                CHECK(goal_epoch(g)==epoch && civil_time((time_t)epoch,&t));
                CHECK(year==t.tm_year+1900 && month==1+t.tm_mon && day==t.tm_mday);
                epoch+=86400;
                count++;
            }
    CHECK(count==36525);
    g=(Goal){GOAL_CUSTOM,{2028,2,29,23,59}};
    CHECK(goal_write(g) && goal_read(&saved)==1 && saved.field[2]==29);
    g.field[0]=2027;
    CHECK(!goal_valid(g) && !goal_write(g) && goal_read(&saved)==1 && saved.field[0]==2028);
    const char *bad[]={"DG1 1 202702290000\n","DG1 2 202804312000\n","DG1 1 202804302400\n",
        "DG1 2 202801012360\n","DG1 3 199901011200\n","DG1 0 202811111111\n",
        "DG2 1 202712312359\n","DG2 0 000000000000\n","DG1 4 202811111111\n","DG1 1 20x801011200\n","DG1 1 202801011200\n+",""};
    for (unsigned i=0;i<sizeof bad/sizeof *bad;i++) {
        CHECK(put_pref(GOAL_FILE,bad[i]) && goal_read(&saved)<0);
        CHECK(!goal_write((Goal){0}) && goal_read(&saved)<0);
    }
    CHECK(!unlink(GOAL_FILE));
    printf("goal-calendar=ok days=%d\n",count);
    return 0;
}

static int check_goal_ui(int r,struct tm t)
{
    Goal eve={GOAL_CUSTOM,{2027,12,31,23,59}};
    TimerNow now={goal_epoch(eve)*1000+23000,5000};
    timer_fixture=&now;
    choice=(Settings){.rotation=r,.font=r,.icons=1,.twelve=r==2};
    panel.rotation=(Rotation)r;
    Point s=logical_size(panel);
    countdown=timer_ready(5);
    menu=GALLERY;
    force_all=need_paint=1;
    CHECK(render_test(&t,NULL));
    CHECK(!tap(item_box(s,SHOW_GOAL,0)) && menu==GOAL_VIEW && !goal.label && !goal_error);
    CHECK(render_test(&t,NULL));
    CHECK(!inject((Point){s.x/2,s.y*795/1000},80) && menu==GOAL_EDIT && render_test(&t,NULL));
    CHECK(draft_goal.field[0]==2028 && draft_goal.field[1]==1 && draft_goal.field[2]==1);
    CHECK(!tap(goal_tag(s,GOAL_EXAM)) && render_test(&t,NULL));
    CHECK(!tap(step_box(s,goal_row(s,1),goal_height(s),2)) && render_test(&t,NULL));
    CHECK(draft_goal.field[1]==2 && draft_goal.label==GOAL_EXAM);
    draft_goal.field[2]=30;
    CHECK(render_test(&t,NULL));
    CHECK(!tap(item_box(s,RETRY_BUTTON,0)) && menu==GOAL_EDIT && !goal.label);
    CHECK(!tap(step_box(s,goal_row(s,2),goal_height(s),1)) && draft_goal.field[2]==29);
    CHECK(render_test(&t,r==0?"goal-edit-portrait":r==1?"goal-edit":NULL));
    CHECK(!tap(item_box(s,RETRY_BUTTON,0)) && menu==GOAL_VIEW && goal.label==GOAL_EXAM);
    CHECK(render_test(&t,r==0?"goal-portrait":r==1?"goal":NULL) && goal_shown==60*86400);
    goal_open();
    CHECK(goal.field[2]==29 && goal.label==GOAL_EXAM);
    CHECK(!tap(goal_action(s,GOAL_SECONDS)) && goal_seconds_until);
    CHECK(render_test(&t,r==1?"goal-seconds":NULL) && goal_shown==60*86400-23);
    now.utc+=1000; now.boot+=1000;
    CHECK(goal_changed() && render_test(&t,NULL) && dw*dh>0 && dw*dh<panel.w*panel.h/5);
    now.utc+=9000; now.boot+=9000;
    CHECK(goal_changed() && render_test(&t,NULL) && !goal_seconds_until);
    now.utc=goal_epoch(goal)*1000-1;
    CHECK(goal_changed() && render_test(&t,NULL) && goal_shown==60);
    now.utc++;
    choice.night=NIGHT_ONLY;
    CHECK(goal_changed() && render_test(&t,r==1?"goal-arrived":NULL) && goal_shown==0);
    now.utc-=61000;
    CHECK(goal_changed() && render_test(&t,NULL) && goal_shown==120);
    CHECK(!tap(goal_action(s,GOAL_CHANGE)) && render_test(&t,NULL));
    CHECK(!tap(goal_tag(s,GOAL_BIRTHDAY)) && render_test(&t,NULL));
    CHECK(!tap(item_box(s,DONE,0)) && goal.label==GOAL_EXAM && render_test(&t,NULL));
    CHECK(!tap(item_box(s,DONE,0)) && menu==GALLERY && render_test(&t,NULL));
    timer_change(timer_start(focus_ready(2,0),now));
    CHECK(render_test(&t,NULL) && !tap(item_box(s,SHOW_GOAL,0)) && menu==GOAL_VIEW);
    CHECK(countdown.round==2 && countdown.state==TIMER_RUNNING && render_test(&t,NULL));
    now.utc+=25*ONE_MINUTE; now.boot+=25*ONE_MINUTE;
    CHECK(timer_tick() && countdown.state==TIMER_FINISHED && menu==TIMER_PAGE && render_test(&t,NULL));
    CHECK(!tap(timer_box(s,TIMER_AGAIN)) && countdown.round==3 && render_test(&t,NULL));
    menu=GALLERY;
    CHECK(render_test(&t,NULL));
    CHECK(!tap(item_box(s,SHOW_GOAL,0)) && goal.label==GOAL_EXAM && render_test(&t,NULL));
    CHECK(!tap(goal_action(s,GOAL_CLEAR)) && goal_confirm && render_test(&t,NULL));
    CHECK(!tap(item_box(s,RESTORE_BUTTON,0)) && goal.label && render_test(&t,NULL));
    CHECK(!tap(goal_action(s,GOAL_CLEAR)) && render_test(&t,NULL));
    CHECK(!tap(item_box(s,RETRY_BUTTON,0)) && !goal.label && !goal_error);
    CHECK(goal_read(&goal)==1 && !goal.label);
    goal_begin_edit();
    CHECK(render_test(&t,NULL) && !tap(item_box(s,CLOSE,0)) && draft_calendar);
    CHECK(render_test(&t,r==CW90?"goal-date":r==PORTRAIT?"goal-date-portrait":"goal-date-reverse"));
    CHECK(!tap(item_box(s,RETRY_BUTTON,0)) && calendar_goal(goal));
    CHECK(goal_read(&goal)==1 && calendar_goal(goal) && goal_local(goal).field[2]==goal.field[2]);
    CHECK(render_test(&t,r==CW90?"goal-days":NULL) && goal_shown==86400);
    CHECK(!tap(goal_action(s,GOAL_SECONDS)) && !goal_seconds_until);
    CHECK(!tap(goal_action(s,GOAL_CHANGE)) && draft_calendar && render_test(&t,NULL));
    CHECK(!tap(item_box(s,CLOSE,0)) && !draft_calendar && draft_goal.field[3]==9);
    CHECK(!unlink(GOAL_FILE) && !unlink(TIMER_FILE));
    countdown=timer_ready(5);
    menu=CLOCK_VIEW;
    timer_fixture=NULL;
    printf("goal-ui=ok rotation=%d\n",r);
    return 0;
}
