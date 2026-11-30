#include "../src/runtime/command.h"
#include "../src/field/field.h"
#include "../src/field/grid.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void request(const PsSession *s,const char *op,const char *args,char *out) {
    (void)snprintf(out,131072,"{\"schema\":\"particle_sim_command_v1\",\"op\":\"%s\",\"args\":%s,\"instance\":\"%s\",\"expected_revision\":\"%llu\",\"request_id\":\"%llu\"}",op,args,s->instance,s->revision,s->highest_request_id+1);
}
static void field(PsWorld *w,uint64_t rate,uint64_t until){
    PsField *f=&w->field;memset(f,0,sizeof(*f));f->enabled=1;f->policy=2;f->count=1;f->domain=1;f->rate=rate;f->step=1;f->until=until;f->viscosity=.001;f->density=1e-9;
    for(unsigned k=0;k<3;k++){f->rotation[k][k]=1;f->support.min[k]=-100;f->support.max[k]=100;}
    PsGrid *g=&f->grid;g->enabled=1;g->steady=1;g->count=1;g->cells=512;g->domain=1;g->rate=rate;
    for(unsigned k=0;k<3;k++){f->origin[k]=-100;f->support.min[k]=0;f->support.max[k]=200;g->n[k]=8;g->length[k]=200;}
    memset(g->source_id,'1',64);memset(g->build_id,'2',64);memset(g->run_id,'3',64);
    assert(ps_grid_hash(g,0,g->hash[0])&&ps_field_identity(f));
}
int main(int argc,char **argv) {
    assert(argc==1||argc==2);
    PsExperiment *e=calloc(1,sizeof(*e));PsSession *s=calloc(1,sizeof(*s)),*before=calloc(1,sizeof(*before));
    PsClock *a=calloc(1,sizeof(*a)),*out=malloc(sizeof(*out)),*canary=malloc(sizeof(*canary));PsSnapshot *snapshot=calloc(1,sizeof(*snapshot));
    assert(e&&s&&before&&a&&out&&canary&&snapshot&&ps_session_init(s));
    strcpy(e->name,"boundary native");e->domain=1;e->ticks_per_second=1;e->step_ticks=1;e->total_steps=1;
    PsWorld *w=&e->physical.world;w->enabled=1;w->plane_count=2;
    for(unsigned k=0;k<3;k++){w->min[k]=-100;w->max[k]=100;}
    w->planes[0]=(PsPlane){.id=1,.normal={1,0,0},.restitution=1};
    w->planes[1]=(PsPlane){.id=2,.normal={-1,0,0},.offset=-1,.restitution=1};
    e->physical.count=2;e->physical.tracked_count=2;e->physical.tracked[0]=1;e->physical.tracked[1]=2;
    for(unsigned i=0;i<2;i++)e->physical.initial[i]=(PsParticle){.id=i+1,.material=1,.mass=2,.radius=.1,.x={.5,0,0},.v={i?7.2:1,0,0}};
    field(w,1,1);assert(ps_boundary_feasible(w));assert(!ps_clock_init(e,1,a));memset(out,0xa5,sizeof(*out));*canary=*out;
    assert(!strcmp(ps_clock_advance(a,1,0,out),"impact_budget"));assert(!memcmp(out,canary,sizeof(*out)));
    /* Public late refusal includes earlier particle changes, collision ledger and trajectories. */
    char *descriptor=malloc(PS_DESCRIPTOR_BYTES);assert(descriptor&&ps_experiment_json(e,descriptor,PS_DESCRIPTOR_BYTES));
    char args[65536],req[131072],reply[PS_REPLY_BYTES];snprintf(args,sizeof(args),"{\"experiment\":%s}",descriptor);request(s,"replace",args,req);
    PsJson parsed;assert(ps_json_parse(&parsed,req,strlen(req),-1));size_t allocations=parsed.allocations;ps_json_close(&parsed);*before=*s;
    for(size_t i=0;i<allocations;i++){assert(ps_dispatch_fault(s,req,strlen(req),reply,(long)i)==2);assert(!memcmp(s,before,sizeof(*s)));}
    assert(!ps_dispatch(s,req,strlen(req),reply));*before=*s;request(s,"step","{\"steps\":\"1\"}",req);
    assert(ps_dispatch(s,req,strlen(req),reply)==2&&strstr(reply,"impact_budget"));assert(!memcmp(s,before,sizeof(*s)));
    e->physical.count=1;e->physical.tracked_count=1;assert(ps_experiment_json(e,descriptor,PS_DESCRIPTOR_BYTES));
    snprintf(args,sizeof(args),"{\"experiment\":%s}",descriptor);request(s,"replace",args,req);assert(!ps_dispatch(s,req,strlen(req),reply));*before=*s;
    request(s,"step","{\"steps\":\"1\"}",req);
    assert(ps_dispatch_fault(s,req,strlen(req),reply,-3)==2);assert(!memcmp(s,before,sizeof(*s)));
    assert(ps_dispatch_fault(s,req,strlen(req),reply,-9)==2);assert(!memcmp(s,before,sizeof(*s)));
    assert(!ps_dispatch(s,req,strlen(req),reply));assert(s->clock.particles.impacts==1);
    /* Six planes,4096 deposited spheres,64 wrapped trajectories and full clock ring. */
    memset(&e->physical,0,sizeof(e->physical));w=&e->physical.world;w->enabled=1;w->plane_count=6;w->gravity[2]=-2;
    for(unsigned k=0;k<3;k++){w->min[k]=-20;w->max[k]=20;}
    for(unsigned i=0;i<6;i++) {PsPlane *q=&w->planes[i];q->id=i+1;q->normal[i/2]=(i%2)?-1:1;q->offset=-10;q->restitution=1;}
    w->planes[4].offset=-.1;strcpy(w->planes[4].collector,"floor");w->planes[4].capture_speed=3;
    e->physical.count=4096;e->physical.tracked_count=64;
    for(unsigned i=0;i<4096;i++)e->physical.initial[i]=(PsParticle){.id=i+1,.material=1,.mass=1,.radius=.1};
    for(unsigned i=0;i<64;i++)e->physical.tracked[i]=i+1;
    e->ticks_per_second=1000;e->total_steps=5000;field(w,1000,5000);assert(ps_boundary_feasible(w)&&!ps_clock_init(e,2,a));
    for(unsigned i=0;i<5;i++)assert(!ps_clock_advance(a,1000,0,a));
    assert(ps_deposited_count(&a->particles)==4096&&ps_deposited_mass(&a->particles)==4096&&ps_airborne_mass(&a->particles)==0&&a->particles.impacts==4096);
    char *bytes=NULL;size_t length;PsProvenance identity;
    assert(!ps_artifact_encode(PS_RESULT_FILE,e,a,"0123456789abcdef0123456789abcdef","",1,1,&bytes,&length,&identity));
    assert(!ps_artifact_decode(bytes,length,snapshot,-1));
    char *left=malloc(8u*1024u*1024u),*right=malloc(8u*1024u*1024u);assert(left&&right);
    PsWriter x={left,8u*1024u*1024u,0,1},y={right,8u*1024u*1024u,0,1};ps_particles_write(&a->particles,&x);ps_particles_write(&snapshot->clock.particles,&y);
    assert(x.ok&&y.ok&&!strcmp(left,right));assert(ps_artifact_decode(bytes,length,snapshot,-2));
    if(argc==2){PsPublication receipt;assert(!ps_file_write_new(argv[1],bytes,length,&receipt,0));}
    size_t bound=16u*1024u*1024u+8u*1024u*1024u+4u*1024u*1024u+4*sizeof(PsSnapshot)+2*PS_DESCRIPTOR_BYTES+sizeof(PsSession)+2*sizeof(PsMutation);assert(bound<64u*1024u*1024u);
    printf("PASS: %zu synthetic grid replace-parser allocation refusals; late impact/staged/candidate rollback;6 planes/4096 deposits/64 tracks/256 retention; lossless maximum v5 result; session=%zu clock=%zu conservative_owned_bound=%zu bytes artifact=%zu bytes\n",allocations,sizeof(*s),sizeof(*a),bound,length);
    free(bytes);free(left);free(right);free(descriptor);free(e);free(s);free(before);free(a);free(out);free(canary);free(snapshot);return 0;
}
