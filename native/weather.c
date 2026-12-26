#include "weather.h"
#include "weather_site.h"
#include "travel.h"
#include <stdio.h>
#include "weather_roots.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/random.h>
#include <time.h>
#include <yyjson.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/platform.h>
#include <mbedtls/ssl.h>
#include <psa/crypto.h>
#include "weather_connect.h"

int weather_kind(int code)
{
    switch (code) {
        case 0: return CLEAR;
        case 1: case 2: return PARTLY;
        case 3: return CLOUD;
        case 45: case 48: return FOG;
        case 51: case 53: case 55: case 56: case 57: case 61: case 63:
        case 66: case 67: case 80: case 81: return RAIN;
        case 65: case 82: return DOWNPOUR;
        case 71: case 73: case 75: case 77: case 85: case 86: return SNOW;
        case 95: case 96: case 99: return THUNDER;
        default: return -1;
    }
}

unsigned active_place;
CustomCity custom_city[2];

WeatherView weather_age(const Weather *w,long long now)
{
    if (now<946684800 || now>4102444800LL || w->observed<946684800 ||
        w->observed>now+60 || w->fetched<w->observed-60 || w->fetched>now ||
        weather_kind(w->code)<0 || w->temp < -900 || w->temp>700 ||
        w->low < -900 || w->high>700 || w->low>w->high ||
        local_day(now)<0 || local_day(w->fetched)!=local_day(now) ||
        local_day(w->observed)!=local_day(now))
        return SHOW_DAYLIGHT;
    return weather_view(true,true,(long)(now-w->observed));
}

/* Reject duplicate fields, type coercions and more than one forecast day. */
static yyjson_val *field(yyjson_val *obj,const char *name)
{
    size_t i,n;
    yyjson_val *key,*value,*found=NULL;
    yyjson_obj_foreach(obj,i,n,key,value) {
        if (!yyjson_equals_str(key,name)) continue;
        if (found) return NULL;
        found=value;
    }
    return found;
}

static yyjson_val *first_day(yyjson_val *day,const char *name)
{
    yyjson_val *list=field(day,name);
    return yyjson_arr_size(list)==1?yyjson_arr_get_first(list):NULL;
}

static long long integer(yyjson_val *v)
{
    return yyjson_is_uint(v) && yyjson_get_uint(v)<=4102444800ULL?(long long)yyjson_get_uint(v):-1;
}

static int celsius(yyjson_val *v)
{
    double x=yyjson_get_num(v);
    return yyjson_is_num(v) && x>=-90 && x<=70?(int)round(x*10):9999;
}

enum { WX_MAX_BODY=8192, WX_MAX_HEADER=8192 };
int weather_decode(const char *data,size_t length,long long now,Weather *out)
{
    if (!length || length>WX_MAX_BODY || memchr(data,0,length)) return 0;
    yyjson_doc *doc=yyjson_read(data,length,0);
    if (!doc) return 0;
    yyjson_val *root=yyjson_doc_get_root(doc),*cur=field(root,"current"),*day=field(root,"daily");
    yyjson_val *cu=field(root,"current_units"),*du=field(root,"daily_units");
    long long code=integer(field(cur,"weather_code"));
    Weather w={integer(field(cur,"time")),now,code>=0 && code<=99?(int)code:-1,
        celsius(field(cur,"temperature_2m")),celsius(first_day(day,"temperature_2m_min")),
        celsius(first_day(day,"temperature_2m_max"))};
    yyjson_val *offset=field(root,"utc_offset_seconds"),*tz=field(root,"timezone");
    int seconds=local_offset(now)*60;
    /* Daily timestamps use the service's offset at request time, while
     * current observations and cache expiry use the local transition table. */
    int ok=yyjson_is_int(offset) && yyjson_get_sint(offset)==seconds &&
        (yyjson_equals_str(tz,zone_spans[here()->zone].name) ||
         (here()->zone==4 && yyjson_equals_str(tz,"Asia/Katmandu"))) &&
        yyjson_equals_str(field(cu,"temperature_2m"),"°C") &&
        yyjson_equals_str(field(du,"temperature_2m_min"),"°C") &&
        yyjson_equals_str(field(du,"temperature_2m_max"),"°C") &&
        weather_age(&w,now)!=SHOW_DAYLIGHT &&
        integer(first_day(day,"time"))==local_day(now)*86400-seconds;
    yyjson_doc_free(doc);
    if (ok) *out=w;
    return ok;
}

