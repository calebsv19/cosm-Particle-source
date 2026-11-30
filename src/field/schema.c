#include "field.h"
#include "grid.h"
#include <stdlib.h>
#include "core_space_frame_3d.h"
#include "core_scene_compile.h"
#include <string.h>
static const cJSON *get(const cJSON *j,const char *k){return cJSON_GetObjectItemCaseSensitive(j,k);}
static int text(const cJSON *j,const char *s){return cJSON_IsString(j)&&!strcmp(j->valuestring,s);}
static int box(const cJSON *j,PsFieldBox *b){const char *const keys[]={"min","max"};
    if(!ps_json_keys(j,keys,2)||!ps_vector(get(j,"min"),b->min,1e6)||!ps_vector(get(j,"max"),b->max,1e6))return 0;
    for(unsigned k=0;k<3;k++)if(b->min[k]>=b->max[k])return 0;
    return 1;
}
static int matrix(const cJSON *j,double out[3][3],double limit){if(!cJSON_IsArray(j)||cJSON_GetArraySize(j)!=3)return 0;
    unsigned i=0;for(const cJSON *p=j->child;p;p=p->next,i++)if(!ps_vector(p,out[i],limit))return 0;return 1;
}
const char *ps_field_admit(const cJSON *j,PsField *f){
    if(text(get(j,"schema"),"particle_sim_physics_sim_airflow_v1"))return ps_grid_admit(j,f);
    const char *const keys[]={"schema","law","viscosity","density","origin","rotation","gradient","support","solids","sampling","knots","until_ticks"};
    if(!ps_json_keys(j,keys,12))return "field_keys";
    if(!text(get(j,"schema"),"particle_sim_analytic_airflow_v1")||!text(get(j,"law"),"stokes_low_re_v1"))return "field_law";
    if(!ps_scalar(get(j,"viscosity"),&f->viscosity,1e3)||f->viscosity<1e-12||!ps_scalar(get(j,"density"),&f->density,1e6)||f->density<1e-12)return "fluid_range";
    if(!ps_vector(get(j,"origin"),f->origin,1e6)||!matrix(get(j,"rotation"),f->rotation,1)||!matrix(get(j,"gradient"),f->gradient,1e3))return "field_transform";
    CoreSpaceFrame3D frame=core_space_frame_3d_identity_z_up();memcpy(frame.target_from_source.m,f->rotation,sizeof(f->rotation));
    if(core_space_frame_3d_validate(&frame).code!=CORE_OK)return "field_transform";
    if(!box(get(j,"support"),&f->support))return "field_support";
    const cJSON *solids=get(j,"solids"),*knots=get(j,"knots");
    if(!cJSON_IsArray(solids)||cJSON_GetArraySize(solids)>(int)PS_FIELD_SOLIDS)return "field_solids";
    for(const cJSON *p=solids->child;p;p=p->next)if(!box(p,&f->solids[f->solid_count++]))return "field_solids";
    f->policy=text(get(j,"sampling"),"exact")?1:text(get(j,"sampling"),"hold")?2:text(get(j,"sampling"),"linear")?3:0;
    if(!f->policy)return "field_sampling";
    if(!cJSON_IsArray(knots)||!(f->count=(unsigned)cJSON_GetArraySize(knots))||f->count>PS_FIELD_KNOTS)return "field_knots";
    unsigned i=0;for(const cJSON *p=knots->child;p;p=p->next,i++){
        const char *const kk[]={"ticks","velocity"};unsigned long long tick;
        if(!ps_json_keys(p,kk,2)||!ps_json_u64(get(p,"ticks"),&tick)||!ps_vector(get(p,"velocity"),f->knots[i].velocity,1e6)||
           (!i&&tick)||(i&&(tick<=f->knots[i-1].ticks||tick-f->knots[i-1].ticks>1000000000ull)))return "field_knots";
        f->knots[i].ticks=tick;
    }
    unsigned long long until;if(!ps_json_u64(get(j,"until_ticks"),&until)||until<f->knots[f->count-1].ticks||until-f->knots[f->count-1].ticks>1000000000ull)return "field_time_range";
    if(f->policy==3&&(f->count<2||until!=f->knots[f->count-1].ticks))return "field_time_range";
    f->until=until;f->enabled=1;return NULL;
}
static void vector(PsWriter *w,const double v[3]){ps_write(w,"[\"%.17g\",\"%.17g\",\"%.17g\"]",v[0],v[1],v[2]);}
static void writebox(PsWriter *w,const PsFieldBox *b){ps_write(w,"{\"min\":");vector(w,b->min);ps_write(w,",\"max\":");vector(w,b->max);ps_write(w,"}");}
void ps_field_write(const PsField *f,PsWriter *w){
    if(f->grid.enabled){ps_grid_write(f,w);return;}
    ps_write(w,"{\"schema\":\"particle_sim_analytic_airflow_v1\",\"law\":\"stokes_low_re_v1\",\"viscosity\":\"%.17g\",\"density\":\"%.17g\",\"origin\":",f->viscosity,f->density);vector(w,f->origin);
    ps_write(w,",\"rotation\":[");for(unsigned i=0;i<3;i++){ps_write(w,"%s",i?",":"");vector(w,f->rotation[i]);}ps_write(w,"],\"gradient\":[");
    for(unsigned i=0;i<3;i++){ps_write(w,"%s",i?",":"");vector(w,f->gradient[i]);}ps_write(w,"],\"support\":");writebox(w,&f->support);ps_write(w,",\"solids\":[");
    for(unsigned i=0;i<f->solid_count;i++){ps_write(w,"%s",i?",":"");writebox(w,&f->solids[i]);}ps_write(w,"],\"sampling\":\"%s\",\"knots\":[",f->policy==1?"exact":f->policy==2?"hold":"linear");
    for(unsigned i=0;i<f->count;i++){ps_write(w,"%s{\"ticks\":\"%llu\",\"velocity\":",i?",":"",(unsigned long long)f->knots[i].ticks);vector(w,f->knots[i].velocity);ps_write(w,"}");}
    ps_write(w,"],\"until_ticks\":\"%llu\"}",(unsigned long long)f->until);
}
int ps_field_identity(PsField *f){size_t cap=f->grid.enabled?524288:8192;char *bytes=malloc(cap);if(!bytes)return 0;PsWriter w={bytes,cap,0,1};ps_write(&w,"%llu;%llu;",(unsigned long long)f->domain,(unsigned long long)f->rate);ps_field_write(f,&w);
    int ok=w.ok&&core_scene_compile_sha256(bytes,w.used,f->identity).code==CORE_OK;free(bytes);return ok;
}
