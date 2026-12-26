#ifndef DESK_COORDINATES_H
#define DESK_COORDINATES_H
static struct {
    char field[2][12];
    int focus,invalid,use_current;
    unsigned reference,manual;
} coordinates;

/* A fixed-point parser keeps both phone and keypad data in the same
 * format as the existing offline cache. Reject exponents and NaN. */
static int parse_degrees(const char *s,int max,int32_t *value)
{
    int sign=1,n=0,scale=100000,k=0;
    if (*s=='-' || *s=='+') { if (*s=='-') sign=-1;s++; }
    while (*s>='0' && *s<='9') {
        if (++k>3) return 0;
        n=n*10+(*s++-'0');
    }
    if (!k) return 0;
    n*=scale;
    if (*s=='.') {
        if (!*++s) return 0;
        while (*s>='0' && *s<='9' && scale>1) {
            scale/=10;
            n+=(*s++-'0')*scale;
        }
    }
    if (*s || n>max*100000) return 0;
    *value=sign*n;
    return 1;
}

static unsigned coordinate_nearest(double lat,double lon)
{
    const double rad=3.141592653589793/180.;
    double best=-2;
    unsigned ref=0;
    for (unsigned i=1;i<PLACE_COUNT;i++) {
        double score=sin(lat*rad)*sin(places[i].lat*rad)+
            cos(lat*rad)*cos(places[i].lat*rad)*cos((lon-places[i].lon)*rad);
        if (score>best) { best=score;ref=i; }
    }
    return ref;
}

static int coordinate_preview(void)
{
    CityHit hit={.iso="ZZ"};
    if (!parse_degrees(coordinates.field[0],90,&hit.latitude) ||
        !parse_degrees(coordinates.field[1],180,&hit.longitude)) return 0;
    double lat=hit.latitude/1e5,lon=hit.longitude/1e5;
    unsigned ref=coordinates.manual?coordinates.manual:
        coordinates.use_current && active_place?active_place:coordinate_nearest(lat,lon);
    const char *zone=zone_spans[place_at(ref)->zone].name;
    if (!ref || strlen(zone)>=sizeof hit.zone) return 0;
    strcpy(hit.zone,zone);
    snprintf(hit.name,sizeof hit.name,"%c%.4f %c%.4f",lat<0?'S':'N',fabs(lat),lon<0?'W':'E',fabs(lon));
    if (!custom_prepare(&custom_city[1],&hit)) return 0;
    coordinates.reference=ref;
    coordinates.invalid=0;
    draft_city=hit;
    city_preview(PREVIEW_CITY);
    return 1;
}

static int point_received(const char *data,int n)
{
    const char *sep=memchr(data,',',n);
    if (!sep || sep-data>=11 || n-(sep-data)-1>=11) return 0;
    char saved[2][12];
    memcpy(saved,coordinates.field,sizeof saved);
    memset(coordinates.field,0,sizeof coordinates.field);
    memcpy(coordinates.field[0],data,sep-data);
    memcpy(coordinates.field[1],sep+1,n-(sep-data)-1);
    if (coordinate_preview()) return 1;
    memcpy(coordinates.field,saved,sizeof saved);
    return 0;
}

static Box coord_box(Point s,int i)
{
    if (i<2) return picker_grid(s,i,2,.181,0,.099);
    if (i==2 || i==18) return picker_grid(s,i==18,2,.30,0,.083);
    return picker_grid(s,i-3,5,.462,.108,.095);
}

static void coordinate_face(Obj c,Point s)
{
    header(c,s,L"输入坐标");
    caption(c,item_box(s,CLOSE,0),L"手机发送",0,37);
    wchar_t msg[72];
    for (int i=0;i<2;i++) {
        const char *v=coordinates.field[i];
        swprintf(msg,72,L"%ls   %s",i?L"经度":L"纬度",*v?v:"_");
        picker_button(c,coord_box(s,i),msg,i==coordinates.focus,42);
    }
    if (coordinates.manual) swprintf(msg,72,L"时区 · %ls",place_at(coordinates.manual)->name);
    else if (coordinates.use_current) swprintf(msg,72,L"时区 · %ls",here()->name);
    else wcscpy(msg,L"时区 · 就近估算");
    picker_button(c,coord_box(s,18),L"选时区参考城市",0,35);
    picker_button(c,coord_box(s,2),msg,0,35);
    const wchar_t *hint=coordinates.invalid?L"请核对纬度和经度，最多五位小数":
        L"纬度 ±90   ·   经度 ±180   ·   南纬和西经用负号";
    picker_label(c,hint,s.x*.5,s.y*.421,31,s.x*.90);
    const wchar_t *keys2[]={L"1",L"2",L"3",L"4",L"5",L"6",L"7",L"8",L"9",L"0",
                            L"正负",L".",L"退格",L"清空",L"换栏"};
    for (int i=0;i<15;i++) picker_button(c,coord_box(s,i+3),keys2[i],0,i<10?44:36);
    caption(c,item_box(s,RESTORE_BUTTON,0),L"取消",0,40);
    caption(c,item_box(s,RETRY_BUTTON,0),L"预览地点",1,40);
}

static int coordinate_input(Point s,Point p)
{
    if (inside_box(p,item_box(s,CLOSE,0))) { phone_open(SHARE_POINT);return 1; }
    if (inside_box(p,item_box(s,RESTORE_BUTTON,0))) { place_open();return 1; }
    if (inside_box(p,item_box(s,RETRY_BUTTON,0))) {
        coordinates.invalid=!coordinate_preview();return 1;
    }
    if (inside_box(p,coord_box(s,18))) {
        city_term[0]=0;
        picker_page=0;
        choosing_zone=1;
        picker_mode=PICK_FIND;
        return 1;
    }
    for (int i=0;i<18;i++) {
        if (!inside_box(p,coord_box(s,i))) continue;
        char *v=coordinates.field[coordinates.focus];
        size_t n=strlen(v);
        coordinates.invalid=0;
        if (i<2) coordinates.focus=i;
        else if (i==2) {
            coordinates.use_current=!coordinates.manual && active_place && !coordinates.use_current;
            coordinates.manual=0;
        }
        else if (i<13 && n<10) v[n]="1234567890"[i-3],v[n+1]=0;
        else if (i==13) {
            if (*v=='-') memmove(v,v+1,n);
            else if (n<10) { memmove(v+1,v,n+1);v[0]='-'; }
        } else if (i==14 && n<10 && !strchr(v,'.')) v[n]='.',v[n+1]=0;
        else if (i==15 && n) v[n-1]=0;
        else if (i==16) v[0]=0;
        else if (i==17) coordinates.focus^=1;
        return 1;
    }
    return 0;
}
#endif
