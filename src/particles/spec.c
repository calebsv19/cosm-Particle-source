#include "particles.h"
#include "../contact/profile.h"
#include "../field/field.h"
#include <string.h>
static const cJSON *get(const cJSON *j,const char *k){return cJSON_GetObjectItemCaseSensitive(j,k);}
const char *ps_spec_admit(const cJSON *j,PsParticleSpec *s) {
    s->world.enabled=1;
    const cJSON *box=get(j,"escape_box"),*particles=get(j,"particles"),*tracked=get(j,"tracked_ids");
    const char *const keys[]={"min","max"};
    if(!ps_vector(get(j,"gravity"),s->world.gravity,1e6)||!ps_json_keys(box,keys,2)||
       !ps_vector(get(box,"min"),s->world.min,1e12)||!ps_vector(get(box,"max"),s->world.max,1e12))return "world_range";
    for(unsigned k=0;k<3;k++)if(s->world.min[k]>=s->world.max[k])return "world_range";
    const cJSON *profile=get(j,"profile");
    if(cJSON_IsString(profile)&&(!strcmp(profile->valuestring,"fixed_planes_v1")||!strcmp(profile->valuestring,"sphere_contact_friction_v1"))){const cJSON *planes=get(j,"planes");
        if(!cJSON_IsArray(planes))return "plane_capacity";
        if(planes->child||strcmp(profile->valuestring,"sphere_contact_friction_v1")){const char *error=ps_planes_admit(j,&s->world);if(error)return error;}}
    if(cJSON_IsString(profile)&&(!strcmp(profile->valuestring,"stokes_analytic_v1")||!strcmp(profile->valuestring,"stokes_physics_sim_v1"))){
        const char *error=ps_field_admit(get(j,"airflow"),&s->world.field);if(error)return error;
        const cJSON *planes=get(j,"planes");if(!cJSON_IsArray(planes))return "plane_capacity";
        if((!strcmp(profile->valuestring,"stokes_physics_sim_v1"))!=!!s->world.field.grid.enabled)return "adapter_profile";
        if(planes->child){error=ps_planes_admit(j,&s->world);if(error)return error;
            if((s->world.field.grid.enabled&&!s->world.field.grid.steady)||s->world.field.policy!=2||s->world.field.count!=1)return "field_contacts_unsupported";
            for(unsigned k=0;k<3;k++)for(unsigned i=0;i<3;i++)if(s->world.field.gradient[k][i]!=0)return "field_contacts_unsupported";
        }
    }
    if(!cJSON_IsArray(particles)||cJSON_GetArraySize(particles)>(int)PS_PARTICLE_CAP)return "particle_capacity";
    for(const cJSON *p=particles->child;p;p=p->next) {
        PsParticle value;const char *error=NULL;
        if(cJSON_IsString(p)){if(!ps_particle_unrow(p->valuestring,&value))error="particle_range";}
        else error=ps_particle_admit(p,1,&value);
        if(error)return error;
        if(value.rotational)return "particle_status";
        const char *boundary_error=ps_boundary_particle(&s->world,&value,1);if(boundary_error)return boundary_error;
        if(!ps_particle_inside(&s->world,&value))return "particle_outside";
        if(s->count&&value.id<=s->initial[s->count-1].id)return "particle_id_order";
        s->initial[s->count++]=value;
    }
    if(!cJSON_IsArray(tracked)||cJSON_GetArraySize(tracked)>(int)PS_TRACK_CAP)return "track_capacity";
    for(const cJSON *p=tracked->child;p;p=p->next) {
        unsigned long long id;if(!ps_json_u64(p,&id)||!id)return "track_id";
        unsigned i=0;for(;i<s->count&&s->initial[i].id!=id;i++);
        if(i==s->count)return "track_id";
        for(unsigned k=0;k<s->tracked_count;k++)if(s->tracked[k]==id)return "track_id";
        s->tracked[s->tracked_count++]=id;
    }
    if(cJSON_IsString(profile)&&!strcmp(profile->valuestring,"sphere_contact_friction_v1"))return ps_contact_profile_admit(j,s);
    return NULL;
}
void ps_spec_write(const PsParticleSpec *s,PsWriter *w) {
    ps_write(w,",\"gravity\":[\"%.17g\",\"%.17g\",\"%.17g\"],\"escape_box\":{\"min\":[\"%.17g\",\"%.17g\",\"%.17g\"],\"max\":[\"%.17g\",\"%.17g\",\"%.17g\"]},\"tracked_ids\":[",s->world.gravity[0],s->world.gravity[1],s->world.gravity[2],s->world.min[0],s->world.min[1],s->world.min[2],s->world.max[0],s->world.max[1],s->world.max[2]);
    for(unsigned i=0;i<s->tracked_count;i++)ps_write(w,"%s\"%llu\"",i?",":"",(unsigned long long)s->tracked[i]);
    ps_write(w,"],\"particles\":[");
    for(unsigned i=0;i<s->count;i++){char row[768];PsParticle plain=s->initial[i];plain.rotational=0;if(!ps_particle_row(&plain,row,sizeof(row))){w->ok=0;return;}ps_write(w,"%s\"%s\"",i?",":"",row);}
    ps_write(w,"]");
    if(s->world.plane_count)ps_planes_write(&s->world,w);
    else if(s->world.field.enabled||s->world.contact.enabled)ps_write(w,",\"planes\":[]");
    if(s->world.contact.enabled){
        ps_contact_policy_write(&s->world.contact,w);
        for(unsigned i=0;i<s->count;i++){const PsParticle *p=&s->initial[i];ps_write(w,"%s{\"id\":\"%llu\",\"omega\":[\"%.17g\",\"%.17g\",\"%.17g\"],\"orientation\":[\"%.17g\",\"%.17g\",\"%.17g\",\"%.17g\"]}",i?",":"",(unsigned long long)p->id,p->omega[0],p->omega[1],p->omega[2],p->orientation[0],p->orientation[1],p->orientation[2],p->orientation[3]);}
        ps_write(w,"]}");
    }
    if(s->world.field.enabled){ps_write(w,",\"airflow\":");ps_field_write(&s->world.field,w);}
}