/* Untrusted network data only selects a local catalogue entry. No service
 * strings, IP addresses or response coordinates reach the display or disk. */
static int geo_decode(const char *data,size_t length,unsigned *id)
{
    yyjson_doc *doc=yyjson_read(data,length,0);
    if (!doc) return 0;
    yyjson_val *root=yyjson_doc_get_root(doc);
    yyjson_val *country=field(root,"country_code"),*zone=field(field(root,"timezone"),"id");
    yyjson_val *lat=field(root,"latitude"),*lon=field(root,"longitude");
    double a=yyjson_get_num(lat),b=yyjson_get_num(lon);
    unsigned best=PLACE_COUNT;
    if (yyjson_is_true(field(root,"success")) && yyjson_is_num(lat) && yyjson_is_num(lon) &&
        a>=-90 && a<=90 && b>=-180 && b<=180) {
        double limit=25.*25.,scale=cos(a*3.141592653589793/180.);
        for (unsigned i=1;i<PLACE_COUNT;i++) {
            const Place *p=&places[i];
            if (!yyjson_equals_str(country,p->iso)) continue;
            double dy=(a-p->lat)*111.2, dx=(b-p->lon)*111.2*scale;
            double d=dx*dx+dy*dy;
            if (d<limit) { limit=d; best=i; }
        }
        if (best<PLACE_COUNT) {
            const Place *p=&places[best];
            const char *tz=zone_spans[p->zone].name;
            if (!yyjson_equals_str(zone,tz) &&
                !(p->zone==4 && yyjson_equals_str(zone,"Asia/Katmandu")) &&
                !(!strcmp(tz,"Asia/Kolkata") && yyjson_equals_str(zone,"Asia/Calcutta")) &&
                !(p->zone==5 && yyjson_equals_str(zone,"Australia/Melbourne") && p->lat < -37))
                best=PLACE_COUNT;
        }
    }
    yyjson_doc_free(doc);
    if (best==PLACE_COUNT) return 0;
    *id=best;
    return 1;
}

/* Only a short display name, country, coordinates and an offline IANA
 * identifier may leave the lookup worker. Never retain a raw reply. */
static int city_decode(const char *data,size_t length,CityResults *out)
{
    out->count=0;
    if (length>WX_MAX_BODY) return 0;
    yyjson_doc *doc=yyjson_read(data,length,0);
    if (!doc) return 0;
    yyjson_val *list=field(yyjson_doc_get_root(doc),"results"),*row;
    size_t i,n;
    yyjson_arr_foreach(list,i,n,row) {
        yyjson_val *lat=field(row,"latitude"),*lon=field(row,"longitude");
        double a=yyjson_get_num(lat),b=yyjson_get_num(lon);
        yyjson_val *cc=field(row,"country_code"),*zone=field(row,"timezone"),*name=field(row,"name");
        if (!yyjson_is_num(lat) || !yyjson_is_num(lon) || !(a>=-90 && a<=90 && b>=-180 && b<=180) ||
            !yyjson_is_str(cc) || yyjson_get_len(cc)!=2 || !yyjson_is_str(zone) ||
            yyjson_get_len(zone)>=36 || yyjson_get_len(zone)!=strlen(yyjson_get_str(zone)) ||
            !yyjson_is_str(name) || !yyjson_get_len(name)) continue;
        CityHit hit={.latitude=(int32_t)round(a*100000),.longitude=(int32_t)round(b*100000)};
        memcpy(hit.iso,yyjson_get_str(cc),2);
        strcpy(hit.zone,yyjson_get_str(zone));
        const unsigned char *src=(const unsigned char *)yyjson_get_str(name);
        size_t used=0;
        for (size_t j=0;j<yyjson_get_len(name) && used<24;j++) {
            unsigned ch=src[j];
            if (ch==195 && j+1<yyjson_get_len(name)) {
                unsigned next=src[++j];
                if (next>=128 && next<192)
                    ch=(unsigned char)"AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty"[next-128];
            }
            if ((ch>='a' && ch<='z') || (ch>='A' && ch<='Z') || (ch>='0' && ch<='9') ||
                (used && (ch==' ' || ch=='-' || ch=='.'))) hit.name[used++]=(char)ch;
        }
        CustomCity check;
        if (custom_prepare(&check,&hit)) out->hits[out->count++]=hit;
        if (out->count==HIT_LIMIT) break;
    }
    yyjson_doc_free(doc);
    return out->count>0;
}

