#include "field.h"
#include "../runtime/command.h"
#include <stdio.h>
const char *ps_field_read(const PsSession *s,const cJSON *args,char *out,size_t size){
    if(!s->has_experiment)return "no_experiment";
    const PsField *f=&s->clock.world.field;if(!f->enabled)return "airflow_profile_required";
    const char *const keys[]={"domain","ticks","position"};unsigned long long domain,tick;double x[3],u[3];
    if(!ps_json_keys(args,keys,3)||!ps_json_u64(cJSON_GetObjectItemCaseSensitive(args,"domain"),&domain)||
       !ps_json_u64(cJSON_GetObjectItemCaseSensitive(args,"ticks"),&tick)||!ps_vector(cJSON_GetObjectItemCaseSensitive(args,"position"),x,1e12))return "field_arguments";
    if(domain!=f->domain)return "field_time_domain";
    const char *error=ps_field_sample(f,tick,0,x,u);if(error)return error;
    int n=snprintf(out,size,"\"field_sample\":{\"field_id\":\"%s\",\"domain\":\"%llu\",\"ticks\":\"%llu\",\"sampling\":\"%s\",\"velocity\":[\"%.17g\",\"%.17g\",\"%.17g\"],\"source_run_id\":\"%s\",\"spatial_sampling\":\"%s\"}",f->identity,domain,tick,f->policy==1?"exact":f->policy==2?"hold":"linear",u[0],u[1],u[2],f->grid.enabled?f->grid.run_id:"",f->grid.enabled?"containing_cell_adjacent_faces":"affine");return n<0||(size_t)n>=size?"response_limit":NULL;
}
