#ifndef DESK_CITY_PICKER_H
#define DESK_CITY_PICKER_H
enum { PICK_HOME, PICK_COUNTRY, PICK_CITY, PICK_FIND, PICK_WEB, PICK_COORD };
enum { P_SEARCH, P_LAST, P_SAVED, P_PREV, P_NEXT, P_WEB, P_CLEAR, P_DELETE, P_COORD,
       P_CONTINENT=10, P_COMMON=20, P_ITEM=30, P_KEY=60 };
static const wchar_t *const continents[]={L"亚洲",L"欧洲",L"北美洲",L"南美洲",L"非洲",L"大洋洲"};
static const char keys[]="QWERTYUIOPASDFGHJKL,ZXCVBNM- ";
static int picker_mode,picker_page,region_page,choosing_zone;
static unsigned continent,region;
static const wchar_t *const popular[]={L"北京",L"上海",L"东京",L"伦敦",L"纽约",L"悉尼"};

static void place_open(void)
{
    menu=PLACE_LIST;
    picker_mode=PICK_HOME;
    picker_page=region_page=place_save_failed=choosing_zone=0;
    lookup_status=WX_IDLE;
    city_results.count=0;
    city_term[0]=0;
}

static void picker_label(Obj c,const wchar_t *text,double x,double y,double em,double width)
{
    label(c,text,x,y,fit_em(text,em,width));
}

static void picker_button(Obj c,Box b,const wchar_t *text,int active,double em)
{
    caption(c,b,text,active,fit_em(text,em,b.w-26));
}

static Box picker_grid(Point s,int idx,int cols,double start,double step,double height)
{
    double gap=14,width=(s.x*.896-(cols-1)*gap)/cols;
    return (Box){s.x*.052+(idx%cols)*(width+gap),s.y*(start+step*(idx/cols)),width,s.y*height};
}

static int grid_columns(Point s) { return s.x>s.y?5:4; }
static int picker_capacity(Point s) { return picker_mode==PICK_FIND?4:grid_columns(s)*(s.x>s.y?4:5); }
static int local_matches(unsigned ids[PLACE_COUNT]);

static Box pick_box(Point s,int id)
{
    if (id>=P_KEY) {
        int k=id-P_KEY;
        return picker_grid(s,k,10,.534,.091,.08);
    }
    if (id>=P_ITEM) {
        if (picker_mode==PICK_FIND) {
            unsigned ids[PLACE_COUNT];
            int remaining=local_matches(ids)-4*picker_page;
            if (remaining==1) return picker_grid(s,0,1,.317,0,.151);
            return picker_grid(s,id-P_ITEM,2,.303,.105,.092);
        }
        if (picker_mode==PICK_WEB) return picker_grid(s,id-P_ITEM,1,.277,.119,.105);
        int wide=s.x>s.y;
        return picker_grid(s,id-P_ITEM,grid_columns(s),.253,wide?.144:.117,wide?.126:.104);
    }
    if (id>=P_COMMON) return picker_grid(s,id-P_COMMON,3,.624,.102,.089);
    if (id>=P_CONTINENT) return picker_grid(s,id-P_CONTINENT,3,.341,.108,.094);
    if (id==P_SEARCH || id==P_COORD) return picker_grid(s,id==P_COORD,2,.177,0,.094);
    if (id==P_LAST || id==P_SAVED) return picker_grid(s,id-P_LAST,2,.86,0,.095);
    if (picker_mode==PICK_FIND) {
        if (id==P_DELETE) return picker_grid(s,29,10,.534,.091,.08);
        if (id==P_CLEAR) return (Box){s.x*.948-150,s.y*.177,150,s.y*.094};
        if (id==P_WEB) return (Box){s.x*.516,s.y*.842,s.x*.432,s.y*.113};
        return (Box){s.x*(id==P_PREV?.052:.328),s.y*.842,s.x*.156,s.y*.113};
    }
    return (Box){s.x*(id==P_PREV?.052:.69),s.y*.863,s.x*.258,s.y*.096};
}

static unsigned common_id(unsigned index)
{
    for (unsigned i=1;i<PLACE_COUNT;i++) if (!wcscmp(places[i].name,popular[index])) return i;
    return 0;
}

/* Exact spellings first, then first letters and prefixes. Filter locally
 * with every key. No connection is opened while typing. */
