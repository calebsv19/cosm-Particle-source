#include "artifact.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int integer(const char *text,unsigned long long *out){cJSON j={0};j.type=cJSON_String;j.valuestring=(char *)text;return ps_json_u64(&j,out);}
int main(int argc,char **argv) {
    if(argc<2||argc>5){fputs("Usage: particle_sim_result_reader ABS_PATH [SAMPLE | --ledger | --particle ID | --trajectory ID [ENTRY]]\n",stderr);return 2;}
    PsSnapshot *s=calloc(1,sizeof(*s));if(!s)return 3;
    const char *error=ps_artifact_read(argv[1],NULL,s);char extra[2300]={0};
    if(!error&&s->provenance.kind!=PS_RESULT_FILE)error="result_required";
    unsigned long long sample=s->clock.completed_steps;
    int physical=argc>=3&&argv[2][0]=='-';
    if(!error&&physical) {
        if(!s->clock.world.enabled)error="physical_profile_required";
        char value[2048];const char *key=NULL;unsigned long long id=0,entry=0;
        if(!error&&argc==3&&!strcmp(argv[2],"--ledger")){key="ledger";if(!ps_ledger_json(&s->clock.particles,value,sizeof(value)))error="response_limit";}
        else if(!error&&argc==4&&!strcmp(argv[2],"--particle")&&integer(argv[3],&id)) {
            const PsParticle *p=ps_particle_find(&s->clock.particles,id);key="particle";
            if(!p)error="particle_unavailable";else if(!ps_particle_json(p,value,sizeof(value)))error="response_limit";
        } else if(!error&&(argc==4||argc==5)&&!strcmp(argv[2],"--trajectory")&&integer(argv[3],&id)&&(argc==4||integer(argv[4],&entry))) {
            key="trajectory";if(!ps_trajectory_json(&s->clock.particles,id,entry,argc==4,value,sizeof(value)))error="trajectory_unavailable";
        } else if(!error)error="reader_arguments";
        if(!error)(void)snprintf(extra,sizeof(extra),",\"%s\":%s",key,value);
    } else if(!error) {
        if(argc>3)error="reader_arguments";
        else if(argc==3&&!integer(argv[2],&sample))error="sample_range";
    }
    PsObservation copied;char clock[1024],observation[512];
    if(!error&&!ps_clock_observe(&s->clock,s->clock.generation,sample,&copied))error="observation_unavailable";
    if(!error&&(!ps_clock_json(&s->clock,clock,sizeof(clock))||!ps_observation_json(&copied,observation,sizeof(observation))))error="response_limit";
    int status;
    if(error)status=printf("{\"ok\":false,\"error\":\"%s\"}\n",error)<0?3:2;
    else status=printf("{\"ok\":true,\"artifact_id\":\"%s\",\"engine_id\":\"%s\",\"scenario_id\":\"%s\",\"source_instance\":\"%s\",\"source_generation\":\"%llu\",\"parent_artifact_id\":\"%s\",\"clock\":%s,\"observation\":%s%s}\n",s->provenance.artifact_id,s->provenance.engine,s->provenance.scenario_id,s->provenance.source_instance,s->provenance.source_generation,s->provenance.parent_artifact_id,clock,observation,extra)<0?3:0;
    free(s);return fflush(stdout)==EOF?3:status;
}
