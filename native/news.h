#ifndef DESK_NEWS_H
#define DESK_NEWS_H
#include <stddef.h>

enum { N_HOT, N_DAILY, N_STORY };
enum { N_LIMIT=512*1024, N_WIRE=N_LIMIT+16384, N_RATE=100, N_SAME, N_MISSING };
typedef struct {
    char id[80],title[769],source[128],original[513],canonical[513],text[6145];
} NewsItem;
typedef struct {
    NewsItem entries[5];
    char date[11],tag[128];
    int count,wait,status;
} NewsReply;
int news_fetch(int kind,const char *id,const char *tag,NewsReply *reply);
#endif
