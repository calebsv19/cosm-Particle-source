#include "command.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
const char *ps_control_command(PsSession *s,const PsMutation *m,unsigned long long id,
    unsigned long long revision,char *extra,size_t size,long fault) {
    PsOperation op=m->operation;
    if(s->replay&&op!=PS_REPLACE)return "frozen_result";
    if(op!=PS_REPLACE&&!s->has_experiment)return "no_experiment";
    if((op==PS_PARTICLE_CREATE||op==PS_PARTICLE_REMOVE)&&!s->clock.world.enabled)return "physical_profile_required";
    if((op==PS_REPLACE||op==PS_RESET||op==PS_PARTICLE_CREATE||op==PS_PARTICLE_REMOVE)&&s->has_experiment&&s->clock.running)return "pause_required";
    if((op==PS_REPLACE||op==PS_RESET)&&s->clock.generation==UINT64_MAX)return "generation_exhausted";
    if(s->clock.world.contact.enabled&&(op==PS_PARTICLE_CREATE||op==PS_PARTICLE_REMOVE))return "contact_authored_population";
    if(fault==-9)return "candidate_allocation";
    PsClock *next=malloc(sizeof(*next));if(!next)return "candidate_allocation";
    const char *error=NULL;
    if(op==PS_REPLACE)error=ps_clock_init(&m->experiment,s->clock.generation+1,next);
    else if(op==PS_RESET)error=ps_clock_init(&s->experiment,s->clock.generation+1,next);
    else if(op==PS_RUN||op==PS_STEP)error=ps_clock_advance(&s->clock,m->steps,op==PS_RUN,next);
    else {
        *next=s->clock;
        if(op==PS_PARTICLE_CREATE)error=ps_particles_create(&next->particles,&next->world,m->particle,m->track,next->completed_steps);
        else if(op==PS_PARTICLE_REMOVE)error=ps_particles_remove(&next->particles,m->particle_id,next->completed_steps);
        else next->running=0;
        if(!error&&next->world.enabled) {
            unsigned slot=(next->first_slot+next->count-1)%PS_OBSERVATIONS;
            next->records[slot].particle_count=next->particles.count;next->records[slot].airborne_mass=ps_airborne_mass(&next->particles);
        }
    }
    char clock[1024];
    if(!error&&!ps_clock_json(next,clock,sizeof(clock)))error="response_limit";
    if(!error) {
        int n=snprintf(extra,size,"\"duplicate\":false,\"accepted_revision\":\"%llu\",\"clock\":%s,\"particle_id\":\"%llu\"",s->revision+1,clock,(unsigned long long)(op==PS_PARTICLE_CREATE?next->particles.highest_id:0));
        if(n<0||(size_t)n>=size)error="response_limit";
    }
    if(!error&&fault==-3)error="staged_candidate_refused";
    if(!error) {
        if(op==PS_REPLACE){s->experiment=m->experiment;s->has_experiment=1;s->replay=0;memset(&s->origin,0,sizeof(s->origin));}
        if(op==PS_RESET)memset(&s->origin,0,sizeof(s->origin));
        s->clock=*next;ps_command_record(s,m,id,revision,"");
    }
    free(next);return error;
}
