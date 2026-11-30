#include "../src/runtime/command.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const char scenario[]="{\"schema\":\"particle_sim_experiment_v1\",\"profile\":\"clock_only_v1\",\"name\":\"reference\",\"coordinate_system\":\"right_handed_z_up_meters\",\"timebase\":{\"domain\":\"1\",\"ticks_per_second\":\"1000\"},\"step_ticks\":\"1\",\"total_steps\":\"1000\",\"particles\":[]}";
static void request(const PsSession *s,unsigned long long id,unsigned long long revision,char *out) {
    (void)snprintf(out,2048,"{\"schema\":\"particle_sim_command_v1\",\"op\":\"replace\",\"args\":{\"experiment\":%s},\"instance\":\"%s\",\"expected_revision\":\"%llu\",\"request_id\":\"%llu\"}",scenario,s->instance,revision,id);
}
int main(void) {
    PsSession *owned=calloc(1,sizeof(*owned));assert(owned);
#define s (*owned)
    assert(ps_session_init(&s));
    char req[2048],reply[PS_REPLY_BYTES];request(&s,1,0,req);
    PsJson parsed;assert(ps_json_parse(&parsed,req,strlen(req),-1));
    size_t allocations=parsed.allocations;ps_json_close(&parsed);assert(allocations>20);
    PsSession *saved=malloc(sizeof(*saved));assert(saved);*saved=s;
#define before (*saved)
    assert(ps_dispatch_fault(&s,req,strlen(req),reply,-2)==2);
    assert(!memcmp(&s,&before,sizeof(s)));
    for(size_t i=0;i<allocations;i++) {
        assert(ps_dispatch_fault(&s,req,strlen(req),reply,(long)i)==2);
        assert(!memcmp(&s,&before,sizeof(s)));
    }
    assert(!ps_dispatch(&s,req,strlen(req),reply));assert(s.revision==1&&s.has_experiment);
    before=s;assert(!ps_dispatch(&s,req,strlen(req),reply));
    assert(strstr(reply,"\"duplicate\":true")&&!memcmp(&s,&before,sizeof(s)));
    request(&s,2,0,req);assert(ps_dispatch(&s,req,strlen(req),reply)==2);
    assert(strstr(reply,"stale_revision")&&!memcmp(&s,&before,sizeof(s)));
    for(unsigned long long i=2;i<=65;i++){request(&s,i,s.revision,req);assert(!ps_dispatch(&s,req,strlen(req),reply));}
    assert(s.cache_count==64&&s.revision==65);before=s;
    request(&s,1,0,req);assert(ps_dispatch(&s,req,strlen(req),reply)==2);
    assert(strstr(reply,"expired_request_id")&&!memcmp(&s,&before,sizeof(s)));
    s.revision=UINT64_MAX;before=s;request(&s,66,UINT64_MAX,req);
    assert(ps_dispatch(&s,req,strlen(req),reply)==2);
    assert(strstr(reply,"revision_exhausted")&&!memcmp(&s,&before,sizeof(s)));
    PsExperiment retained=s.experiment;
    const char bad[]="{\"schema\":\"particle_sim_experiment_v1\"}";
    assert(ps_json_parse(&parsed,bad,strlen(bad),-1));
    assert(ps_experiment_admit(parsed.root,&retained));assert(ps_experiment_equal(&retained,&s.experiment));ps_json_close(&parsed);
    char nested[64];for(unsigned depth=16;depth<=17;depth++) {
        memset(nested,'[',depth);nested[depth]='0';memset(nested+depth+1,']',depth);
        assert(ps_json_parse(&parsed,nested,2*depth+1,-1)==(depth==16));ps_json_close(&parsed);
    }
    char *nodes=malloc(PS_JSON_NODES*2+8);assert(nodes);
    for(unsigned count=4095;count<=4096;count++) {
        size_t used=0;nodes[used++]='[';
        for(unsigned i=0;i<count;i++){if(i)nodes[used++]=',';nodes[used++]='0';}
        nodes[used++]=']';assert(ps_json_parse(&parsed,nodes,used,-1)==(count==4095));ps_json_close(&parsed);
    }
    free(nodes);
    char members[2048];
    for(unsigned count=64;count<=65;count++) {
        size_t used=0;members[used++]='{';
        for(unsigned i=0;i<count;i++) {
            int n=snprintf(members+used,sizeof(members)-used,"%s\"k%u\":0",i?",":"",i);
            assert(n>0&&(size_t)n<sizeof(members)-used);used+=(size_t)n;
        }
        members[used++]='}';
        assert(ps_json_parse(&parsed,members,used,-1)==(count==64));ps_json_close(&parsed);
    }
    printf("PASS: %zu parser allocation failures + arena failure; state preservation, retry/eviction, revision exhaustion, descriptor output preservation, depth/node/member limits\n",allocations);
    free(saved);free(owned);return 0;
}
