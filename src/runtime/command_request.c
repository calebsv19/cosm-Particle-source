#include "command_request.h"
#include "clock.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "core_scene_compile.h"
PsOperation ps_operation(const cJSON *j) {
    if(!cJSON_IsString(j))return 0;
    const char *const names[]={"replace","run","step","pause","reset","scenario_save","scenario_open","checkpoint_save","checkpoint_open","result_export","result_open","particle_create","particle_remove"};
    for(unsigned i=0;i<13;i++)if(!strcmp(j->valuestring,names[i]))return (PsOperation)(i+1);
    return 0;
}
const char *ps_mutation_parse(PsOperation op,const cJSON *args,PsMutation *out) {
    PsMutation m={0};m.operation=op;
    const char *const expkeys[]={"experiment"},*const stepkeys[]={"steps"};
    if(op==PS_REPLACE) {
        if(!ps_json_keys(args,expkeys,1))return "argument_keys";
        const char *error=ps_experiment_admit(cJSON_GetObjectItemCaseSensitive(args,"experiment"),&m.experiment);
        if(error)return error;
    } else if(op==PS_RUN||op==PS_STEP) {
        if(!ps_json_keys(args,stepkeys,1))return "argument_keys";
        if(!ps_json_u64(cJSON_GetObjectItemCaseSensitive(args,"steps"),&m.steps)||!m.steps||m.steps>PS_STEPS_PER_COMMAND)return "step_count_range";
    } else if(op==PS_PARTICLE_CREATE) {
        const char *const keys[]={"particle","track"};
        if(!ps_json_keys(args,keys,2)||!cJSON_IsBool(cJSON_GetObjectItemCaseSensitive(args,"track")))return "argument_keys";
        const char *error=ps_particle_admit(cJSON_GetObjectItemCaseSensitive(args,"particle"),0,&m.particle);if(error)return error;
        m.track=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(args,"track"));
    } else if(op==PS_PARTICLE_REMOVE) {
        const char *const keys[]={"id"};unsigned long long id;
        if(!ps_json_keys(args,keys,1)||!ps_json_u64(cJSON_GetObjectItemCaseSensitive(args,"id"),&id)||!id)return "particle_id";
        m.particle_id=id;
    } else if(op>=PS_SCENARIO_SAVE&&op<=PS_RESULT_OPEN) {
        int opening=op==PS_SCENARIO_OPEN||op==PS_CHECKPOINT_OPEN||op==PS_RESULT_OPEN;
        const char *const filekeys[]={"path","artifact_id"};
        if(!ps_json_keys(args,filekeys,opening?2:1))return "argument_keys";
        const cJSON *path=cJSON_GetObjectItemCaseSensitive(args,"path");
        if(!cJSON_IsString(path)||!ps_path_valid(path->valuestring))return "path_refused";
        strcpy(m.path,path->valuestring);
        if(opening) {
            const cJSON *id=cJSON_GetObjectItemCaseSensitive(args,"artifact_id");
            if(!cJSON_IsString(id)||strlen(id->valuestring)!=64||strspn(id->valuestring,"0123456789abcdef")!=64)return "artifact_id_required";
            strcpy(m.artifact_id,id->valuestring);
        }
    } else if(!ps_json_keys(args,NULL,0))return "argument_keys";
    char *canonical=malloc(PS_DESCRIPTOR_BYTES+PS_PATH_BYTES+1024);if(!canonical)return "candidate_allocation";
    PsWriter w={canonical,PS_DESCRIPTOR_BYTES+PS_PATH_BYTES+1024,0,1};
    ps_write(&w,"%u;%llu;%zu:%s;%s;%llu;%d;",(unsigned)op,m.steps,strlen(m.path),m.path,m.artifact_id,(unsigned long long)m.particle_id,m.track);
    if(op==PS_REPLACE){if(!ps_experiment_json(&m.experiment,canonical+w.used,w.size-w.used))w.ok=0;else w.used+=strlen(canonical+w.used);}
    if(op==PS_PARTICLE_CREATE){char row[384];if(!ps_particle_row(&m.particle,row,sizeof(row)))w.ok=0;else ps_write(&w,"%s",row);}
    int ok=w.ok&&core_scene_compile_sha256(canonical,w.used,m.identity).code==CORE_OK;free(canonical);
    if(!ok)return "candidate_identity";
    *out=m;return NULL;
}
int ps_mutation_equal(const PsMutation *a,const PsMutation *b) {
    return !strcmp(a->identity,b->identity);
}
