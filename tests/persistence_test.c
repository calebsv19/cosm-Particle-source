#define _POSIX_C_SOURCE 200809L
#include "../src/experiment/persistence.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static void request(const PsSession *s,const char *path,unsigned long long id,char *out) {
    (void)snprintf(out,8192,"{\"schema\":\"particle_sim_command_v1\",\"op\":\"checkpoint_save\",\"args\":{\"path\":\"%s\"},\"instance\":\"%s\",\"expected_revision\":\"%llu\",\"request_id\":\"%llu\"}",path,s->instance,s->revision,id);
}
int main(int argc,char **argv) {
    assert(argc==2);char hash[65];
    assert(ps_digest("",0,hash)&&!strcmp(hash,"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    assert(ps_digest("abc",3,hash)&&!strcmp(hash,"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    PsExperiment e={0};strcpy(e.name,"exact native snapshot");e.domain=9007199254740993ull;e.ticks_per_second=3;e.step_ticks=7;e.total_steps=12;
    PsClock *clock=calloc(1,sizeof(*clock));assert(clock&&!ps_clock_init(&e,7,clock));
    assert(!ps_clock_advance(clock,5,0,clock));
    char *bytes=NULL;size_t length=0;PsProvenance provenance;
    assert(!ps_artifact_encode(PS_CHECKPOINT_FILE,&e,clock,"0123456789abcdef0123456789abcdef","",11,21,&bytes,&length,&provenance));
    PsSnapshot *decoded=calloc(1,sizeof(*decoded)),*before=calloc(1,sizeof(*before));assert(decoded&&before);
    assert(!ps_artifact_decode(bytes,length,decoded,-1));
    assert(ps_experiment_equal(&decoded->experiment,&e)&&decoded->clock.now.ticks==35&&decoded->clock.generation==7);
    for(unsigned i=0;i<=5;i++){PsObservation a,b;assert(ps_clock_observe(clock,7,i,&a)&&ps_clock_observe(&decoded->clock,7,i,&b));assert(!memcmp(&a,&b,sizeof(a)));}
    *before=*decoded;
    const char *payload=strstr(bytes,"\n\n")+2;PsJson parsed;assert(ps_json_parse_file(&parsed,payload,length-(size_t)(payload-bytes),-1));size_t allocations=parsed.allocations;ps_json_close(&parsed);
    for(size_t i=0;i<allocations;i++){assert(ps_artifact_decode(bytes,length,decoded,(long)i));assert(!memcmp(decoded,before,sizeof(*before)));}
    assert(ps_artifact_decode(bytes,length,decoded,-2)&&!memcmp(decoded,before,sizeof(*before)));
    bytes[length-1]^=1;assert(ps_artifact_decode(bytes,length,decoded,-1)&&!memcmp(decoded,before,sizeof(*before)));bytes[length-1]^=1;
    assert(ps_artifact_decode(bytes,length-1,decoded,-1)&&!memcmp(decoded,before,sizeof(*before)));
    free(bytes);bytes=NULL;
    PsSession *s=calloc(1,sizeof(*s)),*saved=calloc(1,sizeof(*saved));assert(s&&saved&&ps_session_init(s));
    s->experiment=e;s->clock=*clock;s->has_experiment=1;*saved=*s;
    char path[PS_PATH_BYTES],req[8192],reply[PS_REPLY_BYTES];
    (void)snprintf(path,sizeof(path),"%s/checkpoint.psa",argv[1]);request(s,path,1,req);
    for(long fault=-3;fault>=-7;fault--){assert(ps_dispatch_fault(s,req,strlen(req),reply,fault)==2);assert(!memcmp(s,saved,sizeof(*s)));assert(access(path,F_OK)!=0);}
    assert(!ps_dispatch_fault(s,req,strlen(req),reply,-8));assert(strstr(reply,"\"directory_synced\":false"));
    assert(!ps_artifact_read(path,NULL,decoded));*saved=*s;
    assert(!ps_dispatch(s,req,strlen(req),reply)&&strstr(reply,"\"duplicate\":true")&&!memcmp(s,saved,sizeof(*s)));
    request(s,path,2,req);assert(ps_dispatch(s,req,strlen(req),reply)==2&&!memcmp(s,saved,sizeof(*s)));
    char *original=NULL;size_t original_size=0;assert(!ps_file_read(path,&original,&original_size));
    assert(ps_digest(original,original_size,hash)&&!strcmp(hash,decoded->provenance.artifact_id));
    assert(!unlink(path));
    free(original);
    char *nodes=malloc(65540);assert(nodes);
    for(unsigned count=32767;count<=32768;count++) {
        size_t used=0;nodes[used++]='[';
        for(unsigned i=0;i<count;i++){if(i)nodes[used++]=',';nodes[used++]='0';}
        nodes[used++]=']';assert(ps_json_parse_file(&parsed,nodes,used,-1)==(count==32767));ps_json_close(&parsed);
    }
    free(nodes);free(clock);free(decoded);free(before);free(s);free(saved);
    printf("PASS: SHA vectors, exact native snapshot, %zu file-parser failures, staged/allocation/write/sync/publication refusals, post-publication sync receipt, idempotence and occupied file preservation\n",allocations);
    return 0;
}
