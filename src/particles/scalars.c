#include "particles.h"
#include "../contact/profile.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void ps_write(PsWriter *w,const char *format,...) {
    if(!w->ok)return;
    va_list a;va_start(a,format);int n=vsnprintf(w->data+w->used,w->size-w->used,format,a);va_end(a);
    if(n<0||(size_t)n>=w->size-w->used){w->ok=0;return;}w->used+=(size_t)n;
}
int ps_scalar(const cJSON *j,double *out,double limit) {
    if(!cJSON_IsString(j))return 0;
    const char *s=j->valuestring;size_t n=strlen(s);
    if(!n||n>32)return 0;
    /* Decimal grammar only; reject whitespace, hex, NaN, infinity and underflow. */
    size_t i=s[0]=='-'?1:0;if(i==n)return 0;
    if(s[i]=='0')i++;else {if(s[i]<'1'||s[i]>'9')return 0;while(s[i]>='0'&&s[i]<='9')i++;}
    if(s[i]=='.'){i++;size_t start=i;while(s[i]>='0'&&s[i]<='9')i++;if(i==start)return 0;}
    if(s[i]=='e'||s[i]=='E'){i++;if(s[i]=='+'||s[i]=='-')i++;size_t start=i;while(s[i]>='0'&&s[i]<='9')i++;if(i==start)return 0;}
    if(i!=n)return 0;
    char *end;double v=strtod(s,&end);
    if(*end||!isfinite(v)||fabs(v)>limit)return 0;
    if(v==0)for(size_t k=0;k<n&&s[k]!='e'&&s[k]!='E';k++)if(s[k]>='1'&&s[k]<='9')return 0;
    *out=v;return 1;
}
int ps_vector(const cJSON *j,double out[3],double limit) {
    if(!cJSON_IsArray(j)||cJSON_GetArraySize(j)!=3)return 0;
    unsigned i=0;for(const cJSON *p=j->child;p;p=p->next,i++)if(!ps_scalar(p,&out[i],limit))return 0;
    return 1;
}
static const cJSON *get(const cJSON *j,const char *k){return cJSON_GetObjectItemCaseSensitive(j,k);}
const char *ps_particle_admit(const cJSON *j,int with_id,PsParticle *out) {
    const char *const keys[]={"mass","radius","material","position","velocity","id"};
    if(!ps_json_keys(j,keys,with_id?6:5))return "particle_keys";
    PsParticle p={0};unsigned long long id=0,material;
    if((with_id&&(!ps_json_u64(get(j,"id"),&id)||!id))||
       !ps_json_u64(get(j,"material"),&material)||!material||material>32||
       !ps_scalar(get(j,"mass"),&p.mass,1e12)||p.mass<1e-12||
       !ps_scalar(get(j,"radius"),&p.radius,1e12)||p.radius<1e-12||
       !ps_vector(get(j,"position"),p.x,1e12)||!ps_vector(get(j,"velocity"),p.v,1e12))return "particle_range";
    p.id=id;p.material=(unsigned)material;*out=p;return NULL;
}
int ps_particle_row(const PsParticle *p,char *out,size_t size) {
    int n=snprintf(out,size,"%llu;%u;%.17g;%.17g;%.17g;%.17g;%.17g;%.17g;%.17g;%.17g",(unsigned long long)p->id,p->material,p->mass,p->radius,p->x[0],p->x[1],p->x[2],p->v[0],p->v[1],p->v[2]);
    if(n<0||(size_t)n>=size)return 0;
    if(p->deposited){int k=snprintf(out+n,size-(size_t)n,";1;%u",p->collector_id);if(k<0||(size_t)k>=size-(size_t)n)return 0;}
    if(p->rotational){int k=snprintf(out+n,size-(size_t)n,";c;%.17g;%.17g;%.17g;%.17g;%.17g;%.17g;%.17g",p->omega[0],p->omega[1],p->omega[2],p->orientation[0],p->orientation[1],p->orientation[2],p->orientation[3]);if(k<0||(size_t)k>=size-(size_t)n)return 0;}
    return 1;
}
int ps_particle_unrow(const char *row,PsParticle *out) {
    if(strlen(row)>=768)return 0;
    char copy[768];strcpy(copy,row);char *fields[18];unsigned n=0;char *p=copy;
    fields[n++]=p;for(;*p;p++)if(*p==';'){*p=0;if(n==18)return 0;fields[n++]=p+1;}
    if(n!=10&&n!=12&&n!=18)return 0;
    cJSON j={0};j.type=cJSON_String;PsParticle v={0};unsigned long long id,material;
    j.valuestring=fields[0];if(!ps_json_u64(&j,&id)||!id)return 0;
    j.valuestring=fields[1];if(!ps_json_u64(&j,&material)||!material||material>32)return 0;
    double values[8];for(unsigned i=0;i<8;i++){j.valuestring=fields[i+2];if(!ps_scalar(&j,&values[i],1e12))return 0;}
    if(values[0]<1e-12||values[1]<1e-12)return 0;
    if(n==12){unsigned long long status,collector;j.valuestring=fields[10];if(!ps_json_u64(&j,&status)||status!=1)return 0;j.valuestring=fields[11];if(!ps_json_u64(&j,&collector)||!collector||collector>PS_PLANE_CAP)return 0;v.deposited=1;v.collector_id=(unsigned)collector;}
    if(n==18){if(strcmp(fields[10],"c"))return 0;v.rotational=1;for(unsigned i=0;i<7;i++){j.valuestring=fields[11+i];double z;if(!ps_scalar(&j,&z,100))return 0;if(i<3)v.omega[i]=z;else v.orientation[i-3]=z;}if(!ps_angular_valid(&v))return 0;}
    v.id=id;v.material=(unsigned)material;v.mass=values[0];v.radius=values[1];
    memcpy(v.x,values+2,3*sizeof(double));memcpy(v.v,values+5,3*sizeof(double));*out=v;return 1;
}
int ps_particle_inside(const PsWorld *w,const PsParticle *p) {
    for(unsigned k=0;k<3;k++)if(p->x[k]<w->min[k]||p->x[k]>w->max[k])return 0;
    return 1;
}
