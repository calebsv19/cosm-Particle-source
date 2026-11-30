#include "particles.h"
#include <math.h>
#include <string.h>
static const cJSON *get(const cJSON *j,const char *key){return cJSON_GetObjectItemCaseSensitive(j,key);}
const char *ps_planes_admit(const cJSON *j,PsWorld *w) {
    const cJSON *planes=get(j,"planes");
    if(!cJSON_IsArray(planes)||cJSON_GetArraySize(planes)<1||cJSON_GetArraySize(planes)>(int)PS_PLANE_CAP)return "plane_capacity";
    for(unsigned k=0;k<3;k++)if(fabs(w->min[k])>1e6||fabs(w->max[k])>1e6||w->max[k]-w->min[k]<1e-6)return "boundary_world_range";
    for(const cJSON *p=planes->child;p;p=p->next) {
        const char *const keys[]={"id","normal","offset","restitution","collector","capture_speed"};
        PsPlane q={0};unsigned long long id;const cJSON *collector=get(p,"collector");
        if(!ps_json_keys(p,keys,6))return "plane_keys";
        if(!ps_json_u64(get(p,"id"),&id)||!id||id>PS_PLANE_CAP||(w->plane_count&&id<=w->planes[w->plane_count-1].id))return "plane_id_order";
        q.id=(unsigned)id;
        if(!ps_vector(get(p,"normal"),q.normal,1)||fabs((q.normal[0]*q.normal[0]+q.normal[1]*q.normal[1])+q.normal[2]*q.normal[2]-1)>1e-12||
           !ps_scalar(get(p,"offset"),&q.offset,1e6)||!ps_scalar(get(p,"restitution"),&q.restitution,1)||q.restitution<0||
           !ps_scalar(get(p,"capture_speed"),&q.capture_speed,1e6)||q.capture_speed<0)return "plane_range";
        if(!cJSON_IsString(collector)||strlen(collector->valuestring)>32||strspn(collector->valuestring,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=strlen(collector->valuestring))return "collector_name";
        strcpy(q.collector,collector->valuestring);
        if(!q.collector[0]&&q.capture_speed!=0)return "collector_policy";
        for(unsigned i=0;i<w->plane_count;i++)if(q.collector[0]&&!strcmp(q.collector,w->planes[i].collector))return "collector_name";
        w->planes[w->plane_count++]=q;
    }
    return ps_boundary_feasible(w)?NULL:"boundary_domain_unresolved";
}
void ps_planes_write(const PsWorld *w,PsWriter *out) {
    ps_write(out,",\"planes\":[");
    for(unsigned i=0;i<w->plane_count;i++) {
        const PsPlane *q=&w->planes[i];
        ps_write(out,"%s{\"id\":\"%u\",\"normal\":[\"%.17g\",\"%.17g\",\"%.17g\"],\"offset\":\"%.17g\",\"restitution\":\"%.17g\",\"collector\":\"%s\",\"capture_speed\":\"%.17g\"}",i?",":"",q->id,q->normal[0],q->normal[1],q->normal[2],q->offset,q->restitution,q->collector,q->capture_speed);
    }
    ps_write(out,"]");
}
