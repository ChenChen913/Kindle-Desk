/* Only this standalone test can connect to a loopback server. */
#define WEATHER_TRANSPORT_TEST
#include "../native/weather.c"
#include <assert.h>
#include <stdio.h>
#include <unistd.h>

static const char sample[]=
    "{\"current_units\":{\"temperature_2m\":\"°C\"},"
    "\"daily_units\":{\"temperature_2m_min\":\"°C\",\"temperature_2m_max\":\"°C\"},"
    "\"utc_offset_seconds\":28800,\"timezone\":\"Asia/Shanghai\","
    "\"current\":{\"weather_code\":71,\"time\":1797748080,\"temperature_2m\":-2.3},"
    "\"daily\":{\"time\":[1797696000],\"temperature_2m_min\":[-5.0],\"temperature_2m_max\":[4.3]}}";

static void invalid(const char *needle,const char *replace)
{
    const char *pos=strstr(sample,needle);
    assert(pos);
    char changed[1024];
    snprintf(changed,sizeof changed,"%.*s%s%s",(int)(pos-sample),sample,replace,pos+strlen(needle));
    Weather untouched={.code=95};
    assert(!weather_decode(changed,strlen(changed),1797748100,&untouched) && untouched.code==95);
}

#ifdef WEATHER_LEGACY_TEST
static void check_old_kernel(void)
{
    extern int legacy_random_error;
    assert(!strcmp(mbedtls_platform_dev_random,"/dev/random"));
    /* An empty pipe models a blocking random device in an isolated child.
     * It never supplies data and this case cannot open a network connection. */
    int channel[2];
    assert(!pipe(channel));
    char path[64];
    snprintf(path,sizeof path,"/proc/self/fd/%d",channel[0]);
    mbedtls_platform_dev_random=path;
    pid_t pid=fork();
    assert(pid>=0);
    if (!pid) {
        alarm(1);
        (void)psa_crypto_init();
        _exit(1);
    }
    int status=0;
    assert(waitpid(pid,&status,0)==pid && WIFSIGNALED(status) && WTERMSIG(status)==SIGALRM);
    legacy_random_error=EAGAIN;
    assert(!weather_random_ready() && mbedtls_platform_dev_random==path);
    legacy_random_error=ENOSYS;
    alarm(3);
    assert(weather_random_ready() && !strcmp(mbedtls_platform_dev_random,"/dev/urandom"));
    assert(psa_crypto_init()==PSA_SUCCESS);
    alarm(0);
    close(channel[0]); close(channel[1]);
    puts("legacy Linux: reproduced initialization stall, EAGAIN rejected, ENOSYS fallback OK");
}
#endif

