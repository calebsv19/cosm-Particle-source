#include "world.h"
#include <math.h>
const char *ps_contact_world_valid(const PsWorld *w){
    if(!w->enabled||w->field.enabled||w->plane_count>PS_PLANE_CAP)return "contact_world";
    for(unsigned k=0;k<3;k++)if(!isfinite(w->gravity[k])||fabs(w->gravity[k])>100||
        !isfinite(w->min[k])||!isfinite(w->max[k])||w->min[k]>=w->max[k]||w->min[k]<-1000||w->max[k]>1000)return "contact_world";
    for(unsigned i=0;i<w->plane_count;i++){
        const PsPlane *q=&w->planes[i];double norm=0;
        for(unsigned k=0;k<3;k++){if(!isfinite(q->normal[k]))return "contact_plane";norm+=q->normal[k]*q->normal[k];}
        if(!q->id||!isfinite(norm)||fabs(norm-1)>1e-12||!isfinite(q->offset)||fabs(q->offset)>1000||
           !isfinite(q->restitution)||q->restitution<0||q->restitution>1||q->collector[0]||!isfinite(q->capture_speed)||q->capture_speed!=0)return "contact_plane";
        for(unsigned j=0;j<i;j++)if(w->planes[j].id==q->id)return "contact_plane_id";
    }
    return NULL;
}
