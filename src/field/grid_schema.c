#include "grid.h"
#include "core_scene_compile.h"
#include <math.h>
#include <string.h>
static const cJSON *get(const cJSON *j,const char *k){return cJSON_GetObjectItemCaseSensitive(j,k);}
static int text(const cJSON *j,const char *s){return cJSON_IsString(j)&&!strcmp(j->valuestring,s);}
static int hex(const cJSON *j,char out[65]){if(!cJSON_IsString(j)||strlen(j->valuestring)!=64||strspn(j->valuestring,"0123456789abcdef")!=64)return 0;strcpy(out,j->valuestring);return 1;}
int ps_grid_hash(const PsGrid *g,unsigned sample,char out[65]){char bytes[65536];PsWriter w={bytes,sizeof(bytes),0,1};
    for(unsigned q=0;q<g->cells;q++)ps_write(&w,"%.17g;%.17g;%.17g\n",g->faces[sample][q][0],g->faces[sample][q][1],g->faces[sample][q][2]);
    return w.ok&&core_scene_compile_sha256(bytes,w.used,out).code==CORE_OK;
}
static int face(const cJSON *j,double out[3]){if(!cJSON_IsString(j)||strlen(j->valuestring)>=128)return 0;
    char b[128];strcpy(b,j->valuestring);char *p=b;
    for(unsigned i=0;i<3;i++){char *end=strchr(p,';');if((i<2)!=!!end)return 0;if(end)*end=0;cJSON v={0};v.type=cJSON_String;v.valuestring=p;if(!ps_scalar(&v,&out[i],1e6))return 0;if(end)p=end+1;}return 1;
}
const char *ps_grid_admit(const cJSON *j,PsField *f){
    const char *const keys[]={"schema","analytical","source","expected"};if(!ps_json_keys(j,keys,4))return "adapter_keys";
    if(!text(get(get(j,"analytical"),"schema"),"particle_sim_analytic_airflow_v1"))return "adapter_reconstruction";
    const char *error=ps_field_admit(get(j,"analytical"),f);if(error)return error;
    PsGrid *g=&f->grid;const cJSON *source=get(j,"source"),*expected=get(j,"expected");
    const char *const sk[]={"program","profile","source_id","build_id","run_id","coordinate_system","units","layout","boundary","obstacles","sampling","domain","ticks_per_second","grid","length","density","viscosity","accepted","steady_reuse","history"};
    if(!ps_json_keys(source,sk,20))return "adapter_source_keys";
    if(!text(get(source,"program"),"physics_sim")||!text(get(source,"profile"),"periodic3d_unforced_v1"))return "adapter_profile";
    if(!text(get(source,"coordinate_system"),"right_handed_z_up_meters")||!text(get(source,"units"),"si_m_kg_s")||!text(get(source,"layout"),"lower_mac_xyz")||
       !text(get(source,"boundary"),"periodic_xyz")||!text(get(source,"obstacles"),"none")||!text(get(source,"sampling"),"containing_cell_adjacent_faces"))return "adapter_semantics";
    if(!cJSON_IsTrue(get(source,"accepted")))return "adapter_unaccepted";
    const char *const ek[]={"source_id","build_id","run_id"};if(!ps_json_keys(expected,ek,3))return "adapter_expected";
    char *ids[]={g->source_id,g->build_id,g->run_id};for(unsigned i=0;i<3;i++){char chosen[65];if(!hex(get(source,ek[i]),ids[i])||!hex(get(expected,ek[i]),chosen)||strcmp(chosen,ids[i]))return "adapter_identity";}
    unsigned long long domain,rate;if(!ps_json_u64(get(source,"domain"),&domain)||!domain||!ps_json_u64(get(source,"ticks_per_second"),&rate)||!rate||rate>1000000000ull)return "adapter_timebase";g->domain=domain;g->rate=rate;
    double rho,mu;if(!ps_scalar(get(source,"density"),&rho,1e6)||!ps_scalar(get(source,"viscosity"),&mu,1e3)||rho!=f->density||mu!=f->viscosity)return "adapter_fluid";
    const cJSON *grid=get(source,"grid");if(!cJSON_IsArray(grid)||cJSON_GetArraySize(grid)!=3||!ps_vector(get(source,"length"),g->length,1000))return "adapter_grid";
    g->cells=1;unsigned k=0;for(const cJSON *p=grid->child;p;p=p->next,k++){unsigned long long n;if(!ps_json_u64(p,&n)||n<4||n>8||g->length[k]<.001)return "adapter_grid";g->n[k]=(unsigned)n;g->cells*=g->n[k];}
    if(f->solid_count)return "adapter_obstacles";
    for(k=0;k<3;k++){if(f->support.min[k]!=0||f->support.max[k]!=g->length[k])return "adapter_support";for(unsigned a=0;a<3;a++)if(f->gradient[k][a]!=0)return "adapter_reconstruction";}
    const cJSON *history=get(source,"history");if(!cJSON_IsArray(history)||(g->count=(unsigned)cJSON_GetArraySize(history))!=f->count||g->count>PS_GRID_SAMPLES)return "adapter_history";
    unsigned i=0;for(const cJSON *p=history->child;p;p=p->next,i++){
        const char *const hk[]={"ticks","sequence","residual","divergence","payload_sha256","faces"};unsigned long long tick,sequence;
        if(!ps_json_keys(p,hk,6)||!ps_json_u64(get(p,"ticks"),&tick)||tick!=f->knots[i].ticks||!ps_json_u64(get(p,"sequence"),&sequence)||sequence!=i+1)return "adapter_history";
        for(k=0;k<3;k++)if(f->knots[i].velocity[k]!=0)return "adapter_reconstruction";
        if(!ps_scalar(get(p,"residual"),&g->residual[i],1e-11)||g->residual[i]<0||!ps_scalar(get(p,"divergence"),&g->divergence[i],1e-8)||g->divergence[i]<0||g->divergence[i]>=1e-8)return "adapter_unaccepted";
        const cJSON *faces=get(p,"faces");if(!cJSON_IsArray(faces)||cJSON_GetArraySize(faces)!=(int)g->cells||!hex(get(p,"payload_sha256"),g->hash[i]))return "adapter_payload";
        unsigned q=0;for(const cJSON *row=faces->child;row;row=row->next,q++)if(!face(row,g->faces[i][q]))return "adapter_payload";
        char hash[65];if(!ps_grid_hash(g,i,hash)||strcmp(hash,g->hash[i]))return "adapter_checksum";
        double measured=0;for(q=0;q<g->cells;q++){double divergence=0;unsigned stride=1;for(k=0;k<3;k++){unsigned c=q/stride%g->n[k],next=c+1<g->n[k]?q+stride:q-(g->n[k]-1)*stride;divergence+=(g->faces[i][next][k]-g->faces[i][q][k])/(g->length[k]/g->n[k]);stride*=g->n[k];}measured=fmax(measured,fabs(divergence));}
        if(measured>=1e-8||fabs(measured-g->divergence[i])>1e-12)return "adapter_divergence";
        for(k=0;k<3;k++){g->low[i][k]=INFINITY;g->high[i][k]=-INFINITY;}
        for(q=0;q<g->cells;q++){double v[3];ps_grid_cell(g,i,q,v);for(k=0;k<3;k++){g->low[i][k]=fmin(g->low[i][k],v[k]);g->high[i][k]=fmax(g->high[i][k],v[k]);}}
    }
    if(!cJSON_IsBool(get(source,"steady_reuse")))return "adapter_steady";g->steady=cJSON_IsTrue(get(source,"steady_reuse"));
    if(g->steady){if(g->count!=1||f->policy!=2)return "adapter_steady";for(unsigned q=1;q<g->cells;q++)for(k=0;k<3;k++)if(g->faces[0][q][k]!=g->faces[0][0][k])return "adapter_steady";}
    else if(f->until!=f->knots[f->count-1].ticks)return "adapter_stale";
    g->enabled=1;return NULL;
}