static void travel_weather(void)
{
    const long long now=1797748080;
    char request[512];
    active_place=0;
    assert(weather_request(request,sizeof request)<0);
    assert(city_request(request,sizeof request,"SAN JOSE,CR")>0 &&
           strstr(request,"name=SAN%20JOSE&countryCode=CR&") && strstr(request,"Host: geocoding-api.open-meteo.com"));
    assert(city_request(request,sizeof request,"OSLO, NO")>0 && strstr(request,"name=OSLO&countryCode=NO&"));
    assert(city_request(request,sizeof request,"OSLO,N")<0 && city_request(request,sizeof request,"A-,NO")<0);
    assert(city_request(request,sizeof request,"OSLO")>0 && strstr(request,"name=OSLO&count="));
    assert(city_request(request,sizeof request,"A&x=0")<0 && city_request(request,sizeof request,"A")<0);
    const char *cities="{\"results\":[{\"name\":\"Reykjavík\",\"country_code\":\"IS\","
        "\"latitude\":64.15,\"longitude\":-21.94,\"timezone\":\"Atlantic/Reykjavik\"},"
        "{\"name\":\"Bad\",\"country_code\":\"XX\",\"latitude\":99,\"longitude\":0,\"timezone\":\"Europe/London\"},"
        "{\"name\":\"Other\",\"country_code\":\"XX\",\"latitude\":0,\"longitude\":0,\"timezone\":\"Invalid/Zone\"}]}";
    CityResults results={0};
    assert(city_decode(cities,strlen(cities),&results) && results.count==1);
    assert(!strcmp(results.hits[0].name,"Reykjavik") && custom_prepare(custom_city,results.hits));
    active_place=SAVED_CITY;
    assert(weather_request(request,sizeof request)>0 && strstr(request,"latitude=64.15000&longitude=-21.94000"));
    assert(!city_decode("{}",2,&results) && results.count==0);
    puts("city search: encoding, invalid locations, Iceland zone, coordinates, empty results OK");
    for (unsigned id=1;id<PLACE_COUNT;id++) {
        active_place=id;
        char buf[1024],zone[64];
        int n=weather_request(buf,sizeof buf);
        assert(n>0 && n<512 && strstr(buf,here()->coords));
        const char *name=zone_spans[here()->zone].name,*slash=strchr(name,'/');
        snprintf(zone,sizeof zone,"timezone=%.*s%%2F%s&",(int)(slash-name),name,slash+1);
        assert(strstr(buf,zone));
        unsigned geo=PLACE_COUNT;
        n=snprintf(buf,sizeof buf,"{\"success\":true,\"country_code\":\"%s\",\"latitude\":%.6f,"
                   "\"longitude\":%.6f,\"timezone\":{\"id\":\"%s\"}}",
                   here()->iso,here()->lat,here()->lon,name);
        assert(geo_decode(buf,n,&geo) && geo==id);
        *strstr(buf,here()->iso)='!';
        assert(!geo_decode(buf,n,&geo));
        int seconds=local_offset(now)*60;
        n=snprintf(buf,sizeof buf,
            "{\"current_units\":{\"temperature_2m\":\"°C\"},"
            "\"daily_units\":{\"temperature_2m_min\":\"°C\",\"temperature_2m_max\":\"°C\"},"
            "\"utc_offset_seconds\":%d,\"timezone\":\"%s\","
            "\"current\":{\"weather_code\":71,\"time\":%lld,\"temperature_2m\":-2.3},"
            "\"daily\":{\"time\":[%lld],\"temperature_2m_min\":[-5.0],\"temperature_2m_max\":[4.3]}}",
            seconds,name,now,local_day(now)*86400-seconds);
        Weather w;
        assert(weather_decode(buf,n,now,&w));
        if (here()->zone) assert(!weather_decode(sample,strlen(sample),now,&w));
        long long next=(local_day(now)+1)*86400-seconds;
        w.observed=w.fetched=next-1;
        assert(weather_age(&w,next-1)==SHOW_CURRENT && weather_age(&w,next)==SHOW_DAYLIGHT);
    }
    active_place=1;
    unsigned geo=PLACE_COUNT;
    const char *bad[]={
        "{\"success\":false}", "{}", "[]", "{\"success\":true,\"latitude\":1}",
        "{\"success\":true,\"country_code\":\"CN\",\"latitude\":0,\"longitude\":0,\"timezone\":{\"id\":\"Asia/Shanghai\"}}",
        "{\"success\":true,\"country_code\":\"US\",\"latitude\":40.71,\"longitude\":-74,\"timezone\":{\"id\":\"America/Chicago\"}}",
        "{\"success\":true,\"country_code\":\"US\",\"latitude\":40.71,\"latitude\":40.71,\"longitude\":-74,\"timezone\":{\"id\":\"America/New_York\"}}"
    };
    for (size_t i=0;i<sizeof bad/sizeof *bad;i++)
        assert(!geo_decode(bad[i],strlen(bad[i]),&geo) && geo==PLACE_COUNT);
    assert(strstr(geo_request,"Host: ipwho.is\r\n") && !strstr(geo_request,"latitude="));
    puts("IP city: all catalogue entries, country, radius, timezone and invalid data OK");
    puts("travel weather: all requests, responses, wrong zone and local midnight OK");
}