static int local_matches(unsigned ids[PLACE_COUNT])
{
    char q[sizeof city_term];
    size_t len=0;
    for (const char *p=city_term;*p && *p!=',';p++)
        if (*p>='A' && *p<='Z') q[len++]=(char)(*p-'A'+'a');
    q[len]=0;
    if (!len) {
        if (*city_term) return 0;
        for (int i=0;i<4;i++) ids[i]=common_id(i);
        return 4;
    }
    const char *country;
    if (!city_query(city_term,&country) && strchr(city_term,',')) return 0;
    int n=0;
    for (int pass=0;pass<3;pass++) {
        for (unsigned i=1;i<PLACE_COUNT;i++) {
            const Place *p=places+i;
            if (country && strcmp(country,p->iso)) continue;
            int rank=(!strcmp(q,p->pinyin) || !strcmp(q,p->english))?0:
                !strcmp(q,p->initials)?1:
                (!strncmp(q,p->pinyin,len) || !strncmp(q,p->english,len) || !strncmp(q,p->initials,len))?2:3;
            if (rank==pass) ids[n++]=i;
        }
    }
    return n;
}

static int picker_ids(unsigned ids[PLACE_COUNT])
{
    int count=0;
    if (picker_mode==PICK_FIND) return local_matches(ids);
    if (picker_mode==PICK_COUNTRY) {
        for (unsigned i=0;i<REGIONS;i++) if (region_group[i]==continent) ids[count++]=i;
    } else {
        for (unsigned i=1;i<PLACE_COUNT;i++) if (places[i].region==region) ids[count++]=i;
    }
    return count;
}

static void place_home(Obj c,Point s)
{
    header(c,s,L"选择城市");
    caption(c,item_box(s,CLOSE,0),geo_enabled?L"自动换城 开":L"自动换城",geo_enabled,35);
    caption(c,pick_box(s,P_SEARCH),L"搜索或添加城市",0,38);
    caption(c,pick_box(s,P_COORD),L"坐标与手机",0,38);
    label(c,L"按大洲浏览",s.x*.5,s.y*.307,34);
    for (int i=0;i<6;i++) caption(c,pick_box(s,P_CONTINENT+i),continents[i],0,41);
    wchar_t msg[80];
    swprintf(msg,80,L"常用城市     ·     当前使用   %ls",here()->name);
    picker_label(c,msg,s.x*.5,s.y*.581,34,s.x*.89);
    for (int i=0;i<6;i++) caption(c,pick_box(s,P_COMMON+i),popular[i],common_id(i)==active_place,39);
    for (int i=0;i<2;i++) {
        Box b=pick_box(s,P_LAST+i);
        unsigned id=i?(custom_city[0].place.name?SAVED_CITY:0):last_located;
        if (id) {
            swprintf(msg,80,L"%ls   ·   %ls",i?L"自定义":L"上次定位",place_at(id)->name);
            picker_button(c,b,msg,0,34);
        } else label(c,i?L"尚无自定义城市":L"暂无定位记录",b.x+b.w/2,b.y+b.h/2,32);
    }
}

static void place_find(Obj c,Point s)
{
    header(c,s,choosing_zone?L"时区参考城市":L"搜索城市");
    wchar_t term[48];
    swprintf(term,48,L"%s",city_term);
    Box field=pick_box(s,P_SEARCH),clear=pick_box(s,P_CLEAR);
    double x=field.x+49,y=field.y+field.h/2;
    box_outline(c,field,0);
    cairo_set_line_width(c,4);
    cairo_arc(c,x-4,y-4,17,0,2*pi); cairo_stroke(c);
    line(c,x+8,y+8,x+23,y+23,4);
    const wchar_t *value=*term?term:L"输入拼音、首字母或英文";
    double em=fit_em(value,*term?46:36,field.w-270);
    label(c,value,x+42+label_width(value,em)/2,y,em);
    if (*term) {
        line(c,clear.x,y-27,clear.x,y+27,2);
        label(c,L"清空",clear.x+75,y,34);
    }
    unsigned ids[PLACE_COUNT];
    int count=local_matches(ids),max=picker_capacity(s),pages=(count+max-1)/max;
    const char *country;
    int web=city_query(city_term,&country);
    if (!count) label(c,!web && strchr(city_term,',')?L"格式如 PARIS,FR":L"本地未找到匹配城市",s.x*.5,s.y*.392,37);
    for (int i=0;i<max && i+picker_page*max<count;i++) {
        unsigned id=ids[i+picker_page*max];
        wchar_t msg[48];
        Box b=pick_box(s,P_ITEM+i);
        if (!*term) {
            const wchar_t *const examples[]={L"BJ",L"SH",L"TOKYO",L"LONDON"};
            swprintf(msg,48,L"%ls     %ls",places[id].name,examples[i]);
        } else swprintf(msg,48,L"%ls   ·   %ls",places[id].name,region_names[places[id].region]);
        if (b.w>s.x*.8) {
            box_outline(c,b,id==active_place);
            ink(c,id==active_place);
            double mid=b.y+b.h*.5,sz=fit_em(msg,42,b.w-232);
            label(c,msg,b.x+44+label_width(msg,sz)*.5,mid,sz);
            label(c,choosing_zone?L"选用":L"预览",b.x+b.w-118,mid,33);
            line(c,b.x+b.w-59,mid-14,b.x+b.w-45,mid,4);
            line(c,b.x+b.w-59,mid+14,b.x+b.w-45,mid,4);
            ink(c,0);
        } else picker_button(c,b,msg,id==active_place,36);
    }
    for (int i=0;keys[i];i++) {
        wchar_t key[2]={keys[i],0};
        picker_button(c,pick_box(s,P_KEY+i),keys[i]==' '?L"空格":key,0,keys[i]==' '?30:39);
    }
    picker_button(c,pick_box(s,P_DELETE),L"退格",0,30);
    if (pages>1) {
        wchar_t page[24];
        swprintf(page,24,L"%d / %d",picker_page+1,pages);
        picker_label(c,page,s.x*.268,s.y*.898,31,s.x*.11);
        caption(c,pick_box(s,P_PREV),L"上一页",0,33);
        caption(c,pick_box(s,P_NEXT),L"下一页",0,33);
    }
    if (choosing_zone) {
        Box b=pick_box(s,P_WEB);
        picker_label(c,L"仅选时区，坐标不变",b.x+b.w/2,b.y+b.h/2,32,b.w-16);
    } else if (web) {
        Box b=pick_box(s,P_WEB);
        box_outline(c,b,1);
        ink(c,1);
        label(c,L"联网查找",b.x+b.w/2,b.y+b.h*.34,38);
        picker_label(c,L"向 Open-Meteo 发送地名",b.x+b.w/2,b.y+b.h*.72,27,b.w-36);
        ink(c,0);
    }
}

