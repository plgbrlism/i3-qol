#include "i3-json.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *json_skip(const char *p)
{
    while (*p==' '||*p=='\t'||*p=='\n'||*p=='\r') p++;
    if (*p=='{' || *p=='[') {
        char cl = (*p=='{') ? '}' : ']';
        char op = *p;
        int depth=1; p++;
        while (*p && depth>0) {
            if (*p=='"') { p++; while(*p && !(*p=='"'&&*(p-1)!='\\')) p++; if(*p)p++; }
            else if(*p==op){depth++;p++;}
            else if(*p==cl){depth--;p++;}
            else p++;
        }
        return p;
    }
    if (*p=='"') {
        p++;
        while (*p && !(*p=='"'&&*(p-1)!='\\')) p++;
        return *p ? p+1 : p;
    }
    while (*p && *p!=',' && *p!='}' && *p!=']' && *p!=' ' && *p!='\n') p++;
    return p;
}

const char *obj_end(const char *p)
{
    return (*p=='{') ? json_skip(p) : p;
}

const char *jstr(const char *src, const char *key, char *out, size_t outlen)
{
    char needle[80]; snprintf(needle,sizeof(needle),"\"%s\"",key);
    const char *p = strstr(src,needle);
    if (!p) return NULL;
    p += strlen(needle);
    while (*p==' '||*p==':') p++;
    if (*p!='"') return NULL;
    p++;
    size_t i=0;
    while (*p && *p!='"' && i<outlen-1) out[i++]=*p++;
    out[i]='\0';
    return *p=='"' ? p+1 : p;
}

long jint(const char *src, const char *key)
{
    char needle[80]; snprintf(needle,sizeof(needle),"\"%s\"",key);
    const char *p = strstr(src,needle);
    if (!p) return 0;
    p+=strlen(needle);
    while (*p==' '||*p==':') p++;
    return strtol(p,NULL,10);
}
