static int study_contains(uint32_t pos)
{
    int first=study.page*study.rows, after=first+study.rows;
    if (after>study.lines) after=study.lines;
    return study.starts[first]<=pos && pos<study.starts[after];
}

static int check_guide_dispatch(void)
{
    const char *launcher="tech.hackerdude.shell_integration.launcher",*kpp="com.lab126.KPPMainApp";
    const char *home="com.lab126.booklet.home",*reader="com.lab126.booklet.reader";
    const char *other="unrelated-app";
#define GUIDE_CASE(...) do { guide_fixture=(__typeof__(guide_fixture)){__VA_ARGS__}; guide_dispatch(); } while(0)
    GUIDE_CASE(.apps={launcher,home,launcher,home,home,reader,reader,reader});
    CHECK(guide_fixture.starts==1 && guide_fixture.reads==8 && guide_fixture.elapsed==2970);
    GUIDE_CASE(.apps={kpp,kpp,reader,home,home},.view="KPP_HOME");
    CHECK(guide_fixture.starts==1 && guide_fixture.reads==5);
    GUIDE_CASE(.apps={kpp,kpp},.view="KPP_LIBRARY",.reject=1);
    CHECK(guide_fixture.starts==1 && guide_fixture.reads==2);
    GUIDE_CASE(.apps={home,home},.missing=1);
    CHECK(!guide_fixture.starts);
    GUIDE_CASE(.apps={home,other,home,home});
    CHECK(!guide_fixture.starts && guide_fixture.reads==2);
    GUIDE_CASE(.apps={reader});
    CHECK(!guide_fixture.starts);
    GUIDE_CASE(.apps={kpp,kpp},.view="KPP_READER");
    CHECK(!guide_fixture.starts);
    GUIDE_CASE(.apps={launcher,launcher,NULL,NULL,NULL,reader});
    CHECK(guide_fixture.starts==1 && guide_fixture.reads==8);
    GUIDE_CASE(.apps={launcher,NULL,NULL,reader});
    CHECK(!guide_fixture.starts && guide_fixture.reads==4);
    GUIDE_CASE(.apps={launcher,NULL,NULL,launcher,NULL,NULL,other});
    CHECK(!guide_fixture.starts);
    GUIDE_CASE(.apps={launcher,launcher,NULL,NULL,NULL},.asleep=1);
    CHECK(!guide_fixture.starts);
    GUIDE_CASE(.apps={launcher,launcher,launcher,launcher,launcher,launcher,
                       launcher,launcher,launcher,launcher,launcher,launcher});
    CHECK(!guide_fixture.starts && guide_fixture.reads==12);
    GUIDE_CASE(.view="KPP_LIBRARY");
    CHECK(guide_fixture.starts==1 && guide_fixture.reads==5);
    GUIDE_CASE(.view="KPP_READER");
    CHECK(!guide_fixture.starts && guide_fixture.reads==1);
    GUIDE_CASE(.apps={NULL,NULL,other});
    CHECK(!guide_fixture.starts && guide_fixture.reads==3);
    GUIDE_CASE(.apps={NULL,NULL,reader});
    CHECK(!guide_fixture.starts);
    GUIDE_CASE(.apps={NULL,NULL,NULL,reader});
    CHECK(guide_fixture.starts==1 && guide_fixture.reads==6);
    GUIDE_CASE(.apps={kpp,kpp,kpp,reader});
    CHECK(guide_fixture.starts==1 && guide_fixture.reads==6);
    GUIDE_CASE(.asleep=1);
    CHECK(!guide_fixture.starts);
    GUIDE_CASE(.asleep=2);
    CHECK(!guide_fixture.starts);
    GUIDE_CASE(.slow=1);
    CHECK(!guide_fixture.starts);
    GUIDE_CASE(.apps={kpp,kpp},.view="OTHER");
    CHECK(!guide_fixture.starts);
#undef GUIDE_CASE
    puts("guide=handoff-tests-ok");
    return 0;
}

