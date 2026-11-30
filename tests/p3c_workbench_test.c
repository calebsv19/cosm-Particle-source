#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "../src/workbench/workbench.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/resource.h>
static const char *base;static unsigned checks;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"P3c check %u failed at %s:%d: %s\n",checks,__FILE__,__LINE__,#x);abort();}}while(0)
static double now(void){struct timespec t;CHECK(!clock_gettime(CLOCK_MONOTONIC,&t));return t.tv_sec+t.tv_nsec*1e-9;}
static PsWorkbench *create(void){PsWorkbench *w=calloc(1,sizeof(*w));PsViewer *v=calloc(1,sizeof(*v));CHECK(w&&v&&ps_workbench_init(w,v));return w;}
static void destroy(PsWorkbench *w){PsViewer *v=w->viewer;ps_workbench_close(w);ps_viewer_close(v);free(v);free(w);}
static void path(PsWorkbench *w,unsigned profile,const char *kind){CHECK(snprintf(w->path,sizeof(w->path),"%s/profile-%u-%s.psa",base,profile,kind)<(int)sizeof(w->path));}
static void finish(PsWorkbench *w){strcpy(w->fields[5],"1024");while(w->session->clock.completed_steps<w->session->clock.total_steps)CHECK(ps_workbench_control(w,"run"));CHECK(!w->session->clock.running);}
static void canonical(const PsSession *s,char **bytes,size_t *size){
    PsClock *c=malloc(sizeof(*c));CHECK(c);*c=s->clock;c->generation=1;for(unsigned i=0;i<c->count;i++)c->records[(c->first_slot+i)%PS_OBSERVATIONS].generation=1;
    PsProvenance p;CHECK(!ps_artifact_encode(PS_CHECKPOINT_FILE,&s->experiment,c,"00000000000000000000000000000000","",0,0,bytes,size,&p));free(c);
}
static void equal(const PsSession *a,const PsSession *b){char *x=NULL,*y=NULL;size_t xn,yn;canonical(a,&x,&xn);canonical(b,&y,&yn);CHECK(xn==yn&&!memcmp(x,y,xn));free(x);free(y);}
static void refusal(PsWorkbench *w,const char *op,const char *args){
    PsSession *saved=malloc(sizeof(*saved));CHECK(saved);*saved=*w->session;char digest[65],after[65];CHECK(ps_digest(w->viewer->snapshot,sizeof(PsSnapshot),digest));
    CHECK(!ps_workbench_call(w,op,args,1));CHECK(!memcmp(saved,w->session,sizeof(*saved)));CHECK(ps_digest(w->viewer->snapshot,sizeof(PsSnapshot),after)&&!strcmp(digest,after));free(saved);
}
static void workflow(unsigned profile,const char *grid){
    PsWorkbench *w=create();
    if(profile<4)CHECK(ps_workbench_preset(w,profile));else CHECK(ps_workbench_open(w,grid));
    CHECK(ps_workbench_apply(w,1));CHECK(ps_workbench_apply(w,0));
    if(!profile){strcpy(w->fields[2],"3");strcpy(w->fields[3],"7");CHECK(ps_workbench_apply(w,0));}
    path(w,profile,"scenario");CHECK(ps_workbench_file(w,"scenario_save"));char scenario[PS_PATH_BYTES];strcpy(scenario,w->path);
    strcpy(w->fields[5],"13");CHECK(ps_workbench_control(w,"run"));
    refusal(w,"reset","{}");refusal(w,"step","{\"steps\":\"1\"}");
    CHECK(ps_workbench_control(w,"pause"));path(w,profile,"checkpoint");CHECK(ps_workbench_file(w,"checkpoint_save"));char checkpoint[PS_PATH_BYTES];strcpy(checkpoint,w->path);
    PsWorkbench *restart=create();CHECK(ps_workbench_open(restart,checkpoint));CHECK(restart->session->clock.now.ticks==w->session->clock.now.ticks);
    finish(w);finish(restart);equal(w->session,restart->session);
    PsWorkbench *grouped=create();CHECK(ps_workbench_open(grouped,scenario));strcpy(grouped->fields[5],"1");
    while(grouped->session->clock.completed_steps<grouped->session->clock.total_steps)CHECK(ps_workbench_control(grouped,"step"));equal(w->session,grouped->session);
    CHECK(ps_ledger_valid(&w->session->clock.particles));
    path(w,profile,"result");CHECK(ps_workbench_file(w,"result_export"));PsWorkbench *replay=create();CHECK(ps_workbench_open(replay,w->path));CHECK(replay->session->replay&&!replay->viewer->live);equal(w->session,replay->session);
    refusal(replay,"run","{\"steps\":\"1\"}");refusal(replay,"reset","{}");
    for(unsigned i=0;i<100;i++){PsObservation observation;CHECK(ps_clock_observe(&replay->viewer->snapshot->clock,replay->viewer->snapshot->clock.generation,replay->viewer->sample,&observation));}
    destroy(replay);destroy(grouped);destroy(restart);destroy(w);
}
static void failures(void){
    PsWorkbench *w=create();CHECK(ps_workbench_apply(w,0));
    refusal(w,"step","{\"steps\":\"0\"}");refusal(w,"step","{\"steps\":\"1025\"}");refusal(w,"step","{\"steps\":\"01\"}");
    unsigned long long revision=w->expected_revision;w->expected_revision++;refusal(w,"pause","{}");w->expected_revision=revision;
    char instance[33];strcpy(instance,w->instance);strcpy(w->instance,"00000000000000000000000000000000");refusal(w,"pause","{}");strcpy(w->instance,instance);
    path(w,9,"checkpoint");CHECK(ps_workbench_file(w,"checkpoint_save"));char saved[PS_PATH_BYTES];strcpy(saved,w->path);
    char args[PS_PATH_BYTES+128];CHECK(snprintf(args,sizeof(args),"{\"path\":\"%s\"}",saved)<(int)sizeof(args));refusal(w,"checkpoint_save",args);
    CHECK(snprintf(args,sizeof(args),"{\"path\":\"%s\",\"artifact_id\":\"0000000000000000000000000000000000000000000000000000000000000000\"}",saved)<(int)sizeof(args));refusal(w,"checkpoint_open",args);
    PsSession *before=malloc(sizeof(*before));CHECK(before);*before=*w->session;
    char missing[PS_PATH_BYTES];CHECK(snprintf(missing,sizeof(missing),"%s/missing.psa",base)<(int)sizeof(missing));CHECK(!ps_workbench_open(w,missing));CHECK(!memcmp(before,w->session,sizeof(*before)));
    char link[PS_PATH_BYTES];CHECK(snprintf(link,sizeof(link),"%s/link.psa",base)<(int)sizeof(link));CHECK(!symlink(saved,link));CHECK(!ps_workbench_open(w,link));CHECK(!memcmp(before,w->session,sizeof(*before)));
    char corrupt[PS_PATH_BYTES];CHECK(snprintf(corrupt,sizeof(corrupt),"%s/corrupt.psa",base)<(int)sizeof(corrupt));PsPublication receipt;CHECK(!ps_file_write_new(corrupt,"not_an_artifact",15,&receipt,0));CHECK(!ps_workbench_open(w,corrupt));CHECK(!memcmp(before,w->session,sizeof(*before)));
    strcpy(w->fields[9],"nan");CHECK(!ps_workbench_apply(w,0));CHECK(!memcmp(before,w->session,sizeof(*before)));
    free(before);destroy(w);
}
static double capacity(void){
    PsWorkbench *w=create();CHECK(ps_workbench_apply(w,0));PsExperiment *e=malloc(sizeof(*e));PsClock *c=malloc(sizeof(*c));CHECK(e&&c);*e=w->session->experiment;
    e->total_steps=1024;e->physical.count=PS_PARTICLE_CAP;e->physical.tracked_count=PS_TRACK_CAP;e->physical.world.gravity[2]=0;
    for(unsigned i=0;i<PS_PARTICLE_CAP;i++){e->physical.initial[i]=(PsParticle){.id=i+1,.material=1,.mass=.25,.radius=.01,.x={0,0,4}};}
    for(unsigned i=0;i<PS_TRACK_CAP;i++)e->physical.tracked[i]=i+1;
    CHECK(!ps_clock_init(e,1,c));char *bytes=NULL;size_t size;PsProvenance p;CHECK(!ps_artifact_encode(PS_SCENARIO_FILE,e,c,w->instance,"",0,0,&bytes,&size,&p));
    path(w,10,"maximum");PsPublication receipt;CHECK(!ps_file_write_new(w->path,bytes,size,&receipt,0));free(bytes);CHECK(ps_workbench_open(w,w->path));CHECK(w->session->clock.particles.count==PS_PARTICLE_CAP);
    PsSession *saved=malloc(sizeof(*saved));CHECK(saved);*saved=*w->session;CHECK(!ps_workbench_apply(w,1));CHECK(!memcmp(saved,w->session,sizeof(*saved)));free(saved);
    double start=now();finish(w);double elapsed=now()-start;
    CHECK(w->session->clock.particles.track_count==PS_TRACK_CAP);for(unsigned i=0;i<PS_TRACK_CAP;i++)CHECK(w->session->clock.particles.tracks[i].count==PS_TRACK_SAMPLES);
    CHECK(ps_ledger_valid(&w->session->clock.particles));
    CHECK(ps_workbench_preset(w,0));strcpy(w->fields[4],"4200");CHECK(ps_workbench_apply(w,0));finish(w);CHECK(w->session->clock.count==PS_OBSERVATIONS);
    PsObservation o;CHECK(!ps_clock_observe(&w->session->clock,w->session->clock.generation,0,&o));CHECK(ps_clock_observe(&w->session->clock,w->session->clock.generation,4200,&o));
    free(e);free(c);destroy(w);return elapsed;
}
int main(int argc,char **argv){CHECK(argc==3);base=argv[1];double start=now();for(unsigned i=0;i<5;i++)workflow(i,argv[2]);failures();double max_batch=capacity();struct rusage usage;CHECK(!getrusage(RUSAGE_SELF,&usage));
    printf("{\"checkpoint\":\"P3c\",\"passed\":true,\"checks\":%u,\"profiles\":5,\"max_particles\":4096,\"max_tracks\":64,\"max_batch_seconds\":%.6f,\"elapsed_seconds\":%.6f,\"max_rss_bytes\":%ld}\n",checks,max_batch,now()-start,usage.ru_maxrss);return 0;}
