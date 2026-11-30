#include "artifact.h"
#include "particle_sim_engine.h"
#include "core_scene_compile.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define U(v) ((unsigned long long)(v))
const char *ps_engine_id(void){return PS_ENGINE_ID;}
int ps_hex(const char *text,size_t n){return text&&strlen(text)==n&&strspn(text,"0123456789abcdef")==n;}
int ps_digest(const void *data,size_t n,char out[65]){return core_scene_compile_sha256(data,n,out).code==CORE_OK;}
int ps_scenario_id(const PsExperiment *e,char out[65]) {
    char *json=malloc(PS_DESCRIPTOR_BYTES);if(!json)return 0;
    int ok=ps_experiment_json(e,json,PS_DESCRIPTOR_BYTES)&&ps_digest(json,strlen(json),out);free(json);return ok;
}
const char *ps_kind_name(PsArtifactKind kind){return kind==PS_SCENARIO_FILE?"scenario":kind==PS_CHECKPOINT_FILE?"checkpoint":kind==PS_RESULT_FILE?"result":"invalid";}
const char *ps_artifact_encode(PsArtifactKind kind,const PsExperiment *e,const PsClock *c,
    const char *instance,const char *parent_id,unsigned long long revision,unsigned long long highest,
    char **bytes,size_t *length,PsProvenance *out) {
    if(kind<PS_SCENARIO_FILE||kind>PS_RESULT_FILE)return "artifact_kind";
    if(kind!=PS_SCENARIO_FILE&&(c->running||!c->count||
       (kind==PS_RESULT_FILE&&c->completed_steps!=c->total_steps)))return "artifact_state_not_ready";
    unsigned version=e->physical.world.contact.enabled==5?10:e->physical.world.contact.enabled==4?9:e->physical.world.contact.enabled==3?8:e->physical.world.contact.enabled==2?7:e->physical.world.contact.enabled?6:e->physical.world.field.grid.enabled?5:e->physical.world.field.enabled?4:e->physical.world.plane_count?3:e->physical.world.enabled?2:1;size_t capacity=version>=2?8u*1024u*1024u:PS_ENCODE_BYTES;
    char *experiment=malloc(PS_DESCRIPTOR_BYTES),*payload=malloc(capacity);PsProvenance p={0};p.kind=kind;
    if(!experiment||!payload){free(experiment);free(payload);return "artifact_allocation";}
    if(!ps_experiment_json(e,experiment,PS_DESCRIPTOR_BYTES)||!ps_scenario_id(e,p.scenario_id)){free(experiment);free(payload);return "artifact_descriptor";}
    PsWriter w={payload,capacity,0,1};
    ps_write(&w,"{\"schema\":\"particle_sim_%s_v%u\",\"scenario_id\":\"%s\",\"experiment\":%s",ps_kind_name(kind),version,p.scenario_id,experiment);free(experiment);
    if(kind!=PS_SCENARIO_FILE) {
        if(!ps_hex(instance,32))w.ok=0;
        ps_write(&w,",\"source\":{\"instance\":\"%s\",\"revision\":\"%llu\",\"highest_request_id\":\"%llu\",\"parent_artifact_id\":\"%s\"},\"state\":{\"generation\":\"%llu\",\"completed_steps\":\"%llu\",\"ticks\":\"%llu\",\"mode\":\"%s\",\"samples\":[",instance,revision,highest,parent_id,U(c->generation),U(c->completed_steps),U(c->now.ticks),c->completed_steps==c->total_steps?"complete":"paused");
        uint64_t first=c->completed_steps+1-c->count;
        for(unsigned i=0;w.ok&&i<c->count;i++) {
            PsObservation sample;if(!ps_clock_observe(c,c->generation,first+i,&sample)){w.ok=0;break;}
            ps_write(&w,"%s[\"%llu\",\"%llu\"",i?",":"",U(sample.index),U(sample.time.ticks));
            if(version>=2)ps_write(&w,",\"%u\",\"%.17g\"",sample.particle_count,sample.airborne_mass);
            ps_write(&w,"]");
        }
        ps_write(&w,"]");
        if(version>=2){ps_write(&w,",\"physical\":");ps_particles_write(&c->particles,&w);}
        ps_write(&w,"}");
        strcpy(p.source_instance,instance);p.source_revision=revision;p.source_highest_request_id=highest;p.source_generation=c->generation;strcpy(p.parent_artifact_id,parent_id);
    }
    ps_write(&w,"}");char hash[65],prefix[256];
    if(!w.ok||!ps_digest(payload,w.used,hash)){free(payload);return "artifact_encode_limit";}
    int n=snprintf(prefix,sizeof(prefix),"particle_sim_artifact_v%u\nkind %s\nengine %s\npayload %zu\nsha256 %s\n\n",version,ps_kind_name(kind),ps_engine_id(),w.used,hash);
    if(n<=0||(size_t)n>=sizeof(prefix)){free(payload);return "artifact_header";}
    char *all=malloc((size_t)n+w.used+1);if(!all){free(payload);return "artifact_allocation";}
    memcpy(all,prefix,(size_t)n);memcpy(all+n,payload,w.used);all[n+w.used]=0;free(payload);
    strcpy(p.engine,ps_engine_id());(void)ps_digest(all,(size_t)n+w.used,p.artifact_id);
    *bytes=all;*length=(size_t)n+w.used;*out=p;return NULL;
}
