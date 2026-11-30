/* Optional v1 presentation artifact; existing .psa codecs and meanings are untouched. */
#include "recording.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <ctype.h>
#include <math.h>
#define U(v) ((unsigned long long)(v))
static void body_write(PsWriter *w,const PsParticle *p){
 ps_write(w,"body %llu %u %u %u %u %a %a",U(p->id),p->material,p->deposited,p->collector_id,p->rotational,p->mass,p->radius);
 for(unsigned k=0;k<3;k++)ps_write(w," %a",p->x[k]);for(unsigned k=0;k<3;k++)ps_write(w," %a",p->v[k]);for(unsigned k=0;k<3;k++)ps_write(w," %a",p->omega[k]);for(unsigned k=0;k<4;k++)ps_write(w," %a",p->orientation[k]);ps_write(w,"\n");
}
const char *ps_recording_save(const PsRecording *r,const char *path){
 if(!path||strlen(path)<5||strcmp(path+strlen(path)-4,".psr"))return "recording_requires_psr_path";
 const char *error=ps_recording_validate(r);if(error)return error;
 char *data=malloc(PS_RECORD_FILE_BYTES);if(!data)return "recording_allocation";
 /* Fixed header room; publication remains create-only via the existing file owner. */
 PsWriter w={data+256,PS_RECORD_FILE_BYTES-256,0,1};
 ps_write(&w,"coordinates right_handed_z_up_meters\nengine %s\nscenario %s\ninstance %s\nrevisions %llu %llu\ngeneration %llu\ntimebase %llu %llu\nstep_ticks %llu\ntotal_steps %llu\nstatus %u\nframes %u\nname ",r->engine,r->scenario,r->instance,U(r->first_revision),U(r->last_revision),U(r->generation),U(r->domain),U(r->rate),U(r->step_ticks),U(r->total_steps),r->status==PS_RECORD_CAPTURING?PS_RECORD_STOPPED:r->status,r->count);
 if(!r->name[0])ps_write(&w,"-");else for(const unsigned char *p=(const unsigned char*)r->name;*p;p++)ps_write(&w,"%02x",*p);
 ps_write(&w,"\nbounds %u",r->visual_world.enabled?1u:0u);for(unsigned k=0;k<3;k++)ps_write(&w," %a",r->visual_world.min[k]);for(unsigned k=0;k<3;k++)ps_write(&w," %a",r->visual_world.max[k]);
 ps_write(&w,"\nplanes %u\n",r->visual_world.plane_count);
 for(unsigned i=0;i<r->visual_world.plane_count;i++){const PsPlane *p=&r->visual_world.planes[i];ps_write(&w,"plane %u %a %a %a %a\n",p->id,p->normal[0],p->normal[1],p->normal[2],p->offset);}
 for(unsigned i=0;i<r->count;i++){const PsRecordFrame *f=&r->frames[i];ps_write(&w,"frame %llu %llu %u\n",U(f->step),U(f->ticks),f->count);for(unsigned j=0;j<f->count;j++)body_write(&w,&f->bodies[j]);}
 char hash[65],header[256];if(!w.ok||!ps_digest(w.data,w.used,hash)){free(data);return "recording_file_budget";}
 int n=snprintf(header,sizeof(header),"particle_sim_recording_v1\npayload %zu\nsha256 %s\n\n",w.used,hash);
 if(n<=0||n>=256){free(data);return "recording_header";}memmove(data+n,w.data,w.used);memcpy(data,header,(size_t)n);PsPublication receipt;error=ps_file_write_new(path,data,(size_t)n+w.used,&receipt,0);free(data);return error;
}
typedef struct { char *next;int ok; } Reader;
static char *word(Reader *r){
 if(!r->ok)return NULL;while(*r->next&&isspace((unsigned char)*r->next))r->next++;
 if(!*r->next){r->ok=0;return NULL;}char *begin=r->next;while(*r->next&&!isspace((unsigned char)*r->next))r->next++;
 if(r->next-begin>599){r->ok=0;return NULL;}if(*r->next)*r->next++=0;return begin;
}
static void expect(Reader *r,const char *expected){char *s=word(r);if(!s||strcmp(s,expected))r->ok=0;}
static uint64_t integer(Reader *r){
 char *s=word(r),*end;if(!s)return 0;if(!isdigit((unsigned char)*s)||(s[0]=='0'&&s[1])){r->ok=0;return 0;}
 errno=0;unsigned long long value=strtoull(s,&end,10);if(errno||*end)r->ok=0;return value;
}
static unsigned bounded(Reader *r,unsigned limit){uint64_t n=integer(r);if(n>limit){r->ok=0;return 0;}return (unsigned)n;}
static double scalar(Reader *r){char *s=word(r),*end;if(!s)return 0;errno=0;double v=strtod(s,&end);if(*end||!isfinite(v))r->ok=0;return v;}
static void hexword(Reader *r,char *out,unsigned length){char *s=word(r);if(!s||!ps_hex(s,length)){r->ok=0;return;}memcpy(out,s,length+1);}
static int nibble(char x){return x>='0'&&x<='9'?x-'0':x>='a'&&x<='f'?x-'a'+10:-1;}
const char *ps_recording_open(const char *path,PsRecording **out){
 char *data=NULL;size_t length=0;const char *error=ps_file_read(path,&data,&length);if(error)return error;
 char *split=strstr(data,"\n\n");if(!split||split-data>255){free(data);return "recording_header";}*split=0;char *payload=split+2;size_t bytes=length-(size_t)(payload-data);Reader h={data,1};expect(&h,"particle_sim_recording_v1");expect(&h,"payload");uint64_t declared=integer(&h);expect(&h,"sha256");char wanted[65]={0};hexword(&h,wanted,64);char actual[65];while(*h.next&&isspace((unsigned char)*h.next))h.next++;
 if(!h.ok||*h.next||declared!=bytes||!ps_digest(payload,bytes,actual)||strcmp(wanted,actual)){free(data);return "recording_header_or_digest";}
 PsRecording *r=calloc(1,sizeof(*r));if(!r){free(data);return "recording_allocation";}Reader p={payload,1};
 expect(&p,"coordinates");expect(&p,"right_handed_z_up_meters");expect(&p,"engine");hexword(&p,r->engine,64);expect(&p,"scenario");hexword(&p,r->scenario,64);expect(&p,"instance");hexword(&p,r->instance,32);
 expect(&p,"revisions");r->first_revision=integer(&p);r->last_revision=integer(&p);expect(&p,"generation");r->generation=integer(&p);expect(&p,"timebase");r->domain=integer(&p);r->rate=integer(&p);expect(&p,"step_ticks");r->step_ticks=integer(&p);expect(&p,"total_steps");r->total_steps=integer(&p);expect(&p,"status");r->status=(PsRecordStatus)bounded(&p,PS_RECORD_EXHAUSTED);if(r->status==PS_RECORD_CAPTURING)p.ok=0;expect(&p,"frames");r->count=bounded(&p,PS_RECORD_FRAMES);expect(&p,"name");char *name=word(&p);
 if(name&&strcmp(name,"-")){size_t n=strlen(name);if(n%2||n>512)p.ok=0;else for(size_t i=0;i<n/2;i++){int a=nibble(name[2*i]),b=nibble(name[2*i+1]);if(a<0||b<0||!(a*16+b)){p.ok=0;break;}r->name[i]=(char)(a*16+b);}}
 expect(&p,"bounds");r->visual_world.enabled=(int)bounded(&p,1);for(unsigned k=0;k<3;k++)r->visual_world.min[k]=scalar(&p);for(unsigned k=0;k<3;k++)r->visual_world.max[k]=scalar(&p);
 expect(&p,"planes");r->visual_world.plane_count=bounded(&p,PS_PLANE_CAP);
 for(unsigned i=0;p.ok&&i<r->visual_world.plane_count;i++){PsPlane *plane=&r->visual_world.planes[i];expect(&p,"plane");plane->id=bounded(&p,UINT32_MAX);for(unsigned k=0;k<3;k++)plane->normal[k]=scalar(&p);plane->offset=scalar(&p);}
 if(p.ok&&r->count)r->frames=calloc(PS_RECORD_FRAMES,sizeof(*r->frames));if(!r->frames)p.ok=0;
 for(unsigned i=0;p.ok&&i<r->count;i++){PsRecordFrame *f=&r->frames[i];expect(&p,"frame");f->step=integer(&p);f->ticks=integer(&p);f->count=bounded(&p,PS_RECORD_BODIES);
  for(unsigned j=0;p.ok&&j<f->count;j++){PsParticle *b=&f->bodies[j];expect(&p,"body");b->id=integer(&p);b->material=bounded(&p,UINT32_MAX);b->deposited=bounded(&p,1);b->collector_id=bounded(&p,UINT32_MAX);b->rotational=bounded(&p,1);b->mass=scalar(&p);b->radius=scalar(&p);for(unsigned k=0;k<3;k++)b->x[k]=scalar(&p);for(unsigned k=0;k<3;k++)b->v[k]=scalar(&p);for(unsigned k=0;k<3;k++)b->omega[k]=scalar(&p);for(unsigned k=0;k<4;k++)b->orientation[k]=scalar(&p);}
 }
 while(*p.next&&isspace((unsigned char)*p.next))p.next++;
 error=!p.ok||*p.next?"recording_payload":ps_recording_validate(r);free(data);if(error){ps_recording_free(r);return error;}*out=r;return NULL;
}