static void place_web(Obj c,Point s)
{
    header(c,s,L"联网查找");
    wchar_t text[104];
    swprintf(text,104,L"%s",city_term);
    picker_label(c,text,s.x*.5,s.y*.209,39,s.x*.89);
    if (!city_results.count) {
        const wchar_t *hint=lookup_status==WX_PENDING?L"正在查找，点返回可取消":
            lookup_status==WX_RADIO?L"飞行模式下请使用离线搜索":
            lookup_status==WX_DATA?L"未找到可用地点，请尝试英文名和国家代码":
            lookup_status==WX_POWER?L"电源或存储状态暂不允许联网":
            L"无法完成查询，请检查网络后重试";
        picker_label(c,hint,s.x*.5,s.y*.48,39,s.x*.89);
        label(c,L"当前城市保持不变",s.x*.5,s.y*.58,35);
    }
    for (int i=0;i<city_results.count;i++) {
        const CityHit *v=&city_results.hits[i];
        swprintf(text,104,L"%s   ·   %s     %+.3f, %+.3f",v->name,v->iso,v->latitude/1e5,v->longitude/1e5);
        picker_button(c,pick_box(s,P_ITEM+i),text,0,36);
    }
    label(c,L"Open-Meteo  /  GeoNames    ·    点选后预览，确认才保存",s.x*.5,s.y*.925,29);
}

static void city_preview(unsigned id);
#include "coordinates.h"

static void place_list(Obj c,Point s)
{
    if (picker_mode==PICK_COORD) { coordinate_face(c,s);return; }
    if (picker_mode==PICK_HOME) { place_home(c,s);return; }
    if (picker_mode==PICK_FIND) { place_find(c,s);return; }
    if (picker_mode==PICK_WEB) { place_web(c,s);return; }
    int countries=picker_mode==PICK_COUNTRY;
    header(c,s,countries?L"国家或地区":L"选择城市");
    caption(c,item_box(s,CLOSE,0),L"搜索城市",0,37);
    unsigned ids[PLACE_COUNT];
    int count=picker_ids(ids),max=picker_capacity(s),pages=(count+max-1)/max;
    wchar_t title[64];
    swprintf(title,64,L"%ls   ·   %d %ls",countries?continents[continent]:region_names[region],
             count,countries?L"个国家或地区":L"座城市");
    label(c,title,s.x*.5,s.y*.199,36);
    for (int i=0;i<max && picker_page*max+i<count;i++) {
        unsigned id=ids[picker_page*max+i];
        picker_button(c,pick_box(s,P_ITEM+i),countries?region_names[id]:places[id].name,
            countries?active_place && here()->region==id:active_place==id,38);
    }
    if (pages>1) {
        caption(c,pick_box(s,P_PREV),L"上一页",0,37);
        caption(c,pick_box(s,P_NEXT),L"下一页",0,37);
        swprintf(title,64,L"第 %d 页   共 %d 页",picker_page+1,pages);
        label(c,title,s.x*.5,s.y*.911,33);
    }
}