/* HTTP/1.0 with Connection: close. No redirects, compression, cookies or
 * proxy settings. Accept only an exact 200 response and a bounded body. */
static int weather_response(char *buf,size_t len,long long now,Weather *out,unsigned *city,CityResults *found)
{
    if (memchr(buf,0,len) || (strncmp(buf,"HTTP/1.0 200 ",13) &&
                             strncmp(buf,"HTTP/1.1 200 ",13))) return WX_HTTP;
    char *end=strstr(buf,"\r\n\r\n");
    if (!end || end+4-buf>WX_MAX_HEADER) return WX_HTTP;
    char *body=end+4;
    size_t actual=len-(size_t)(body-buf);
    int got_length=0;
    for (char *p=strstr(buf,"\r\n")+2;p<end;) {
        char *next=strstr(p,"\r\n");
        if (!strncasecmp(p,"transfer-encoding:",18) || !strncasecmp(p,"content-encoding:",17))
            return WX_HTTP;
        if (!strncasecmp(p,"content-length:",15)) {
            size_t n=0;
            p+=15;
            while (*p==' ' || *p=='\t') p++;
            if (got_length++ || p==next) return WX_HTTP;
            for (;p<next;p++) {
                if (*p<'0' || *p>'9' || n>WX_MAX_BODY) return WX_HTTP;
                n=n*10+*p-'0';
            }
            if (n!=actual) return WX_HTTP;
        }
        p=next+2;
    }
    if (found) return city_decode(body,actual,found)?WX_OK:WX_DATA;
    if (city) return geo_decode(body,actual,city)?WX_OK:WX_DATA;
    return weather_decode(body,actual,now,out)?WX_OK:WX_DATA;
}

#define WX_SERVER "api.open-meteo.com"
#define GEO_SERVER "ipwho.is"
#define CITY_SERVER "geocoding-api.open-meteo.com"
static int city_request(char *buf,size_t cap,const char *term)
{
    char encoded[96];
    size_t used=0;
    const char *country;
    if (!city_query(term,&country)) return -1;
    for (;*term && *term!=',';term++) {
        if ((*term>='A' && *term<='Z') || *term=='-') encoded[used++]=*term;
        else if (*term==' ') {
            memcpy(encoded+used,"%20",3);
            used+=3;
        } else return -1;
    }
    encoded[used]=0;
    return snprintf(buf,cap,"GET /v1/search?name=%s%s%s&count=5&language=en&format=json"
        " HTTP/1.0\r\nHost: " CITY_SERVER "\r\nAccept: application/json\r\nConnection: close\r\n\r\n",
        encoded,country?"&countryCode=":"",country?country:"");
}
static const char geo_request[]="GET /?fields=success,country_code,latitude,longitude,timezone"
    " HTTP/1.0\r\nHost: " GEO_SERVER "\r\nAccept: application/json\r\nConnection: close\r\n\r\n";
static int weather_request(char *buf,size_t cap)
{
    if (!active_place) return -1;
    const char *zone=zone_spans[here()->zone].name,*slash=strchr(zone,'/');
    if (!slash) return -1;
    return snprintf(buf,cap,"GET /v1/forecast?%s"
        "&current=temperature_2m,weather_code&daily=temperature_2m_max,temperature_2m_min"
        "&timezone=%.*s%%2F%s&timeformat=unixtime&forecast_days=1"
        " HTTP/1.0\r\nHost: " WX_SERVER "\r\nAccept: application/json\r\nConnection: close\r\n\r\n",
        here()->coords,(int)(slash-zone),zone,slash+1);
}