int main(int argc,char **argv)
{
    active_place=1;
    Weather w={0};
    setvbuf(stdout,NULL,_IONBF,0);
    if (argc==3) {
        alarm(15);
        int invalid_cert=!strcmp(argv[1],"invalid"),slow=!strcmp(argv[1],"stall");
        const char *host=!strcmp(argv[1],"recover")?"slow.test":"127.0.0.1";
        int result=fetch_from(host,atoi(argv[2]),"127.0.0.1",&w,NULL,NULL,NULL);
#ifdef WEATHER_LEGACY_TEST
        assert(!strcmp(mbedtls_platform_dev_random,"/dev/urandom"));
#endif
        fprintf(stderr,"https-result=%d\n",result);
        return result==(invalid_cert?WX_TLS:slow?WX_HANDSHAKE_TIMEOUT:WX_OK)?0:1;
    }
#ifdef WEATHER_LEGACY_TEST
    check_old_kernel();
#else
    assert(weather_random_ready());
#endif
    assert(psa_crypto_init()==PSA_SUCCESS);
    mbedtls_x509_crt chain;
    mbedtls_x509_crt_init(&chain);
    assert(load_weather_roots(&chain));
    size_t loaded=0;
    for (mbedtls_x509_crt *cert=&chain;cert;cert=cert->next,loaded++) {
        assert(loaded<113 && cert->raw.p==weather_roots[loaded].der);
        assert(cert->raw.len==weather_roots[loaded].size);
    }
    assert(loaded==113);
    mbedtls_x509_crt_free(&chain);
    const long long now=1797748080;
    assert(*recent_route(now,now-259199,"test"));
    assert(!*recent_route(now,now-259200,"test") && !*recent_route(now,now+1,"test"));
    assert(weather_lookup("localhost",2600).count>=1);
    WeatherAddresses list=weather_lookup("slow.test",90);
    mbedtls_net_context net;
    mbedtls_net_init(&net);
    assert(list.count==0 && weather_connect(&net,list,0,443)==WX_DNS);
    int listener=socket(AF_INET,SOCK_STREAM,0);
    struct sockaddr_in address={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
    socklen_t addrlen=sizeof address;
    assert(listener>=0 && !bind(listener,(struct sockaddr *)&address,addrlen));
    assert(!listen(listener,1) && !getsockname(listener,(struct sockaddr *)&address,&addrlen));
    add_address(&list,(struct in_addr){htonl(INADDR_LOOPBACK+1)});
    add_address(&list,address.sin_addr);
    add_address(&list,address.sin_addr);
    assert(list.count==2 && weather_connect(&net,list,1,ntohs(address.sin_port))==WX_OK);
    assert(!(fcntl(net.fd,F_GETFL)&O_NONBLOCK));
    mbedtls_net_free(&net);
    close(listener);
    puts("weather DNS deadline, dedup, refused first route, verified route age OK");
    assert(weather_decode(sample,strlen(sample),now,&w));
    assert(w.temp==-23 && w.low==-50 && w.high==43 && w.code==71);
    assert(weather_age(&w,now-1)==SHOW_DAYLIGHT);
    assert(weather_age(&w,now+2699)==SHOW_CURRENT && weather_age(&w,now+2700)==SHOW_CACHED);
    assert(weather_age(&w,now+10799)==SHOW_CACHED && weather_age(&w,now+10800)==SHOW_DAYLIGHT);
    w.observed=w.fetched=1797695999;
    assert(weather_age(&w,1797696000)==SHOW_DAYLIGHT);
    int codes=0;
    for (int i=-1;i<=100;i++) if (weather_kind(i)>=0) codes++;
    assert(codes==28 && weather_kind(99)==THUNDER && weather_kind(86)==SNOW);
    invalid("71,","49,"); invalid("71,","71.1,"); invalid("71,","71,\"weather_code\":0,");
    invalid("1797748080","1797748200"); invalid("1797696000","1797609600");
    invalid("28800","0"); invalid("Asia/Shanghai","UTC"); invalid("°C","°F");
    invalid("-2.3","null"); invalid("-2.3","120"); invalid("[-5.0]","[5.0]");
    invalid("[-5.0]","[]"); invalid("[-5.0]","[-5,2]"); invalid("[-5.0]","false");
    assert(!weather_decode(sample,strlen(sample)-1,now,&w));
    assert(!weather_decode(sample,WX_MAX_BODY+1,now,&w));
    char buf[1024];
    int size=snprintf(buf,sizeof buf,"HTTP/1.1 200 OK\r\ncontent-length: %zu\r\n\r\n%s",strlen(sample),sample);
    assert(weather_response(buf,size,now,&w,NULL,NULL)==WX_OK);
    assert(weather_response(buf,size-1,now,&w,NULL,NULL)==WX_HTTP);
    buf[9]='3';
    assert(weather_response(buf,size,now,&w,NULL,NULL)==WX_HTTP);
    puts("offline weather: 28 WMO codes, validity, freshness, rollover and HTTP OK");
    travel_weather();
    return 0;
}
