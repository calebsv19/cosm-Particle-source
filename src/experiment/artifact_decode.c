#include "artifact.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const cJSON *get(const cJSON *j,const char *key){return cJSON_GetObjectItemCaseSensitive(j,key);}
static int text(const cJSON *j,const char *s){return cJSON_IsString(j)&&!strcmp(j->valuestring,s);}
static const char *state(const cJSON *j,PsSnapshot *s) {
    const char *const keys[]={"generation","completed_steps","ticks","mode","samples","physical"};
    int physical=s->experiment.physical.world.enabled;
    unsigned long long generation,completed,ticks;
    if(!ps_json_keys(j,keys,physical?6:5)||!ps_json_u64(get(j,"generation"),&generation)||!generation||
       !ps_json_u64(get(j,"completed_steps"),&completed)||completed>s->experiment.total_steps||
       !ps_json_u64(get(j,"ticks"),&ticks)||ticks!=completed*s->experiment.step_ticks)return "artifact_state";
    if(s->experiment.physical.world.field.enabled&&(ticks>s->experiment.physical.world.field.until||
       (completed&&s->experiment.physical.world.field.policy==1)))return "artifact_field_time";
    int complete=completed==s->experiment.total_steps;
    if(!text(get(j,"mode"),complete?"complete":"paused")||
       (s->provenance.kind==PS_RESULT_FILE&&!complete))return "artifact_mode";
    const cJSON *samples=get(j,"samples");unsigned count=(unsigned)(completed+1>PS_OBSERVATIONS?PS_OBSERVATIONS:completed+1);
    if(!cJSON_IsArray(samples)||cJSON_GetArraySize(samples)!=(int)count)return "artifact_history_count";
    PsClock *c=&s->clock;memset(c,0,sizeof(*c));
    if(core_sim_timebase_make(s->experiment.domain,s->experiment.ticks_per_second,&c->now.timebase)!=CORE_SIM_TIME_OK||
       core_sim_duration_make(c->now.timebase,s->experiment.step_ticks,&c->step)!=CORE_SIM_TIME_OK)return "artifact_timebase";
    c->generation=generation;c->total_steps=s->experiment.total_steps;c->completed_steps=completed;c->now.ticks=ticks;c->count=count;
    uint64_t first=completed+1-count;unsigned i=0;
    for(const cJSON *row=samples->child;row;row=row->next,i++) {
        unsigned long long index,time;
        if(!cJSON_IsArray(row)||cJSON_GetArraySize(row)!=(physical?4:2)||!ps_json_u64(row->child,&index)||
           !ps_json_u64(row->child->next,&time)||index!=first+i||time!=index*s->experiment.step_ticks)return "artifact_history_values";
        unsigned long long particle_count=0;double mass=0;
        if(physical&&(!ps_json_u64(row->child->next->next,&particle_count)||particle_count>PS_PARTICLE_CAP||
           !ps_scalar(row->child->next->next->next,&mass,1e24)||mass<0))return "artifact_history_values";
        c->records[i]=(PsObservation){generation,index,{c->now.timebase,time},(unsigned)particle_count,mass};
    }
    if(physical) {
        const char *error=ps_particles_decode(get(j,"physical"),&s->experiment.physical,completed,&c->particles);if(error)return error;
        c->world=s->experiment.physical.world;
        if(c->records[count-1].particle_count!=c->particles.count||c->records[count-1].airborne_mass!=ps_airborne_mass(&c->particles))return "artifact_history_values";
    }
    s->provenance.source_generation=generation;return NULL;
}
const char *ps_artifact_decode(const char *bytes,size_t length,PsSnapshot *out,long parse_fault) {
    if(!bytes||!length||length>PS_FILE_BYTES||memchr(bytes,0,length))return "artifact_bytes";
    const char *separator=NULL;
    for(size_t i=0;i+1<length&&i<254;i++)if(bytes[i]=='\n'&&bytes[i+1]=='\n'){separator=bytes+i;break;}
    if(!separator)return "artifact_header";
    size_t head=(size_t)(separator-bytes)+2;char prefix[256];memcpy(prefix,bytes,head);prefix[head]=0;
    unsigned version=0;char kind[16],engine[65],hash[65];unsigned long long payload_length;int consumed=0;
    if(sscanf(prefix,"particle_sim_artifact_v%u\nkind %15s\nengine %64s\npayload %llu\nsha256 %64s\n\n%n",&version,kind,engine,&payload_length,hash,&consumed)!=5||
       (version!=1&&version!=2&&version!=3&&version!=4&&version!=5&&version!=6&&version!=7&&version!=8&&version!=9&&version!=10)||
       consumed!=(int)head||!ps_hex(engine,64)||!ps_hex(hash,64)||payload_length!=length-head)return "artifact_header";
    char canonical[256];int n=snprintf(canonical,sizeof(canonical),"particle_sim_artifact_v%u\nkind %s\nengine %s\npayload %llu\nsha256 %s\n\n",version,kind,engine,payload_length,hash);
    if(n!=(int)head||memcmp(canonical,prefix,head))return "artifact_header";
    char actual[65];if(!ps_digest(bytes+head,length-head,actual)||strcmp(actual,hash))return "artifact_checksum";
    PsArtifactKind type=!strcmp(kind,"scenario")?PS_SCENARIO_FILE:!strcmp(kind,"checkpoint")?PS_CHECKPOINT_FILE:!strcmp(kind,"result")?PS_RESULT_FILE:0;
    if(!type)return "artifact_kind";
    PsSnapshot *s=calloc(1,sizeof(*s));if(!s)return "artifact_allocation";
    s->provenance.kind=type;strcpy(s->provenance.engine,engine);(void)ps_digest(bytes,length,s->provenance.artifact_id);
    PsJson parsed;int valid=version>=2?ps_json_parse_physical(&parsed,bytes+head,length-head,parse_fault):ps_json_parse_file(&parsed,bytes+head,length-head,parse_fault);
    const char *error=valid?NULL:parsed.error;
    const char *const scenario_keys[]={"schema","scenario_id","experiment"};
    const char *const snapshot_keys[]={"schema","scenario_id","experiment","source","state"};
    const cJSON *j=parsed.root;char schema[64];(void)snprintf(schema,sizeof(schema),"particle_sim_%s_v%u",kind,version);
    if(!error&&(!ps_json_keys(j,type==PS_SCENARIO_FILE?scenario_keys:snapshot_keys,type==PS_SCENARIO_FILE?3:5)||!text(get(j,"schema"),schema)))error="artifact_schema";
    if(!error)error=ps_experiment_admit(get(j,"experiment"),&s->experiment);
    if(!error){const PsWorld *w=&s->experiment.physical.world;unsigned expected=w->contact.enabled==5?10:w->contact.enabled==4?9:w->contact.enabled==3?8:w->contact.enabled==2?7:w->contact.enabled?6:w->field.grid.enabled?5:w->field.enabled?4:w->plane_count?3:w->enabled?2:1;if(version!=expected)error="artifact_profile_version";}
    if(!error) {
        if(!ps_scenario_id(&s->experiment,s->provenance.scenario_id))error="artifact_descriptor";
        if(!text(get(j,"scenario_id"),s->provenance.scenario_id))error="artifact_scenario_identity";
    }
    if(!error&&type!=PS_SCENARIO_FILE) {
        const cJSON *source=get(j,"source"),*instance=get(source,"instance"),*parent=get(source,"parent_artifact_id");
        const char *const keys[]={"instance","revision","highest_request_id","parent_artifact_id"};
        if(!ps_json_keys(source,keys,4)||!cJSON_IsString(instance)||!ps_hex(instance->valuestring,32)||!cJSON_IsString(parent)||
           (parent->valuestring[0]&&!ps_hex(parent->valuestring,64))||
           !ps_json_u64(get(source,"revision"),&s->provenance.source_revision)||
           !ps_json_u64(get(source,"highest_request_id"),&s->provenance.source_highest_request_id))error="artifact_provenance";
        else {strcpy(s->provenance.parent_artifact_id,parent->valuestring);strcpy(s->provenance.source_instance,instance->valuestring);error=state(get(j,"state"),s);}
    }
    if(!error)*out=*s;
    ps_json_close(&parsed);free(s);return error;
}
const char *ps_artifact_read(const char *path,const char *expected_id,PsSnapshot *out) {
    char *bytes=NULL;size_t length=0;const char *error=ps_file_read(path,&bytes,&length);
    if(error)return error;
    char actual[65];(void)ps_digest(bytes,length,actual);
    if(expected_id&&strcmp(expected_id,actual))error="artifact_id_mismatch";
    if(!error)error=ps_artifact_decode(bytes,length,out,-1);
    free(bytes);return error;
}