static void city_preview(unsigned id)
{
    if (!id || id>PREVIEW_CITY || !place_at(id)->name) return;
    preview_id=id;
    place_save_failed=0;
    menu=PLACE_PREVIEW;
}

static int picker_input(Point s,Point p,int back)
{
    if (back) {
        if (choosing_zone) {
            choosing_zone=picker_page=0;
            city_term[0]=0;
            picker_mode=PICK_COORD;
        } else if (picker_mode==PICK_HOME) menu=WEATHER_PAGE;
        else if (picker_mode==PICK_CITY) { picker_mode=PICK_COUNTRY;picker_page=region_page; }
        else if (picker_mode==PICK_WEB) {
            if (geo_busy==NET_SEARCH) weather_stop();
            picker_mode=PICK_FIND;
        } else place_open();
        return 1;
    }
    if (picker_mode==PICK_COORD) return coordinate_input(s,p);
    if (picker_mode==PICK_WEB) {
        for (int i=0;i<city_results.count;i++) if (inside_box(p,pick_box(s,P_ITEM+i))) {
            draft_city=city_results.hits[i];
            if (!custom_prepare(&custom_city[1],&draft_city)) return 0;
            city_preview(PREVIEW_CITY);
            return 1;
        }
        return 0;
    }
    if (picker_mode==PICK_HOME) {
        if (inside_box(p,item_box(s,CLOSE,0))) { menu=GEO_PAGE;return 1; }
        if (inside_box(p,pick_box(s,P_COORD))) {
            memset(&coordinates,0,sizeof coordinates);
            picker_mode=PICK_COORD;
            return 1;
        }
        if (inside_box(p,pick_box(s,P_SEARCH))) { picker_mode=PICK_FIND;return 1; }
        if (inside_box(p,pick_box(s,P_LAST))) { city_preview(last_located);return last_located!=0; }
        if (inside_box(p,pick_box(s,P_SAVED))) { city_preview(SAVED_CITY);return menu==PLACE_PREVIEW; }
        for (int i=0;i<6;i++) {
            if (inside_box(p,pick_box(s,P_COMMON+i))) { city_preview(common_id(i));return 1; }
            if (inside_box(p,pick_box(s,P_CONTINENT+i))) {
                picker_mode=PICK_COUNTRY; continent=i; picker_page=0;return 1;
            }
        }
        return 0;
    }
    if (picker_mode==PICK_FIND) {
        size_t len=strlen(city_term);
        const char *country;
        if (!choosing_zone && inside_box(p,pick_box(s,P_WEB)) && city_query(city_term,&country)) {
            if (wx.pid) weather_stop();
            city_results.count=0;
            picker_mode=PICK_WEB;
            if (storage_active() || !network_spawn(monotonic_ms(),NET_SEARCH)) lookup_status=WX_NETWORK;
            return 1;
        }
        if (inside_box(p,pick_box(s,P_CLEAR))) { city_term[0]=0;picker_page=0;return 1; }
        if (inside_box(p,pick_box(s,P_DELETE)) && len) { city_term[len-1]=0;picker_page=0;return 1; }
        for (int i=0;keys[i];i++) if (inside_box(p,pick_box(s,P_KEY+i))) {
            if (len>=sizeof city_term-1 || (!len && keys[i]<'A')) return 0;
            city_term[len]=keys[i]; city_term[len+1]=0; picker_page=0;return 1;
        }
    } else if (inside_box(p,item_box(s,CLOSE,0))) {
        picker_mode=PICK_FIND;picker_page=0;return 1;
    }
    unsigned ids[PLACE_COUNT];
    int count=picker_ids(ids),max=picker_capacity(s),pages=(count+max-1)/max;
    for (int j=0;j<2;j++) if (pages>1 && inside_box(p,pick_box(s,j?P_NEXT:P_PREV))) {
        picker_page=(picker_page+(j?1:pages-1))%pages;return 1;
    }
    for (int i=0;i<max && picker_page*max+i<count;i++) if (inside_box(p,pick_box(s,P_ITEM+i))) {
        unsigned id=ids[picker_page*max+i];
        if (picker_mode==PICK_COUNTRY) {
            region=id;region_page=picker_page;picker_mode=PICK_CITY;picker_page=0;
        } else if (choosing_zone) {
            coordinates.manual=id;
            coordinates.use_current=0;
            choosing_zone=picker_page=0;
            city_term[0]=0;
            picker_mode=PICK_COORD;
        } else city_preview(id);
        return 1;
    }
    return 0;
}
#endif
