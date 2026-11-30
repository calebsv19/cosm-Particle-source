#include "../src/workbench/workbench.h"
#include "../src/experiment/persistence.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static unsigned checks;
static FILE *trace;
/* Compare complete semantic state across independent decoding/allocation paths.
 * Struct padding and inactive array slots are not part of the session contract. */
static void session_equal(const PsSession *a,const PsSession *b){
    assert(!strcmp(a->instance,b->instance)&&a->revision==b->revision&&a->highest_request_id==b->highest_request_id&&a->has_experiment==b->has_experiment&&a->replay==b->replay&&a->cache_count==b->cache_count&&a->cache_next==b->cache_next);
    char ap[1024],bp[1024];assert(ps_provenance_json(&a->origin,ap,sizeof(ap))&&ps_provenance_json(&b->origin,bp,sizeof(bp))&&!strcmp(ap,bp));
    for(unsigned i=0;i<a->cache_count;i++){
        const PsRequestRecord *x=&a->cache[i],*y=&b->cache[i];
        assert(x->request_id==y->request_id&&x->expected_revision==y->expected_revision&&x->accepted_revision==y->accepted_revision&&!strcmp(x->mutation_id,y->mutation_id)&&!strcmp(x->artifact_id,y->artifact_id));
    }
    if(a->has_experiment){char *x=NULL,*y=NULL;size_t xn=0,yn=0;PsProvenance xp,yp;
        assert(a->clock.running==b->clock.running);PsClock *ac=malloc(sizeof(*ac)),*bc=malloc(sizeof(*bc));assert(ac&&bc);*ac=a->clock;*bc=b->clock;ac->running=bc->running=0;
        assert(!ps_artifact_encode(PS_CHECKPOINT_FILE,&a->experiment,ac,a->instance,"",0,0,&x,&xn,&xp));
        assert(!ps_artifact_encode(PS_CHECKPOINT_FILE,&b->experiment,bc,b->instance,"",0,0,&y,&yn,&yp));
        assert(xn==yn&&!memcmp(x,y,xn));free(x);free(y);free(ac);free(bc);
    }
}
static void parity(PsWorkbench *w,PsSession *oracle){
    char *published=NULL;size_t length=0;
    int save=strstr(w->request,"\"op\":\"scenario_save\"")||strstr(w->request,"\"op\":\"checkpoint_save\"")||strstr(w->request,"\"op\":\"result_export\"");
    /* Repeat native publication only after retiring this test's exact output;
     * compare bytes from the two independent owners as well as their sessions. */
    if(save){assert(!ps_file_read(w->path,&published,&length));assert(!unlink(w->path));}
    char reply[PS_REPLY_BYTES];int code=ps_dispatch(oracle,w->request,strlen(w->request),reply);
    if(code)fprintf(stderr,"parity %u: %s\n",checks,reply);assert(!code);
    if(save){char *again=NULL;size_t n=0;assert(!ps_file_read(w->path,&again,&n));assert(n==length&&!memcmp(published,again,n));free(again);free(published);}
    session_equal(oracle,w->session);checks++;
    char clock[1024]="null",particle[1024]="null";
    if(w->session->has_experiment){assert(ps_clock_json(&w->session->clock,clock,sizeof(clock)));const PsParticle *p=ps_particle_find(&w->session->clock.particles,1);if(p)assert(ps_particle_json(p,particle,sizeof(particle)));}
    assert(fprintf(trace,"{\"request\":%s,\"clock\":%s,\"particle\":%s}\n",w->request,clock,particle)>0);
    if(w->session->has_experiment){assert(!memcmp(&w->viewer->snapshot->clock,&w->session->clock,sizeof(PsClock)));assert(&w->viewer->snapshot->clock!=&w->session->clock);}
}
int main(int argc,char **argv){
    assert(argc==2);PsWorkbench *w=calloc(1,sizeof(*w));PsViewer *v=calloc(1,sizeof(*v));PsSession *oracle=malloc(sizeof(*oracle)),*before=malloc(sizeof(*before));
    assert(w&&v&&oracle&&before&&ps_workbench_init(w,v));char trace_path[PS_PATH_BYTES];assert(snprintf(trace_path,sizeof(trace_path),"%s/trace.jsonl",argv[1])<(int)sizeof(trace_path));trace=fopen(trace_path,"wx");assert(trace);*oracle=*w->session;
    for(unsigned preset=0;preset<4;preset++){
        assert(ps_workbench_preset(w,preset));assert(ps_workbench_apply(w,1));parity(w,oracle);
        assert(!w->session->clock.running);assert(ps_workbench_apply(w,0));parity(w,oracle);
        *before=*w->session;strcpy(w->fields[4],"-1");assert(!ps_workbench_apply(w,0)&&!memcmp(before,w->session,sizeof(*before)));ps_workbench_fields(w);
        if(preset){strcpy(w->fields[9],"0");assert(!ps_workbench_apply(w,0)&&!memcmp(before,w->session,sizeof(*before)));ps_workbench_fields(w);}
        strcpy(w->fields[5],"25");assert(ps_workbench_control(w,"run"));parity(w,oracle);assert(w->session->clock.running);
        *before=*w->session;assert(!ps_workbench_control(w,"step")&&!memcmp(before,w->session,sizeof(*before)));
        assert(!ps_workbench_control(w,"reset")&&!memcmp(before,w->session,sizeof(*before)));
        for(unsigned i=0;i<50;i++){assert(ps_workbench_call(w,"observe","{}",0));parity(w,oracle);}assert(w->session->clock.completed_steps==25);
        assert(ps_workbench_control(w,"pause"));parity(w,oracle);assert(!w->session->clock.running);
        assert(ps_workbench_control(w,"step"));parity(w,oracle);assert(w->session->clock.completed_steps==50);
        uint64_t generation=w->session->clock.generation;assert(ps_workbench_control(w,"reset"));parity(w,oracle);assert(w->session->clock.generation==generation+1&&!w->session->clock.now.ticks);
    }
    /* Draft changes and stale guards cannot mutate the accepted session or copied observation. */
    *before=*w->session;strcpy(w->fields[13],"9");w->draft_dirty=1;assert(!memcmp(before,w->session,sizeof(*before)));
    w->expected_revision--;assert(!ps_workbench_control(w,"step")&&!memcmp(before,w->session,sizeof(*before)));w->expected_revision=w->session->revision;
    char instance[33];strcpy(instance,w->instance);strcpy(w->instance,"00000000000000000000000000000000");assert(!ps_workbench_control(w,"step")&&!memcmp(before,w->session,sizeof(*before)));strcpy(w->instance,instance);
    ps_workbench_fields(w);strcpy(w->fields[5],"1025");assert(!ps_workbench_control(w,"run")&&!memcmp(before,w->session,sizeof(*before)));strcpy(w->fields[5],"1");
    assert(ps_workbench_control(w,"step"));parity(w,oracle);v->snapshot->clock.now.ticks=9999;assert(w->session->clock.now.ticks!=9999);
    assert(ps_workbench_control(w,"pause"));parity(w,oracle);
    char scenario[PS_PATH_BYTES],checkpoint[PS_PATH_BYTES],result[PS_PATH_BYTES];
    assert(snprintf(scenario,sizeof(scenario),"%s/scenario.psa",argv[1])<(int)sizeof(scenario));
    assert(snprintf(checkpoint,sizeof(checkpoint),"%s/checkpoint.psa",argv[1])<(int)sizeof(checkpoint));
    assert(snprintf(result,sizeof(result),"%s/result.psa",argv[1])<(int)sizeof(result));
    strcpy(w->path,scenario);assert(ps_workbench_file(w,"scenario_save"));parity(w,oracle);
    *before=*w->session;assert(!ps_workbench_file(w,"scenario_save")&&!memcmp(before,w->session,sizeof(*before)));
    strcpy(w->path,checkpoint);assert(ps_workbench_file(w,"checkpoint_save"));parity(w,oracle);
    uint64_t ticks=w->session->clock.now.ticks;assert(ps_workbench_control(w,"step"));parity(w,oracle);
    assert(ps_workbench_open(w,checkpoint));parity(w,oracle);assert(w->session->clock.now.ticks==ticks&&!w->session->replay);
    assert(ps_workbench_control(w,"step"));parity(w,oracle);
    strcpy(w->fields[5],"500");if(!ps_workbench_control(w,"run")){fprintf(stderr,"terminal run: %s\n",w->notice);abort();}parity(w,oracle);assert(!w->session->clock.running);
    strcpy(w->path,result);assert(ps_workbench_file(w,"result_export"));parity(w,oracle);
    assert(ps_workbench_open(w,result));parity(w,oracle);assert(w->session->replay&&!v->live);
    *before=*w->session;assert(!ps_workbench_control(w,"step")&&!memcmp(before,w->session,sizeof(*before)));
    assert(!ps_workbench_control(w,"reset")&&!memcmp(before,w->session,sizeof(*before)));
    assert(!ps_workbench_open(w,"relative.psa")&&!memcmp(before,w->session,sizeof(*before)));
    assert(ps_workbench_open(w,scenario));parity(w,oracle);assert(!w->session->clock.now.ticks&&!w->session->replay);
    /* Different command grouping gives identical physics and exact timestamps. */
    assert(ps_workbench_preset(w,1)&&ps_workbench_apply(w,0));parity(w,oracle);
    strcpy(w->fields[5],"1");for(unsigned i=0;i<100;i++){assert(ps_workbench_control(w,"step"));parity(w,oracle);}
    PsClock *grouped=malloc(sizeof(*grouped));assert(grouped);assert(!ps_clock_init(&w->session->experiment,w->session->clock.generation,grouped));assert(!ps_clock_advance(grouped,100,0,grouped));char *left=NULL,*right=NULL;size_t ln=0,rn=0;PsProvenance lp,rp;
    assert(!ps_artifact_encode(PS_CHECKPOINT_FILE,&w->session->experiment,grouped,w->instance,"",0,0,&left,&ln,&lp));
    assert(!ps_artifact_encode(PS_CHECKPOINT_FILE,&w->session->experiment,&w->session->clock,w->instance,"",0,0,&right,&rn,&rp));
    assert(ln==rn&&!memcmp(left,right,ln));free(left);free(right);
    printf("PASS P3b: %u complete semantic native-dispatch/session/copy parity checks; four profile forms; stale and invalid rollback; explicit batches; pause/reset; create-only saves; inspected-ID checkpoint continuation; frozen result refusal; grouping independence\n",checks);
    assert(!fclose(trace));free(grouped);ps_workbench_close(w);ps_viewer_close(v);free(w);free(v);free(oracle);free(before);return 0;
}