/* This runs in a single-use child of an interactive, foreground application.
 * On old Linux the library can otherwise wait on /dev/random before TCP.
 * Keep getrandom on systems that implement it. Never substitute a seed. */
static int weather_random_ready(void)
{
    unsigned char probe;
    ssize_t n;
    do { n=getrandom(&probe,1,GRND_NONBLOCK); } while (n<0 && errno==EINTR);
    if (n==1) {
        puts("weather-random=getrandom");
        return 1;
    }
    if (n>=0 || errno!=ENOSYS) {
        printf("weather-random=unavailable errno=%d\n",n<0?errno:0);
        return 0;
    }
    /* This application is launched from the library, never as a boot service. */
    mbedtls_platform_dev_random="/dev/urandom";
    puts("weather-random=legacy-linux");
    return 1;
}

static int load_weather_roots(mbedtls_x509_crt *chain)
{
    const size_t count=sizeof weather_roots/sizeof *weather_roots;
    for (size_t i=0;i<count;i++) {
        int rc=mbedtls_x509_crt_parse_der_nocopy(chain,weather_roots[i].der,weather_roots[i].size);
        if (rc) {
            printf("weather-roots=failed index=%zu rc=%d\n",i,rc);
            return 0;
        }
    }
    printf("weather-roots=ok count=%zu\n",count);
    return 1;
}

