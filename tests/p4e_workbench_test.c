#include "../src/workbench/workbench.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static unsigned checks;
static FILE *trace;
static void parity(PsWorkbench *w,PsSession *oracle){
    char *saved=NULL;size_t length=0;
    int save=strstr(w->request,"\"op\":\"scenario_save\"")||strstr(w->request,"\"op\":\"checkpoint_save\"")||strstr(w->request,"\"op\":\"result_export\"");
    if(save){assert(!ps_file_read(w->path,&saved,&length));assert(!unlink(w->path));}
    char reply[PS_REPLY_BYTES];int code=ps_dispatch(oracle,w->request,strlen(w->request),reply);
    if(code)fprintf(stderr,"parity: %s\n",reply);assert(!code);
    if(save){char *again=NULL;size_t n=0;assert(!ps_file_read(w->path,&again,&n));assert(n==length&&!memcmp(saved,again,n));free(again);free(saved);}
    assert(!memcmp(oracle,w->session,sizeof(*oracle)));checks++;
    char clock[1024]="null",particle[1024]="null";
    if(w->session->has_experiment){assert(ps_clock_json(&w->session->clock,clock,sizeof(clock)));assert(ps_particle_json(&w->session->clock.particles.live[0],particle,sizeof(particle)));}
    assert(fprintf(trace,"{\"request\":%s,\"clock\":%s,\"particle\":%s}\n",w->request,clock,particle)>0);
    if(w->session->has_experiment)assert(!memcmp(&w->viewer->snapshot->clock,&w->session->clock,sizeof(PsClock)));
}
static unsigned faults(PsWorkbench *w){
    PsSession *candidate=malloc(sizeof(*candidate)),*saved=malloc(sizeof(*saved));assert(candidate&&saved);*saved=*w->session;
    char request[512],reply[PS_REPLY_BYTES];int n=snprintf(request,sizeof(request),"{\"schema\":\"particle_sim_command_v1\",\"op\":\"step\",\"args\":{\"steps\":\"1\"},\"instance\":\"%s\",\"expected_revision\":\"%llu\",\"request_id\":\"100000\"}",saved->instance,saved->revision);assert(n>0&&(size_t)n<sizeof(request));
    unsigned failures=0;for(long f=0;f<1024;f++){*candidate=*saved;int code=ps_dispatch_fault(candidate,request,(size_t)n,reply,f);if(!code)break;assert(code==2&&!memcmp(candidate,saved,sizeof(*saved)));failures++;}
    assert(failures&&failures<1024);long extra[]={-9,-3};for(unsigned i=0;i<2;i++){*candidate=*saved;assert(ps_dispatch_fault(candidate,request,(size_t)n,reply,extra[i])==2&&!memcmp(candidate,saved,sizeof(*saved)));failures++;}
    /* The full contact replace payload, including angular arrays and policy. */
    char *descriptor=malloc(PS_DESCRIPTOR_BYTES),*replace=malloc(PS_REQUEST_BYTES);assert(descriptor&&replace&&ps_experiment_json(&saved->experiment,descriptor,PS_DESCRIPTOR_BYTES));
    n=snprintf(replace,PS_REQUEST_BYTES,"{\"schema\":\"particle_sim_command_v1\",\"op\":\"replace\",\"args\":{\"experiment\":%s},\"instance\":\"%s\",\"expected_revision\":\"%llu\",\"request_id\":\"100000\"}",descriptor,saved->instance,saved->revision);assert(n>0&&n<(int)PS_REQUEST_BYTES);
    unsigned replace_failures=0;for(long f=0;f<2048;f++){*candidate=*saved;int code=ps_dispatch_fault(candidate,replace,(size_t)n,reply,f);if(!code)break;assert(code==2&&!memcmp(candidate,saved,sizeof(*saved)));replace_failures++;}assert(replace_failures&&replace_failures<2048);
    free(descriptor);free(replace);free(candidate);free(saved);return failures+replace_failures;
}
int main(int argc,char **argv){
    assert(argc==2);PsWorkbench *w=calloc(1,sizeof(*w));PsViewer *v=calloc(1,sizeof(*v));PsSession *oracle=malloc(sizeof(*oracle)),*before=malloc(sizeof(*before));assert(w&&v&&oracle&&before&&ps_workbench_init(w,v));*oracle=*w->session;
    char path[PS_PATH_BYTES];assert(snprintf(path,sizeof(path),"%s/trace.jsonl",argv[1])<(int)sizeof(path));trace=fopen(path,"wx");assert(trace);
    assert(ps_workbench_preset(w,4));assert(ps_workbench_apply(w,1));parity(w,oracle);assert(ps_workbench_apply(w,0));parity(w,oracle);
    assert(w->session->clock.world.contact.enabled&&w->session->clock.particles.count==2);unsigned fault_checks=faults(w);
    /* Both sphere drafts expose complete angular state, via same readmission. */
    w->body=1;ps_workbench_fields(w);strcpy(w->fields[30],"1");assert(ps_workbench_apply(w,0));parity(w,oracle);assert(w->session->experiment.physical.initial[1].omega[2]==1);
    w->body=0;ps_workbench_fields(w);
    *before=*w->session;strcpy(w->fields[31],"0");assert(!ps_workbench_apply(w,0)&&!memcmp(before,w->session,sizeof(*before)));ps_workbench_fields(w);
    strcpy(w->fields[27],"1.5");assert(!ps_workbench_apply(w,0)&&!memcmp(before,w->session,sizeof(*before)));ps_workbench_fields(w);
    strcpy(w->fields[3],"2");assert(!ps_workbench_apply(w,0)&&!memcmp(before,w->session,sizeof(*before)));ps_workbench_fields(w);
    strcpy(w->fields[25],"1.01");assert(!ps_workbench_apply(w,0)&&!memcmp(before,w->session,sizeof(*before)));ps_workbench_fields(w);
    strcpy(w->fields[5],"25");assert(ps_workbench_control(w,"run"));parity(w,oracle);assert(w->session->clock.running);
    assert(!ps_workbench_apply(w,0));assert(ps_workbench_control(w,"pause"));parity(w,oracle);
    for(unsigned i=0;i<5;i++){assert(ps_workbench_control(w,"step"));parity(w,oracle);}
    assert(w->session->clock.particles.live[0].omega[1]!=0);
    /* Mutating a copied viewer never touches session state. */
    v->snapshot->clock.particles.live[0].omega[1]=99;assert(w->session->clock.particles.live[0].omega[1]!=99);
    assert(ps_workbench_control(w,"pause"));parity(w,oracle);
    const char *names[]={"scenario.psa","checkpoint.psa","result.psa"};const char *ops[]={"scenario_save","checkpoint_save","result_export"};char paths[3][PS_PATH_BYTES];
    for(unsigned i=0;i<3;i++)assert(snprintf(paths[i],sizeof(paths[i]),"%s/%s",argv[1],names[i])<(int)sizeof(paths[i]));
    for(unsigned i=0;i<2;i++){strcpy(w->path,paths[i]);assert(ps_workbench_file(w,ops[i]));parity(w,oracle);}
    strcpy(w->fields[5],"50");assert(ps_workbench_control(w,"run"));parity(w,oracle);assert(w->session->clock.completed_steps==200);
    strcpy(w->path,paths[2]);assert(ps_workbench_file(w,"result_export"));parity(w,oracle);
    assert(ps_workbench_open(w,paths[1]));parity(w,oracle);strcpy(w->fields[5],"50");assert(ps_workbench_control(w,"run"));parity(w,oracle);
    PsSnapshot *expected=calloc(1,sizeof(*expected));assert(expected&&!ps_artifact_read(paths[2],NULL,expected));
    assert(!memcmp(&expected->clock.particles,&w->session->clock.particles,sizeof(PsParticles)));
    assert(ps_workbench_open(w,paths[2]));parity(w,oracle);*before=*w->session;assert(!ps_workbench_control(w,"step")&&!memcmp(before,w->session,sizeof(*before)));
    v->selected=1;char summary[4096];assert(ps_viewer_summary(v,summary,sizeof(summary))&&strstr(summary,"spin rad/s")&&strstr(summary,"Integration defect"));
    assert(ps_workbench_open(w,paths[0]));parity(w,oracle);assert(ps_workbench_control(w,"reset"));parity(w,oracle);assert(!w->session->clock.completed_steps&&w->session->clock.particles.live[1].omega[2]==1);
    assert(!fclose(trace));printf("PASS P4e workbench: %u native dispatcher/copy/artifact parity operations; angular drafts, refusals, continuation and frozen readouts\n",checks);printf("PASS P4e atomicity: %u contact replace/step allocation and staged-candidate refusals preserve complete session\n",fault_checks);
    free(expected);free(oracle);free(before);ps_workbench_close(w);ps_viewer_close(v);free(w);free(v);return 0;
}