static int check_study(void)
{
    CHECK(check_guide_dispatch()==0);
    struct tm t={.tm_year=126,.tm_mon=11,.tm_mday=20,.tm_yday=353,.tm_wday=0,.tm_hour=10,.tm_min=28};
    choice=(Settings){.rotation=CW90,.font=1,.icons=1};
    CHECK(!unlink(STUDY_FILE) || errno==ENOENT);
    CHECK(!unlink(STUDY_SIZE_FILE) || errno==ENOENT);
    study_load(0);
    CHECK(sizeof(StudyPrefs)==528 && !study.size && !study.size_warn);
    CHECK(study.data && study.pref.position==study.data->offset[1] && timer_stays_open());
    CHECK(!study_valid(study.data,543));
    StudyPrefs invalid=study.pref;
    invalid.position=study.data->offset[S_FIRST_HELP];
    CHECK(!study_prefs_valid(&invalid));
    int writes=fixture->writes;
    for (int r=0;r<3;r++) {
        panel.rotation=(Rotation)active_rotation();
        CHECK((int)panel.rotation==r && choice.rotation==CW90);
        Point s=logical_size(panel);
        force_all=need_paint=1;
        const uint32_t *off=study.data->offset;
        for (int size=0;size<3;size++) {
            study.size=size;
            for (int i=0;i<S_SECTIONS;i++) {
                study_layout(s,off[i]);
                CHECK(study.lines>0 && study.section==i && study.starts[study.lines]==off[i+1]);
                CHECK(study.cols<=29 && study.cols*study.em<=s.x-104);
                CHECK(study.rows*(study.em+10)<=s.y-326);
                for (int j=0;j<study.lines;j++) {
                    CHECK(study.starts[j]<study.starts[j+1]);
                    CHECK(study_line_end(j)<=study.starts[j]+study.cols);
                }
                study_layout(s,off[i+1]-1);
                CHECK(study_contains(off[i+1]-1));
            }
        }
        study.size=0;
        study.pref.position=off[1];study.view=S_HOME;
        CHECK(render_test(&t,r==PORTRAIT?"study-portrait":r==CW90?"study":"study-reverse"));
        CHECK(!study_input(s,(Point){s.x*.5,250}) && study.view==S_HOME && !study_launch);
        CHECK(!study_input(s,(Point){s.x*.5,746}) && !study_launch);
        CHECK(inject((Point){12,12},2100)==1 && !study_launch);
        for(int i=S_CLOCK;i<=S_NOTES;i++) {
            CHECK(tap(study_box(s,i))==1 && study_launch==i);
            study_launch=0;
        }
        CHECK(tap(study_box(s,S_EXIT))==1 && !study_launch);
#define STUDY_TAP(target) CHECK(!tap(study_box(s,target)) && render_test(&t,NULL))
        news=(NewsView){.fd=-1,.article=-1};
        STUDY_TAP(S_BRIEF);
        CHECK(study.view==S_NEWS && news.pid && !news_feed()->count);
        struct pollfd response={news.fd,POLLIN,0};
        CHECK(poll(&response,1,4000)>0 && news_service(monotonic_ms(),1));
        CHECK(!news.pid && news.fd<0 && !news_feed()->count && news.status!=WX_WORKER);
        CHECK(news.status==WX_RADIO || news.status==WX_OFFLINE || news.status==WX_POWER);
        CHECK(render_test(&t,r==PORTRAIT?"news-offline-portrait":"news-offline"));
        NewsReply *brief=news_feed();
        const char *headlines[]={
            "离线语音识别尝试在旧款设备上运行",
            "开源工具为长文档增加逐段校对功能",
            "电子纸阅读助手试验按章节整理书签",
            "图像模型评测加入小字号中文排版",
            "研究团队公开多语言检索测试方法"
        };
        for (int k=0;k<5;k++) {
            NewsItem *it=&brief->entries[k];
            strcpy(it->title,headlines[k]);
            strcpy(it->source,"端侧研究室");
            strcpy(it->original,"https://aihot.news/hot");
            strcpy(it->text,"这是一篇排版示例。研究小组尝试将语音识别放在旧款设备上运行。断开网络后，设备依然可以把一段录音转成文字。研究人员接下来会比较不同环境下的识别效果和电量消耗。");
        }
        brief->count=5;
        news.status=WX_OK;
        CHECK(render_test(&t,r==PORTRAIT?"news-portrait":r==CW90?"news":"news-reverse"));
#define NEWS_TAP(target) CHECK(!tap(news_box(s,target)) && render_test(&t,NULL))
        NEWS_TAP(NEWS_ROW);
        CHECK(news.article==0 && !news.more);
        CHECK(render_test(&t,r==PORTRAIT?"news-detail-portrait":"news-detail"));
        NEWS_TAP(NEWS_QR);
        CHECK(news.qr && render_test(&t,r==PORTRAIT?"news-qr-portrait":"news-qr"));
        NEWS_TAP(NEWS_BACK);
        CHECK(!news.qr && news.article==0);
        for (int k=0;k<80;k++) strcat(brief->entries[1].text,"这是一段用于检验长文翻页效果的测试。");
        NEWS_TAP(NEWS_NEXT);
        CHECK(news.article==1 && news.more);
        NEWS_TAP(NEWS_NEXT);
        CHECK(news.article==1 && news.page==1);
        NEWS_TAP(NEWS_PREV);
        NEWS_TAP(NEWS_BACK);
        NEWS_TAP(NEWS_ROW+4);
        CHECK(news.article==4);
        NEWS_TAP(NEWS_BACK);
        news.next[N_DAILY]=monotonic_ms()+60000;
        news.feeds[N_DAILY]=*brief;
        strcpy(news.feeds[N_DAILY].date,"2026-12-26");
        news.feeds[N_DAILY].count=3;
        NEWS_TAP(NEWS_TAB_DAILY);
        CHECK(news.tab==N_DAILY && render_test(&t,r==PORTRAIT?"news-daily-portrait":"news-daily"));
        NEWS_TAP(NEWS_BACK);
        CHECK(study.view==S_HOME && !study_launch);
#undef NEWS_TAP
        memset(&guide_fixture,0,sizeof guide_fixture);
        Box guide=study_box(s,S_GUIDE);
        CHECK(inject((Point){guide.x+20,guide.y+20},2100)==1 && !study_launch);
        CHECK(tap(guide)==1 && study_launch==S_GUIDE && study.view==S_HOME);
        CHECK(!guide_fixture.starts && study.pref.position==off[1]);
        study_launch=0;
        StudyData *saved_data=study.data;
        study.data=NULL;
        CHECK(tap(guide)==1 && study_launch==S_GUIDE);
        study_launch=0;
        guide_fixture.missing=1;
        STUDY_TAP(S_GUIDE);
        CHECK(study.view==S_GUIDE_INFO && !study_launch);
        STUDY_TAP(S_QUICK);
        CHECK(study.view==S_GUIDE_INFO && tap(study_box(s,S_LEAVE))==1 && !study_launch);
        STUDY_TAP(S_RETURN);
        study.data=saved_data;
        STUDY_TAP(S_GUIDE);
        CHECK(study.view==S_GUIDE_INFO && study.pref.position==off[1]);
        CHECK(render_test(&t,r==PORTRAIT?"guide-open-portrait":r==CW90?"guide-open":"guide-open-reverse"));
        STUDY_TAP(S_QUICK);
        CHECK(study.view==S_HELP && !study.group && !study_launch);
        guide_fixture.missing=0;
        CHECK(!study_launch && !guide_fixture.starts && study.pref.position==off[1]);
        CHECK(study.view==S_HELP && !study.group && render_test(&t,r==PORTRAIT?"guide-index-portrait":"guide-index"));
        for (int g=0;g<GUIDE_CHAPTERS;g++) {
            STUDY_TAP(S_ROW+g);
            CHECK(study.group==g+1);
            if (g==2) CHECK(render_test(&t,r==PORTRAIT?"guide-city-portrait":"guide-city"));
            for (unsigned j=0;j<guide_chapters[g].count;j++) {
                STUDY_TAP(S_ROW+j);
                CHECK(study.view==S_READ && study.section==(int)(S_FIRST_HELP+guide_chapters[g].first+j));
                CHECK(study.pref.position==off[1]);
                if (g==2 && j==1) CHECK(render_test(&t,r==PORTRAIT?"guide-read-portrait":"guide-read"));
                STUDY_TAP(S_INDEX);
                CHECK(study.view==S_HELP && study.group==g+1);
            }
            STUDY_TAP(S_EXIT);
            CHECK(study.view==S_HELP && !study.group);
        }
        STUDY_TAP(S_ROW);STUDY_TAP(S_ROW);STUDY_TAP(S_SELECT);
        CHECK(study.view==S_HELP && !study.group);
        STUDY_TAP(S_ROW+GUIDE_CHAPTERS-1);
        STUDY_TAP(S_ROW+guide_chapters[GUIDE_CHAPTERS-1].count-1);
        CHECK(study.section==S_SECTIONS-1 && study.pref.position==off[1]);
        STUDY_TAP(S_SIZE);
        CHECK(study.section==S_SECTIONS-1 && study.pref.position==off[1] && study.size==1);
        STUDY_TAP(S_SIZE);
        STUDY_TAP(S_SIZE);
        STUDY_TAP(S_RETURN);
        /* Retain regression tests for the archived reader without exposing it on the launcher. */
        study.view=S_TOC;study.group=0;
        CHECK(study.view==S_TOC && render_test(&t,r==PORTRAIT?"study-toc-portrait":"study-toc"));
        for (int i=0;i<9;i++) study_turn(s,1);
        STUDY_TAP(S_ROW+9);
        CHECK(study.section==100);
        STUDY_TAP(S_INDEX);
        for (int i=0;i<9;i++) study_turn(s,-1);
        STUDY_TAP(S_ROW);
        CHECK(study.section==1 && !study.page && render_test(&t,r==PORTRAIT?"study-read-portrait":"study-read"));
        STUDY_TAP(S_NEXT);
        CHECK(study.page==1);
        STUDY_TAP(S_PREV);
        CHECK(!study.page);
        STUDY_TAP(S_SELECT);
        Point line={90,325};
        CHECK(study.selecting && !inject(line,60) && study.pref.count==1 && render_test(&t,NULL));
        uint32_t saved=study.pref.marks[0].start;
        CHECK(study.pref.position==saved && study.anchor==saved);
        STUDY_TAP(S_RETURN);
        study_close();study_load(0);
        CHECK(study.pref.count==1 && study.pref.marks[0].start==saved);
        study.view=S_MARKS;study.group=0;
        CHECK(study.view==S_MARKS && render_test(&t,r==PORTRAIT?"study-marks-portrait":"study-marks"));
        STUDY_TAP(S_ROW);
        CHECK(study.pref.position==saved);
        STUDY_TAP(S_SIZE);
        CHECK(study.size==1 && study_contains(saved) && study.pref.position==saved);
        CHECK(render_test(&t,r==PORTRAIT?"study-large-portrait":r==CW90?"study-large":"study-large-reverse"));
        STUDY_TAP(S_SIZE);
        CHECK(study.size==2 && study_contains(saved) && study.pref.marks[0].start==saved);
        CHECK(study.cols>=16 && study.em==60);
        CHECK(render_test(&t,r==PORTRAIT?"study-xl-portrait":r==CW90?"study-xl":"study-xl-reverse"));
        for (int k=0;k<3;k++) {
            STUDY_TAP(S_READ_ROTATE);
            s=logical_size(panel);
            CHECK(study_rotation==(r+1+k)%3 && study_contains(saved) && study.pref.position==saved);
        }
        study_close();study_load(0);
        CHECK(study.size==2 && !study.size_warn && study.pref.position==saved && study.pref.count==1);
        study_layout(s,study.pref.position);CHECK(render_test(&t,NULL));
        STUDY_TAP(S_SIZE);
        CHECK(study.size==0 && study_contains(saved));
        STUDY_TAP(S_SELECT);
        CHECK(!inject(line,60) && !study.pref.count && render_test(&t,NULL));
        STUDY_TAP(S_NEXT);
        uint32_t pos=study.pref.position;
        STUDY_TAP(S_RETURN);
        STUDY_TAP(S_ROTATE);
        CHECK(study_rotation==(r+1)%3 && !study.warn);
        study_close();study_load(0);
        CHECK(study.data && !study.warn && study.pref.position==pos && study_rotation==(r+1)%3);
        s=logical_size(panel);
        study_layout(s,study.pref.position);CHECK(render_test(&t,NULL));
        CHECK(study_contains(pos));
        STUDY_TAP(S_RETURN);
        study.view=S_TOC;study.group=0;
        CHECK(render_test(&t,NULL));
        STUDY_TAP(S_ROW);
        CHECK(!inject((Point){s.x-70,390},50) && study.page==1 && render_test(&t,NULL));
        CHECK(!inject((Point){70,390},50) && study.page==0 && render_test(&t,NULL));
        STUDY_TAP(S_RETURN);
#undef STUDY_TAP
    }
    CHECK(fixture->writes==writes);
    study_layout(logical_size(panel),study.data->offset[1]);
    study_save();
    for (int i=0;i<4;i++) study_turn(logical_size(panel),1);
    CHECK(study.dirty);
    study_turn(logical_size(panel),1);
    CHECK(!study.dirty && !study.warn);
    uint32_t checkpoint=study.pref.position;
    study_close();
    CHECK(put_pref(STUDY_SIZE_FILE,"X\n"));
    study_load(0);
    CHECK(!study.size && study.size_readonly && study.size_warn && !study.warn && study.pref.position==checkpoint);
    study.size_dirty=1;
    study_layout(logical_size(panel),study.data->offset[2]);
    study_save();
    CHECK(!study.dirty && study.size_warn);
    char bad_size[3];
    CHECK(read_record(STUDY_SIZE_FILE,bad_size,2)==1 && !memcmp(bad_size,"X\n",2));
    CHECK(!unlink(STUDY_SIZE_FILE));
    uint32_t at=study.starts[2];
    CHECK(study_line_end(2)>=at+10);
    study.pref.count=2;
    study.pref.marks[0].start=at;study.pref.marks[0].length=3;
    study.pref.marks[1].start=at+6;study.pref.marks[1].length=3;
    study_toggle(2,4);
    CHECK(study.pref.count==2);
    study_toggle(2,7);
    CHECK(study.pref.count==1 && study.pref.marks[0].start==at);
    fixture->usb=1;
    study_turn(logical_size(panel),1);
    study_save();
    CHECK(study.warn && study.dirty);
    fixture->usb=0;
    study_save();
    CHECK(!study.warn && !study.dirty);
    study_close();
    /* Simulate a v19 file at capacity. Preserve every byte on open and
     * refuse a 65th mark without dropping the oldest one. */
    StudyPrefs full=study.pref;
    full.count=S_MAX_MARKS;
    for (unsigned j=0;j<full.count;j++) {
        full.marks[j].start=at+j;
        full.marks[j].length=1;
    }
    CHECK(write_record(STUDY_FILE,(char *)&full,sizeof full));
    study_load(0);
    CHECK(!study.warn && !memcmp(&full,&study.pref,sizeof full));
    study_layout(logical_size(panel),study.pref.position);
    study_toggle(study.page*study.rows,1);
    CHECK(!memcmp(&full,&study.pref,sizeof full));
    study_close();
    CHECK(put_pref(STUDY_FILE,"broken\n"));
    study_load(0);
    CHECK(study.warn && study.readonly);
    study.dirty=1;study_close();
    char old[8];
    CHECK(read_record(STUDY_FILE,old,7)==1 && !memcmp(old,"broken\n",7));
    CHECK(!unlink(STUDY_FILE));
    CHECK(!unlink(TOOL_FILE) || errno==ENOENT);
    full.rotation=1;
    CHECK(write_record(STUDY_FILE,(char *)&full,sizeof full));
    study_open();
    CHECK(study.data && study.help_only && study_rotation==1 && !study.warn);
    CHECK(study.data->offset[S_FIRST_HELP]==0 && study_section(0)==S_FIRST_HELP);
    for (int r=0;r<3;r++) {
        panel.rotation=(Rotation)r;
        Point s=logical_size(panel);
        for (int i=S_FIRST_HELP;i<S_SECTIONS;i++) {
            study_layout(s,study.data->offset[i]);
            CHECK(study.section==i && study.lines>0);
        }
        study_layout(s,0);
        study_turn(s,-1);
        CHECK(study.section==S_FIRST_HELP && !study.page);
        study.view=S_HOME;
        study_rotation=r;
        CHECK(render_test(&t,r==PORTRAIT?"tools-portrait":r==CW90?"tools":"tools-reverse"));
    }
    study_rotation=2;study.size=1;
    study.dirty=study.size_dirty=1;
    study_close();study_open();
    CHECK(study.size==1 && study_rotation==2 && !study.warn);
    study_close();
    char record[sizeof full+1];
    CHECK(read_record(STUDY_FILE,record,sizeof full)==1 && !memcmp(record,&full,sizeof full));
    CHECK(put_pref(TOOL_FILE,"bad"));
    study_open();
    CHECK(study.readonly && study.warn);
    study.dirty=1;study_close();
    CHECK(read_record(TOOL_FILE,old,3)==1 && !memcmp(old,"bad",3));
    CHECK(!unlink(TOOL_FILE) && !unlink(STUDY_FILE));
    menu=CLOCK_VIEW;
    printf("study=ok %d sections x 3 rotations x 3 sizes, %d guide chapters, reflow, split marks, checkpoints, 5 tools, news, pagination and QR, corrupt preferences\n",S_SECTIONS,GUIDE_CHAPTERS);
    return 0;
}
