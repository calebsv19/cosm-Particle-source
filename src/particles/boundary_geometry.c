#include "particles.h"
#include "core_collision3d.h"
#include <float.h>
#include <math.h>
#include <string.h>
static double dot(const double a[3],const double b[3]){return (a[0]*b[0]+a[1]*b[1])+a[2]*b[2];}
double ps_plane_gap(const PsPlane *plane,const PsParticle *p) {
    CoreCollision3DVec3 x={p->x[0],p->x[1],p->x[2]};
    CoreCollision3DPlane q={{plane->normal[0],plane->normal[1],plane->normal[2]},plane->offset};
    CoreCollision3DPlaneGap out;
    return core_collision3d_plane_gap(&x,&q,p->radius,&out)?out.gap_m:NAN;
}
double ps_gap_tolerance(const PsPlane *q,const PsParticle *p) {
    double magnitude=fabs(q->offset)+p->radius;
    for(unsigned k=0;k<3;k++)magnitude+=fabs(q->normal[k]*p->x[k]);
    return 1e-8+64*DBL_EPSILON*magnitude;
}
const char *ps_boundary_particle(const PsWorld *w,const PsParticle *p,int initial) {
    if(!w->plane_count)return p->deposited?"particle_status":NULL;
    if(p->radius>1e4)return "boundary_particle_range";
    for(unsigned k=0;k<3;k++)if(fabs(p->x[k])>1e6||fabs(p->v[k])>1e6)return "boundary_particle_range";
    int collector_found=0;
    for(unsigned i=0;i<w->plane_count;i++) {
        double gap=ps_plane_gap(&w->planes[i],p),tolerance=ps_gap_tolerance(&w->planes[i],p);
        if(!isfinite(gap)||gap< -tolerance)return "boundary_penetration";
        if(p->deposited&&w->planes[i].id==p->collector_id&&w->planes[i].collector[0]&&fabs(gap)<=tolerance)collector_found=1;
    }
    if(initial&&(p->deposited||p->collector_id))return "particle_status";
    if(p->deposited) {
        if(!collector_found||p->v[0]!=0||p->v[1]!=0||p->v[2]!=0)return "particle_deposit_state";
    } else if(p->collector_id)return "particle_status";
    return NULL;
}
static void cross(const double a[3],const double b[3],double out[3]) {
    out[0]=a[1]*b[2]-a[2]*b[1];out[1]=a[2]*b[0]-a[0]*b[2];out[2]=a[0]*b[1]-a[1]*b[0];
}
int ps_boundary_feasible(const PsWorld *w) {
    /* Finite box bounds the convex domain. Enumerate its possible vertices with
       small positive sphere clearance; near-singular unresolved domains refuse. */
    PsPlane planes[12];memcpy(planes,w->planes,w->plane_count*sizeof(PsPlane));unsigned count=w->plane_count;
    for(unsigned k=0;k<3;k++)for(unsigned side=0;side<2;side++) {
        PsPlane *q=&planes[count++];memset(q,0,sizeof(*q));q->normal[k]=side?-1:1;q->offset=side?-w->max[k]:w->min[k];
    }
    for(unsigned a=0;a<count;a++)for(unsigned b=a+1;b<count;b++)for(unsigned c=b+1;c<count;c++) {
        double bc[3],ca[3],ab[3];cross(planes[b].normal,planes[c].normal,bc);cross(planes[c].normal,planes[a].normal,ca);cross(planes[a].normal,planes[b].normal,ab);
        double det=dot(planes[a].normal,bc);if(fabs(det)<1e-12)continue;
        double x[3];for(unsigned k=0;k<3;k++)x[k]=((planes[a].offset+1e-7)*bc[k]+(planes[b].offset+1e-7)*ca[k]+(planes[c].offset+1e-7)*ab[k])/det;
        int feasible=1;for(unsigned i=0;i<count;i++)if(dot(planes[i].normal,x)<planes[i].offset+5e-8){feasible=0;break;}
        if(feasible)return 1;
    }
    return 0;
}
