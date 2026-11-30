#include "../src/runtime/command.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const char physical[]="{\"schema\":\"particle_sim_experiment_v1\",\"profile\":\"independent_gravity_v1\",\"name\":\"physical test\",\"coordinate_system\":\"right_handed_z_up_meters\",\"timebase\":{\"domain\":\"1\",\"ticks_per_second\":\"100\"},\"step_ticks\":\"1\",\"total_steps\":\"100\",\"gravity\":[\"0\",\"0\",\"-9.81\"],\"escape_box\":{\"min\":[\"-100\",\"-100\",\"-100\"],\"max\":[\"100\",\"100\",\"100\"]},\"tracked_ids\":[\"1\"],\"particles\":[{\"id\":\"1\",\"mass\":\"0.1\",\"radius\":\"0.01\",\"material\":\"1\",\"position\":[\"0\",\"0\",\"10\"],\"velocity\":[\"1\",\"2\",\"3\"]}]}";
static void request(const PsSession *s,const char *op,const char *args,char *out) {
    (void)snprintf(out,4096,"{\"schema\":\"particle_sim_command_v1\",\"op\":\"%s\",\"args\":%s,\"instance\":\"%s\",\"expected_revision\":\"%llu\",\"request_id\":\"%llu\"}",op,args,s->instance,s->revision,s->highest_request_id+1);
}
int main(int argc,char **argv) {
    assert(argc==1||argc==2);
    PsExperiment *e=calloc(1,sizeof(*e));PsClock *a=calloc(1,sizeof(*a)),*b=calloc(1,sizeof(*b));
    PsSession *s=calloc(1,sizeof(*s)),*before=calloc(1,sizeof(*before));PsSnapshot *decoded=calloc(1,sizeof(*decoded));
    assert(e&&a&&b&&s&&before&&decoded&&ps_session_init(s));
    PsJson parsed;assert(ps_json_parse(&parsed,physical,strlen(physical),-1));assert(!ps_experiment_admit(parsed.root,e));ps_json_close(&parsed);
    assert(!ps_clock_init(e,1,a));assert(!ps_clock_advance(a,100,0,b));
    const PsParticle *p=ps_particle_find(&b->particles,1);assert(p&&fabs(p->x[2]-8.095)<1e-9&&fabs(p->v[2]+6.81)<1e-9);
    assert(!ps_clock_init(e,1,a));for(unsigned i=0;i<100;i++){assert(!ps_clock_advance(a,1,0,a));}
    assert(!memcmp(&a->particles.live[0],&b->particles.live[0],sizeof(PsParticle)));
    char args[2048],req[4096],reply[PS_REPLY_BYTES];snprintf(args,sizeof(args),"{\"experiment\":%s}",physical);request(s,"replace",args,req);
    *before=*s;
    assert(ps_json_parse(&parsed,req,strlen(req),-1));size_t replace_allocations=parsed.allocations;ps_json_close(&parsed);
    for(size_t i=0;i<replace_allocations;i++){assert(ps_dispatch_fault(s,req,strlen(req),reply,(long)i)==2);assert(!memcmp(s,before,sizeof(*s)));}
    assert(!ps_dispatch(s,req,strlen(req),reply));*before=*s;request(s,"step","{\"steps\":\"100\"}",req);
    assert(ps_json_parse(&parsed,req,strlen(req),-1));size_t allocations=parsed.allocations;ps_json_close(&parsed);
    for(size_t i=0;i<allocations;i++){assert(ps_dispatch_fault(s,req,strlen(req),reply,(long)i)==2);assert(!memcmp(s,before,sizeof(*s)));}
    for(long f=-9;f<=-3;f+=6){assert(ps_dispatch_fault(s,req,strlen(req),reply,f)==2);assert(!memcmp(s,before,sizeof(*s)));}
    assert(!ps_dispatch(s,req,strlen(req),reply));assert(s->clock.completed_steps==100);
    /* A later particle fails after a previous model step and earlier particle changed. */
    e->physical.world.gravity[2]=0;e->physical.world.min[0]=-1e12;e->physical.world.max[0]=1e12;
    e->ticks_per_second=1;e->step_ticks=1;e->physical.count=2;e->physical.initial[1]=e->physical.initial[0];
    e->physical.initial[1].id=2;e->physical.initial[1].v[0]=6e11;
    assert(!ps_clock_init(e,1,a));memset(b,0xa5,sizeof(*b));PsClock *canary=malloc(sizeof(*b));assert(canary);*canary=*b;
    assert(!strcmp(ps_clock_advance(a,2,0,b),"particle_state_range"));assert(!memcmp(b,canary,sizeof(*b)));free(canary);
    /* Saturate live/track limits, compaction and non-recycling without wire overhead. */
    memset(&e->physical,0,sizeof(e->physical));e->physical.world.enabled=1;
    for(unsigned k=0;k<3;k++){e->physical.world.min[k]=-100;e->physical.world.max[k]=100;}
    e->physical.count=PS_PARTICLE_CAP;e->physical.tracked_count=PS_TRACK_CAP;
    for(unsigned i=0;i<PS_PARTICLE_CAP;i++){PsParticle *q=&e->physical.initial[i];q->id=i+1;q->mass=1;q->radius=0.1;q->material=1;}
    for(unsigned i=0;i<PS_TRACK_CAP;i++)e->physical.tracked[i]=i+1;
    e->ticks_per_second=1000;e->total_steps=6000;assert(!ps_clock_init(e,3,a));
    assert(!strcmp(ps_particles_create(&a->particles,&a->world,e->physical.initial[0],0,0),"particle_capacity"));
    assert(!ps_particles_remove(&a->particles,2000,0));
    assert(!strcmp(ps_particles_create(&a->particles,&a->world,e->physical.initial[0],1,0),"track_capacity"));
    assert(!ps_particles_create(&a->particles,&a->world,e->physical.initial[0],0,0));assert(a->particles.highest_id==4097);
    a->particles.highest_id=UINT64_MAX;assert(!ps_particles_remove(&a->particles,4097,0));
    assert(!strcmp(ps_particles_create(&a->particles,&a->world,e->physical.initial[0],0,0),"particle_id_exhausted"));
    assert(!ps_clock_init(e,3,a));
    for(unsigned i=0;i<5;i++)assert(!ps_clock_advance(a,1000,0,a));
    char trace[1024];assert(!ps_trajectory_json(&a->particles,1,0,0,trace,sizeof(trace)));assert(ps_trajectory_json(&a->particles,1,5000,0,trace,sizeof(trace)));
    char *bytes=NULL;size_t length=0;PsProvenance artifact;
    assert(!ps_artifact_encode(PS_CHECKPOINT_FILE,e,a,"0123456789abcdef0123456789abcdef","",3,3,&bytes,&length,&artifact));
    assert(length<8u*1024u*1024u&&!ps_artifact_decode(bytes,length,decoded,-1));
    assert(decoded->clock.particles.count==4096&&decoded->clock.particles.track_count==64);
    char *left=malloc(8u*1024u*1024u),*right=malloc(8u*1024u*1024u);assert(left&&right);
    PsWriter l={left,8u*1024u*1024u,0,1},r={right,8u*1024u*1024u,0,1};
    ps_particles_write(&a->particles,&l);ps_particles_write(&decoded->clock.particles,&r);assert(l.ok&&r.ok&&!strcmp(left,right));
    assert(ps_artifact_decode(bytes,length,decoded,-2));
    if(argc==2){PsPublication publication;assert(!ps_file_write_new(argv[1],bytes,length,&publication,0));}
    /* Particle capacity admission and physical parser's distinct node ceiling. */
    assert(ps_experiment_json(e,left,8u*1024u*1024u));size_t textlen=strlen(left);
    snprintf(left+textlen-2,8u*1024u*1024u-textlen+2,",\"4097;1;1;0.1;0;0;0;0;0;0\"]}");
    assert(ps_json_parse_physical(&parsed,left,strlen(left),-1));
    assert(!strcmp(ps_experiment_admit(parsed.root,&decoded->experiment),"particle_capacity"));ps_json_close(&parsed);
    for(unsigned nodes=65535;nodes<=65536;nodes++) {
        size_t used=0;left[used++]='[';for(unsigned i=0;i<nodes;i++){if(i)left[used++]=',';left[used++]='0';}left[used++]=']';
        assert(ps_json_parse_physical(&parsed,left,used,-1)==(nodes==65535));ps_json_close(&parsed);
    }
    free(left);free(right);free(bytes);
    /* Maximum simultaneous owned route: file16M+arena8M+request4M+four snapshots+two descriptors+request staging. */
    size_t bound=16u*1024u*1024u+8u*1024u*1024u+4u*1024u*1024u+4*sizeof(PsSnapshot)+2*PS_DESCRIPTOR_BYTES+sizeof(PsSession)+2*sizeof(PsMutation);
    assert(bound<64u*1024u*1024u);
    printf("PASS: physical analytical/grouping, %zu replace-parser + %zu step-parser failures+candidate/staged rollback, late failure output preservation,4096 particles/64 tracks/256 retention, ID exhaustion/non-recycling, exact maximum snapshot; session=%zu clock=%zu snapshot=%zu conservative_owned_bound=%zu bytes artifact=%zu bytes\n",replace_allocations,allocations,sizeof(PsSession),sizeof(PsClock),sizeof(PsSnapshot),bound,length);
    free(e);free(a);free(b);free(s);free(before);free(decoded);return 0;
}
