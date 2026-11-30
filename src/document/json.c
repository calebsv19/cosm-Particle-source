#include "json.h"
#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
typedef struct { const unsigned char *p, *end; unsigned nodes, max_nodes; } Scan;
static void ws(Scan *s) { while (s->p<s->end && (*s->p==' '||*s->p=='\t'||*s->p=='\r'||*s->p=='\n')) s->p++; }
static int hex4(Scan *s, unsigned *v) {
    *v=0;
    for (int i=0;i<4;i++) {
        if(s->p==s->end)return 0;
        unsigned char c=*s->p++; unsigned d;
        if(c>='0'&&c<='9')d=c-'0';else if(c>='a'&&c<='f')d=c-'a'+10;
        else if(c>='A'&&c<='F')d=c-'A'+10;else return 0;
        *v=*v*16+d;
    }
    return 1;
}
static int string(Scan *s) {
    if(s->p==s->end||*s->p++!='"')return 0;
    while(s->p<s->end) {
        unsigned char c=*s->p++;
        if(c=='"')return 1;
        if(c<32)return 0;
        if(c=='\\') {
            if(s->p==s->end)return 0;
            c=*s->p++;
            if(c=='u') {
                unsigned u,v;
                if(!hex4(s,&u)||!u)return 0;
                if(u>=0xd800&&u<=0xdbff) {
                    if(s->end-s->p<2||s->p[0]!='\\'||s->p[1]!='u')return 0;
                    s->p+=2;
                    if(!hex4(s,&v)||v<0xdc00||v>0xdfff)return 0;
                } else if(u>=0xdc00&&u<=0xdfff)return 0;
            } else if(!strchr("\"\\/bfnrt",c))return 0;
        } else if(c>=128) {
            unsigned n,code,min;
            if(c>=0xc2&&c<=0xdf){n=1;code=c&31;min=0x80;}
            else if(c>=0xe0&&c<=0xef){n=2;code=c&15;min=0x800;}
            else if(c>=0xf0&&c<=0xf4){n=3;code=c&7;min=0x10000;}
            else return 0;
            for(unsigned i=0;i<n;i++) {
                if(s->p==s->end||(*s->p&0xc0)!=0x80)return 0;
                code=(code<<6)|(*s->p++&63);
            }
            if(code<min||code>0x10ffff||(code>=0xd800&&code<=0xdfff))return 0;
        }
    }
    return 0;
}
static int value(Scan *s,unsigned depth) {
    ws(s);if(s->p==s->end||++s->nodes>s->max_nodes)return 0;
    unsigned char c=*s->p;
    if(c=='"')return string(s);
    if(c=='{'||c=='[') {
        if(depth>=PS_JSON_DEPTH)return 0;
        s->p++;ws(s);unsigned char close=c=='{'?'}':']';unsigned members=0;
        if(s->p<s->end&&*s->p==close){s->p++;return 1;}
        for(;;) {
            if(c=='{') {
                if(++members>PS_OBJECT_MEMBERS||!string(s))return 0;
                ws(s);if(s->p==s->end||*s->p++!=':')return 0;
            }
            if(!value(s,depth+1))return 0;
            ws(s);if(s->p==s->end)return 0;
            if(*s->p==close){s->p++;return 1;}
            if(*s->p++!=',')return 0;
            ws(s);
        }
    }
    const char *literal=c=='t'?"true":c=='f'?"false":c=='n'?"null":NULL;
    if(literal) { size_t n=strlen(literal);if((size_t)(s->end-s->p)<n||memcmp(s->p,literal,n))return 0;s->p+=n;return 1; }
    if(c=='-'){s->p++;if(s->p==s->end)return 0;}
    if(*s->p=='0')s->p++;
    else { if(*s->p<'1'||*s->p>'9')return 0;while(s->p<s->end&&isdigit(*s->p))s->p++; }
    if(s->p<s->end&&*s->p=='.'){s->p++;if(s->p==s->end||!isdigit(*s->p))return 0;while(s->p<s->end&&isdigit(*s->p))s->p++;}
    if(s->p<s->end&&(*s->p=='e'||*s->p=='E')) {
        s->p++;if(s->p<s->end&&(*s->p=='+'||*s->p=='-'))s->p++;
        if(s->p==s->end||!isdigit(*s->p))return 0;
        while(s->p<s->end&&isdigit(*s->p))s->p++;
    }
    return 1;
}
/* Arena limits parser allocations before they occur. No per-node free needed. */
typedef struct { unsigned char *data; size_t used,calls,capacity; long fail_after; } Arena;
static Arena *active;
static void *allocate(size_t n) {
    size_t call=active->calls++;
    if(active->fail_after>=0 && call==(size_t)active->fail_after)return NULL;
    const size_t align=_Alignof(max_align_t);
    size_t offset=(active->used+align-1)/align*align;
    if(n>active->capacity||offset>active->capacity-n)return NULL;
    void *p=active->data+offset;active->used=offset+n;return p;
}
static void release(void *p) { (void)p; }
static int tree(const cJSON *j) {
    for(const cJSON *p=j;p;p=p->next) {
        if(cJSON_IsNumber(p)&&!isfinite(p->valuedouble))return 0;
        if(cJSON_IsObject(p))for(const cJSON *a=p->child;a;a=a->next)
            for(const cJSON *b=p->child;b!=a;b=b->next)
                if(!strcmp(a->string,b->string))return 0;
        if(p->child&&!tree(p->child))return 0;
    }
    return 1;
}
static int parse(PsJson *parsed,const char *bytes,size_t length,long fail_after,size_t max_bytes,unsigned max_nodes,size_t arena_bytes) {
    memset(parsed,0,sizeof(*parsed));parsed->error="invalid_json_or_limits";
    if(!bytes||!length||length>max_bytes||memchr(bytes,0,length))return 0;
    Scan s={(const unsigned char *)bytes,(const unsigned char *)bytes+length,0,max_nodes};
    if(!value(&s,0))return 0;
    ws(&s);if(s.p!=s.end)return 0;
    if(fail_after==-2){parsed->error="resource_limit";return 0;}
    parsed->arena=malloc(arena_bytes);
    if(!parsed->arena){parsed->error="resource_limit";return 0;}
    Arena arena={parsed->arena,0,0,arena_bytes,fail_after};active=&arena;
    cJSON_Hooks hooks={allocate,release};cJSON_InitHooks(&hooks);
    const char *end=NULL;
    parsed->root=cJSON_ParseWithLengthOpts(bytes,length,&end,0);
    cJSON_InitHooks(NULL);active=NULL;parsed->allocations=arena.calls;
    if(!parsed->root){parsed->error="parse_allocation_or_json_failure";return 0;}
    if(!tree(parsed->root)){parsed->error="duplicate_key_or_nonfinite";return 0;}
    parsed->error=NULL;return 1;
}
int ps_json_parse(PsJson *p,const char *b,size_t n,long f){return parse(p,b,n,f,PS_REQUEST_BYTES,PS_JSON_NODES,PS_PARSE_BYTES);}
int ps_json_parse_file(PsJson *p,const char *b,size_t n,long f){return parse(p,b,n,f,16u*1024u*1024u,32768u,PS_PARSE_BYTES);}
void ps_json_close(PsJson *parsed) { free(parsed->arena);memset(parsed,0,sizeof(*parsed)); }
int ps_json_keys(const cJSON *o,const char *const *keys,size_t count) {
    if(!cJSON_IsObject(o))return 0;
    size_t n=0;
    for(const cJSON *p=o->child;p;p=p->next) {
        size_t i=0;for(;i<count;i++)if(!strcmp(p->string,keys[i]))break;
        if(i==count)return 0;
        n++;
    }
    return n==count;
}
int ps_json_u64(const cJSON *j,unsigned long long *out) {
    if(!cJSON_IsString(j)||!j->valuestring[0])return 0;
    const unsigned char *p=(unsigned char *)j->valuestring;
    if(p[0]=='0'&&p[1])return 0;
    unsigned long long v=0;
    for(;*p;p++){if(*p<'0'||*p>'9'||v>(UINT64_MAX-(*p-'0'))/10)return 0;v=v*10+(*p-'0');}
    *out=v;return 1;
}

int ps_json_parse_physical(PsJson *p,const char *b,size_t n,long f){return parse(p,b,n,f,16u*1024u*1024u,65536u,8u*1024u*1024u);}
