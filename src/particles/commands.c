#include "../runtime/command.h"
#include <stdio.h>
#include <string.h>
const char *ps_particle_read_command(const PsSession *s,const char *op,const cJSON *args,char *extra,size_t size) {
    if(!s->has_experiment)return "no_experiment";
    if(!s->clock.world.enabled)return "physical_profile_required";
    char value[2048];const char *key;
    if(!strcmp(op,"ledger")) {
        if(!ps_json_keys(args,NULL,0))return "argument_keys";
        if(!ps_ledger_json(&s->clock.particles,value,sizeof(value)))return "response_limit";
        key="ledger";
    } else {
        const char *const keys[]={"id","entry"};unsigned long long id,entry=0;int latest=1;
        const cJSON *e=cJSON_GetObjectItemCaseSensitive(args,"entry");
        if(!ps_json_keys(args,keys,(!strcmp(op,"trajectory_read")&&e)?2:1)||
           !ps_json_u64(cJSON_GetObjectItemCaseSensitive(args,"id"),&id)||!id)return "particle_arguments";
        if(!strcmp(op,"particle_read")) {
            const PsParticle *p=ps_particle_find(&s->clock.particles,id);if(!p)return "particle_unavailable";
            if(!ps_particle_json(p,value,sizeof(value)))return "response_limit";
            key="particle";
        } else {
            if(e){if(!ps_json_u64(e,&entry))return "trajectory_arguments";latest=0;}
            if(!ps_trajectory_json(&s->clock.particles,id,entry,latest,value,sizeof(value)))return "trajectory_unavailable";
            key="trajectory";
        }
    }
    int n=snprintf(extra,size,"\"generation\":\"%llu\",\"%s\":%s",(unsigned long long)s->clock.generation,key,value);
    return n<0||(size_t)n>=size?"response_limit":NULL;
}