/* Runs only in a disposable process with a hard deadline, including DNS. */
static int tls_exchange(const char *host,int port,const char *backup,const char *server,
                        const char *request,int length,size_t capacity,
                        int (*response)(char *,size_t,void *),void *arg)
{
    char *buf=NULL;
    long long start=network_ms();
    puts("weather-stage=dns");
    WeatherAddresses addresses=weather_lookup(host,WX_LOOKUP_MS);
    int resolved=addresses.count;
    struct in_addr fallback;
    if (inet_pton(AF_INET,backup,&fallback)==1) add_address(&addresses,fallback);
    if (!addresses.count) return WX_DNS;
    printf("weather-stage=random elapsed-ms=%lld\n",network_ms()-start);
    if (!weather_random_ready()) return WX_RANDOM;
    int result=WX_SETUP;
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config conf;
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context rng;
    mbedtls_x509_crt roots;
    mbedtls_net_context net;
    mbedtls_net_init(&net);
    mbedtls_ssl_init(&ssl);
    mbedtls_ssl_config_init(&conf);
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&rng);
    mbedtls_x509_crt_init(&roots);
    printf("weather-stage=psa elapsed-ms=%lld\n",network_ms()-start);
    int rc=psa_crypto_init();
    if (rc!=PSA_SUCCESS) { printf("weather-psa=failed rc=%d\n",rc); goto done; }
    printf("weather-stage=seed elapsed-ms=%lld\n",network_ms()-start);
    rc=mbedtls_ctr_drbg_seed(&rng,mbedtls_entropy_func,&entropy,NULL,0);
    if (rc) { printf("weather-seed=failed rc=%d\n",rc); result=WX_RANDOM; goto done; }
    printf("weather-stage=roots elapsed-ms=%lld\n",network_ms()-start);
    if (!load_weather_roots(&roots)) { result=WX_ROOTS; goto done; }
    printf("weather-stage=setup elapsed-ms=%lld\n",network_ms()-start);
    if (mbedtls_ssl_config_defaults(&conf,MBEDTLS_SSL_IS_CLIENT,MBEDTLS_SSL_TRANSPORT_STREAM,
                                    MBEDTLS_SSL_PRESET_DEFAULT)) goto done;
    mbedtls_ssl_conf_authmode(&conf,MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_read_timeout(&conf,5000);
    mbedtls_ssl_conf_ca_chain(&conf,&roots,NULL);
    mbedtls_ssl_conf_rng(&conf,mbedtls_ctr_drbg_random,&rng);
    if (mbedtls_ssl_setup(&ssl,&conf) || mbedtls_ssl_set_hostname(&ssl,server)) goto done;
    printf("weather-stage=tcp elapsed-ms=%lld\n",network_ms()-start);
    result=weather_connect(&net,addresses,resolved,port);
    if (result!=WX_OK) goto done;
    mbedtls_ssl_set_bio(&ssl,&net,mbedtls_net_send,mbedtls_net_recv,mbedtls_net_recv_timeout);
    printf("weather-stage=tls elapsed-ms=%lld\n",network_ms()-start);
    rc=mbedtls_ssl_handshake(&ssl);
    uint32_t flags=mbedtls_ssl_get_verify_result(&ssl);
    if (rc || flags) {
        printf("weather-tls=failed rc=%d flags=%u\n",rc,(unsigned)flags);
        result=rc==MBEDTLS_ERR_SSL_TIMEOUT?WX_HANDSHAKE_TIMEOUT:WX_TLS;
        goto done;
    }
    printf("weather-stage=http elapsed-ms=%lld\n",network_ms()-start);
    result=WX_NETWORK;
    for (size_t sent=0;sent<(size_t)length;) {
        int n=mbedtls_ssl_write(&ssl,(const unsigned char *)request+sent,(size_t)length-sent);
        if (n<=0) goto done;
        sent+=(size_t)n;
    }
    buf=malloc(capacity+1);
    if (!buf) { result=WX_SETUP; goto done; }
    size_t used=0;
    while (used<capacity) {
        int n=mbedtls_ssl_read(&ssl,(unsigned char *)buf+used,capacity-used);
        if (!n || n==MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) {
            buf[used]=0;
            result=response(buf,used,arg);
            printf("weather-response=%d bytes=%zu elapsed-ms=%lld\n",result,used,network_ms()-start);
            goto done;
        }
        if (n==MBEDTLS_ERR_SSL_TIMEOUT) { result=WX_READ_TIMEOUT; goto done; }
        if (n<0) goto done;
        used+=(size_t)n;
    }
    result=WX_HTTP;
done:
    free(buf);
    mbedtls_net_free(&net);
    mbedtls_ssl_free(&ssl);
    mbedtls_ssl_config_free(&conf);
    mbedtls_x509_crt_free(&roots);
    mbedtls_ctr_drbg_free(&rng);
    mbedtls_entropy_free(&entropy);
    return result;
}

typedef struct { Weather *weather; unsigned *city; CityResults *results; } WeatherQuery;
static int weather_parse(char *buf,size_t n,void *arg)
{
    WeatherQuery *query=arg;
    return weather_response(buf,n,time(NULL),query->weather,query->city,query->results);
}

static int fetch_from(const char *host,int port,const char *backup,Weather *out,unsigned *city,
                      const char *term,CityResults *found)
{
    char request[512];
    int length=found?city_request(request,sizeof request,term):
        city?snprintf(request,sizeof request,"%s",geo_request):weather_request(request,sizeof request);
    if (length<1 || (size_t)length>=sizeof request) return WX_CONFIG;
    WeatherQuery query={out,city,found};
    const char *server=found?CITY_SERVER:city?GEO_SERVER:WX_SERVER;
    return tls_exchange(host,port,backup,server,request,length,WX_MAX_BODY+WX_MAX_HEADER+1,
                        weather_parse,&query);
}

#ifdef CLOCK_DAILY
#include "news_http.h"
#endif

int weather_fetch(Weather *out)
{
    return fetch_from(WX_SERVER,443,recent_route(time(NULL),WEATHER_ROUTE_AT,WEATHER_ROUTE),out,NULL,NULL,NULL);
}

int locate_city(unsigned *id)
{
    return fetch_from(GEO_SERVER,443,"",NULL,id,NULL,NULL);
}

int search_cities(const char *term,CityResults *found)
{
    return fetch_from(CITY_SERVER,443,"",NULL,NULL,term,found);
}
