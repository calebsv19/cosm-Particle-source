/* Read-only profile/state admission; also linked by the solver-free reader. */
#include "profile.h"
#include "world.h"
#include "three.h"
#include <math.h>
#include <string.h>
static const cJSON *get(const cJSON *j,const char *k){return cJSON_GetObjectItemCaseSensitive(j,k);}
int ps_angular_valid(const PsParticle *p){
    if(!p->rotational)return 0;
    double norm=0;for(unsigned k=0;k<4;k++){if(!isfinite(p->orientation[k]))return 0;norm+=p->orientation[k]*p->orientation[k];}
    for(unsigned k=0;k<3;k++)if(!isfinite(p->omega[k])||fabs(p->omega[k])>100)return 0;
    return isfinite(norm)&&fabs(norm-1)<=1e-10;
}
int ps_angular_admit(const cJSON *j,PsParticle *p){
    const char *const keys[]={"id","omega","orientation"};unsigned long long id;
    if(!ps_json_keys(j,keys,3)||!ps_json_u64(get(j,"id"),&id)||id!=p->id||!ps_vector(get(j,"omega"),p->omega,100))return 0;
    const cJSON *q=get(j,"orientation");if(!cJSON_IsArray(q)||cJSON_GetArraySize(q)!=4)return 0;
    unsigned k=0;for(const cJSON *v=q->child;v;v=v->next,k++)if(!ps_scalar(v,&p->orientation[k],1))return 0;
    p->rotational=1;return ps_angular_valid(p);
}
const char *ps_contact_state_valid(const PsWorld *w,const PsParticle *p,unsigned count){
    const char *e=ps_contact_world_valid(w);if(e)return e;
    if(count>8)return "rest_body_capacity";
    for(unsigned i=0;i<count;i++){
        const PsParticle *a=&p[i];
        if(!a->id||!a->material||a->material>32||a->deposited||a->collector_id||!ps_angular_valid(a))return "rest_angular_state";
        if(!isfinite(a->mass)||a->mass<.001||a->mass>1000||!isfinite(a->radius)||a->radius<.001||a->radius>1)return "rest_body_range";
        for(unsigned k=0;k<3;k++)if(!isfinite(a->x[k])||fabs(a->x[k])>1000||!isfinite(a->v[k])||fabs(a->v[k])>100)return "rest_body_range";
        if(!ps_particle_inside(w,a))return "rest_domain_exit";
        for(unsigned q=0;q<w->plane_count;q++)if(ps_plane_gap(&w->planes[q],a)<-1e-9)return "rest_penetration";
        for(unsigned j=0;j<i;j++){double d=0;for(unsigned k=0;k<3;k++){double v=a->x[k]-p[j].x[k];d+=v*v;}
            if(a->id<=p[j].id)return "particle_id_order";
            if(sqrt(d)-a->radius-p[j].radius < -1e-9)return "rest_penetration";}
    }
    return NULL;
}
const char *ps_contact_profile_admit(const cJSON *j,PsParticleSpec *s){
    const cJSON *c=get(j,"contact"),*law=get(c,"law"),*angular=get(c,"angular");
    const char *const keys[]={"law","restitution","friction","sweeps","constraint_capacity","angular"};
    PsRestProfilePolicy *p=&s->world.contact;unsigned long long sweeps,cap;
    if(!ps_json_keys(c,keys,6)||!cJSON_IsString(law)||(strcmp(law->valuestring,"cold_unilateral_coulomb_plastic_0p1_v1")&&strcmp(law->valuestring,"event_resolved_frictionless_plastic_0p1_v1")&&strcmp(law->valuestring,"event_coulomb_singlepoint_plastic_0p1_v1")&&strcmp(law->valuestring,"event_coulomb_support_plastic_0p1_v1")&&strcmp(law->valuestring,"axial_three_sphere_coupled_plastic_v1")))return "contact_law";
    if(!ps_scalar(get(c,"restitution"),&p->restitution,1)||p->restitution<0||!ps_scalar(get(c,"friction"),&p->friction,1)||p->friction<0||
       !ps_json_u64(get(c,"sweeps"),&sweeps)||sweeps<1||sweeps>64||!ps_json_u64(get(c,"constraint_capacity"),&cap)||cap>76)return "rest_policy";
    if(!cJSON_IsArray(angular)||cJSON_GetArraySize(angular)!=(int)s->count)return "contact_angular_count";
    unsigned i=0;for(const cJSON *a=angular->child;a;a=a->next,i++)if(!ps_angular_admit(a,&s->initial[i]))return "rest_angular_state";
    p->enabled=!strcmp(law->valuestring,"axial_three_sphere_coupled_plastic_v1")?PS_CONTACT_THREE_LAW:!strcmp(law->valuestring,"event_coulomb_support_plastic_0p1_v1")?PS_CONTACT_TRANSITION_LAW:!strcmp(law->valuestring,"event_coulomb_singlepoint_plastic_0p1_v1")?PS_CONTACT_COULOMB_LAW:!strcmp(law->valuestring,"event_resolved_frictionless_plastic_0p1_v1")?PS_CONTACT_EVENT_LAW:PS_CONTACT_COLD_LAW;
    if(p->enabled==PS_CONTACT_TRANSITION_LAW&&s->count>2)return "transition_body_capacity";
    if(p->enabled==PS_CONTACT_EVENT_LAW&&p->friction!=0)return "event_friction_unsupported";
    p->sweeps=(unsigned)sweeps;p->capacity=(unsigned)cap;
    if((s->count?s->count*(s->count-1)/2:0)+s->count*s->world.plane_count>cap)return "rest_constraint_capacity";
    return p->enabled==PS_CONTACT_THREE_LAW?ps_three_state(&s->world,s->initial,s->count):ps_contact_state_valid(&s->world,s->initial,s->count);
}
const char *ps_contact_law_name(const PsRestProfilePolicy *p){return p->enabled==PS_CONTACT_THREE_LAW?"axial_three_sphere_coupled_plastic_v1":p->enabled==PS_CONTACT_TRANSITION_LAW?"event_coulomb_support_plastic_0p1_v1":p->enabled==PS_CONTACT_COULOMB_LAW?"event_coulomb_singlepoint_plastic_0p1_v1":p->enabled==PS_CONTACT_EVENT_LAW?"event_resolved_frictionless_plastic_0p1_v1":"cold_unilateral_coulomb_plastic_0p1_v1";}
void ps_contact_policy_write(const PsRestProfilePolicy *p,PsWriter *w){
    ps_write(w,",\"contact\":{\"law\":\"%s\",\"restitution\":\"%.17g\",\"friction\":\"%.17g\",\"sweeps\":\"%u\",\"constraint_capacity\":\"%u\",\"angular\":[",ps_contact_law_name(p),p->restitution,p->friction,p->sweeps,p->capacity);
}
