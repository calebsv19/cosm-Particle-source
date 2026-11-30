#include "../src/runtime/command.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void request(const PsSession *s,const char *op,const char *args,unsigned long long id,char *out) {
    (void)snprintf(out,2048,"{\"schema\":\"particle_sim_command_v1\",\"op\":\"%s\",\"args\":%s,\"instance\":\"%s\",\"expected_revision\":\"%llu\",\"request_id\":\"%llu\"}",op,args,s->instance,s->revision,id);
}
int main(void) {
    PsExperiment e={0};strcpy(e.name,"reference");e.domain=1;e.ticks_per_second=3;e.step_ticks=1;e.total_steps=10;
    PsClock *a=calloc(1,sizeof(*a)),*b=calloc(1,sizeof(*b)),*saved=calloc(1,sizeof(*saved));assert(a&&b&&saved);
    assert(!ps_clock_init(&e,1,a));assert(!ps_clock_init(&e,1,b));
    assert(!ps_clock_advance(a,10,0,a));
    for(unsigned i=0;i<10;i++)assert(!ps_clock_advance(b,1,0,b));
    for(uint64_t i=0;i<=10;i++) {
        PsObservation left,right;
        assert(ps_clock_observe(a,1,i,&left)&&ps_clock_observe(b,1,i,&right));
        assert(left.time.ticks==i&&right.time.ticks==i);
    }
    CoreSimTimeRatio seconds;assert(core_sim_time_point_to_seconds(a->now,&seconds)==CORE_SIM_TIME_OK);
    assert(seconds.numerator==10&&seconds.denominator==3);
    PsObservation copy,actual;assert(ps_clock_observe(a,1,4,&copy));copy.time.ticks=77;
    assert(ps_clock_observe(a,1,4,&actual)&&actual.time.ticks==4);
    copy=actual;assert(!ps_clock_observe(a,2,4,&copy)&&!memcmp(&copy,&actual,sizeof(copy)));
    assert(!ps_clock_observe(a,1,11,&copy)&&!memcmp(&copy,&actual,sizeof(copy)));
    /* Deliberately malformed native state: fail after the first candidate addition. */
    assert(!ps_clock_init(&e,1,a));a->now.ticks=UINT64_MAX-1;*saved=*b;
    assert(ps_clock_advance(a,3,0,b));assert(!memcmp(b,saved,sizeof(*b)));
    a->now.ticks=0;a->step.timebase.domain=2;
    assert(ps_clock_advance(a,1,0,b));assert(!memcmp(b,saved,sizeof(*b)));
    e.total_steps=1000000;e.step_ticks=7;assert(!ps_clock_init(&e,1,a));
    while(a->completed_steps<a->total_steps)assert(!ps_clock_advance(a,1024,1,a));
    assert(a->now.ticks==7000000&&!a->running&&a->count==4096);
    assert(!ps_clock_observe(a,1,995904,&copy));
    assert(ps_clock_observe(a,1,995905,&copy)&&copy.time.ticks==995905*7ull);
    assert(!ps_clock_reset(a,b)&&b->generation==2&&!b->now.ticks&&b->count==1);
    assert(copy.time.ticks==995905*7ull);
    e.step_ticks=UINT64_MAX;e.total_steps=1;assert(!ps_clock_init(&e,1,a));
    assert(!ps_clock_advance(a,1,0,a)&&a->now.ticks==UINT64_MAX);
    /* Dispatcher late refusal, parser failure and copy isolation cover full session. */
    PsSession *s=calloc(1,sizeof(*s)),*before=calloc(1,sizeof(*before));assert(s&&before&&ps_session_init(s));
    e.step_ticks=1;e.total_steps=10;e.ticks_per_second=3;
    s->has_experiment=1;s->experiment=e;assert(!ps_clock_init(&e,1,&s->clock));
    char req[2048],reply[PS_REPLY_BYTES];request(s,"step","{\"steps\":\"3\"}",1,req);*before=*s;
    assert(ps_dispatch_fault(s,req,strlen(req),reply,-3)==2&&!memcmp(s,before,sizeof(*s)));
    PsJson parsed;assert(ps_json_parse(&parsed,req,strlen(req),-1));size_t count=parsed.allocations;ps_json_close(&parsed);
    for(size_t i=0;i<count;i++)assert(ps_dispatch_fault(s,req,strlen(req),reply,(long)i)==2&&!memcmp(s,before,sizeof(*s)));
    assert(!ps_dispatch(s,req,strlen(req),reply)&&s->clock.now.ticks==3);
    char oldreply[PS_REPLY_BYTES];memcpy(oldreply,reply,sizeof(reply));*before=*s;
    assert(!ps_dispatch(s,req,strlen(req),reply)&&s->clock.now.ticks==3&&!memcmp(s,before,sizeof(*s)));
    request(s,"step","{\"steps\":\"1\"}",2,req);assert(!ps_dispatch(s,req,strlen(req),reply));
    assert(strstr(oldreply,"\"ticks\":\"3\""));
    s->clock.generation=UINT64_MAX;*before=*s;request(s,"reset","{}",3,req);
    assert(ps_dispatch(s,req,strlen(req),reply)==2&&!memcmp(s,before,sizeof(*s)));
    printf("PASS: exact/grouped clocks, 1000000-step horizon, ring eviction, copied observation/output isolation, late overflow/domain refusal, %zu allocation failures + staged refusal, generation exhaustion; session=%zu bytes\n",count,sizeof(*s));
    free(s);free(before);free(a);free(b);free(saved);return 0;
}
