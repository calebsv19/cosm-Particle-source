#include "schema.h"
#include "../field/field.h"
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
static const cJSON *get(const cJSON *j,const char *key){return cJSON_GetObjectItemCaseSensitive(j,key);}
static int text(const cJSON *j,const char *s){return cJSON_IsString(j)&&!strcmp(j->valuestring,s);}
const char *ps_experiment_admit(const cJSON *j,PsExperiment *out) {
    const char *const keys[]={"schema","profile","name","coordinate_system","timebase","step_ticks","total_steps","particles","gravity","escape_box","tracked_ids","planes","airflow","contact"};
    int airflow=text(get(j,"profile"),"stokes_analytic_v1")||text(get(j,"profile"),"stokes_physics_sim_v1");
    int contact=text(get(j,"profile"),"sphere_contact_friction_v1");
    int bounded=contact||airflow||text(get(j,"profile"),"fixed_planes_v1");
    int physical=bounded||text(get(j,"profile"),"independent_gravity_v1");
    const char *const contactkeys[]={"schema","profile","name","coordinate_system","timebase","step_ticks","total_steps","particles","gravity","escape_box","tracked_ids","planes","contact"};
    if(!ps_json_keys(j,contact?contactkeys:keys,contact?13:airflow?13:bounded?12:physical?11:8))return "experiment_keys";
    if(!text(get(j,"schema"),"particle_sim_experiment_v1"))return "unsupported_schema";
    if(!physical&&!text(get(j,"profile"),"clock_only_v1"))return "unsupported_profile";
    if(!text(get(j,"coordinate_system"),"right_handed_z_up_meters"))return "unsupported_frame";
    const cJSON *name=get(j,"name"),*clock=get(j,"timebase"),*particles=get(j,"particles");
    if(!cJSON_IsString(name)||!name->valuestring[0]||strlen(name->valuestring)>PS_NAME_BYTES)return "name_range";
    for(const unsigned char *p=(unsigned char *)name->valuestring;*p;p++)if(*p<32||*p==127)return "name_range";
    if(!physical&&(!cJSON_IsArray(particles)||particles->child))return "particles_unsupported";
    const char *const timekeys[]={"domain","ticks_per_second"};
    if(!ps_json_keys(clock,timekeys,2))return "timebase_keys";
    PsExperiment candidate={0};
    if(!ps_json_u64(get(clock,"domain"),&candidate.domain)||!candidate.domain||
       !ps_json_u64(get(clock,"ticks_per_second"),&candidate.ticks_per_second)||
       !candidate.ticks_per_second||candidate.ticks_per_second>PS_TICKS_PER_SECOND||
       !ps_json_u64(get(j,"step_ticks"),&candidate.step_ticks)||!candidate.step_ticks||
       !ps_json_u64(get(j,"total_steps"),&candidate.total_steps)||!candidate.total_steps||
       candidate.total_steps>PS_TOTAL_STEPS||candidate.step_ticks>UINT64_MAX/candidate.total_steps)return "time_descriptor_range";
    if(contact&&(candidate.ticks_per_second%1000||candidate.step_ticks!=candidate.ticks_per_second/1000))return "contact_fixed_step";
    if(physical) {
        if(candidate.step_ticks>1000000ull*candidate.ticks_per_second||
           candidate.step_ticks*candidate.total_steps>1000000000ull*candidate.ticks_per_second)return "physical_time_range";
        const char *error=ps_spec_admit(j,&candidate.physical);if(error)return error;
        if(airflow){PsField *f=&candidate.physical.world.field;f->domain=candidate.domain;f->rate=candidate.ticks_per_second;f->step=candidate.step_ticks;
            if(candidate.step_ticks>1000000000ull)return "field_step_range";
            if(f->grid.enabled&&(f->grid.domain!=f->domain||f->grid.rate!=f->rate))return "adapter_timebase";
            if(!ps_field_identity(f))return "field_identity";
            for(unsigned i=0;i<candidate.physical.count;i++){error=ps_field_particle(f,&candidate.physical.initial[i],0);if(error)return error;}
        }
    }
    memcpy(candidate.name,name->valuestring,strlen(name->valuestring)+1);
    *out=candidate;return NULL;
}
int ps_experiment_equal(const PsExperiment *a,const PsExperiment *b) {
    char *left=malloc(PS_DESCRIPTOR_BYTES),*right=malloc(PS_DESCRIPTOR_BYTES);
    int equal=left&&right&&ps_experiment_json(a,left,PS_DESCRIPTOR_BYTES)&&ps_experiment_json(b,right,PS_DESCRIPTOR_BYTES)&&!strcmp(left,right);
    free(left);free(right);return equal;
}
int ps_experiment_json(const PsExperiment *e,char *out,size_t size) {
    char name[PS_NAME_BYTES*2+1];size_t n=0;
    for(const unsigned char *p=(const unsigned char *)e->name;*p;p++) {
        if(*p=='"'||*p=='\\')name[n++]='\\';
        name[n++]=(char)*p;
    }
    name[n]=0;PsWriter w={out,size,0,1};
    ps_write(&w,"{\"schema\":\"particle_sim_experiment_v1\",\"profile\":\"%s\",\"name\":\"%s\",\"coordinate_system\":\"right_handed_z_up_meters\",\"timebase\":{\"domain\":\"%llu\",\"ticks_per_second\":\"%llu\"},\"step_ticks\":\"%llu\",\"total_steps\":\"%llu\"",e->physical.world.contact.enabled?"sphere_contact_friction_v1":e->physical.world.field.grid.enabled?"stokes_physics_sim_v1":e->physical.world.field.enabled?"stokes_analytic_v1":e->physical.world.plane_count?"fixed_planes_v1":e->physical.world.enabled?"independent_gravity_v1":"clock_only_v1",name,e->domain,e->ticks_per_second,e->step_ticks,e->total_steps);
    if(e->physical.world.enabled)ps_spec_write(&e->physical,&w);else ps_write(&w,",\"particles\":[]");
    ps_write(&w,"}");return w.ok;
}
