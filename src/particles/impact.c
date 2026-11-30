#include "particles.h"
#include "../field/field.h"
#include <float.h>
#include <math.h>
static double dot(const double a[3],const double b[3]){return (a[0]*b[0]+a[1]*b[1])+a[2]*b[2];}
static unsigned bits(unsigned mask){unsigned n=0;for(;mask;mask>>=1)n+=mask&1u;return n;}
static int orthogonal(const PsWorld *w,unsigned mask) {
    for(unsigned i=0;i<w->plane_count;i++)if(mask&(1u<<i))
        for(unsigned j=0;j<i;j++)if((mask&(1u<<j))&&fabs(dot(w->planes[i].normal,w->planes[j].normal))>1e-12)return 0;
    return 1;
}
static int losses(PsParticles *s){return isfinite(s->impact_loss)&&s->impact_loss>=0&&s->impact_loss<=1e24&&isfinite(s->deposition_loss)&&s->deposition_loss>=0&&s->deposition_loss<=1e24;}
static void advance(PsParticle *p,const double a[3],double t,const double *fluid,double tau){if(fluid){ps_drag_flight(p,a,fluid,tau,t);return;}ps_gravity_flight(p,a,t);}
static void project(PsParticle *p,const PsPlane *q) {
    double correction=ps_plane_gap(q,p)/dot(q->normal,q->normal);
    for(unsigned k=0;k<3;k++)p->x[k]-=correction*q->normal[k];
}
static int qualifies(const PsWorld *w,const PsPlane *q,const PsParticle *p) {
    return q->collector[0]&&dot(q->normal,p->v)<=1e-12&&dot(q->normal,w->gravity)<=0&&sqrt(dot(p->v,p->v))<=q->capture_speed;
}
static const char *capture(PsParticle *p,const PsWorld *w,unsigned mask,unsigned *spent,PsParticles *s) {
    if(!orthogonal(w,mask))return "unresolved_contacts";
    unsigned count=bits(mask);if(*spent+count>PS_IMPACT_CAP)return "impact_budget";
    if(s->impacts>UINT64_MAX-count)return "impact_count_exhausted";
    for(unsigned i=0;i<w->plane_count;i++)if(mask&(1u<<i))project(p,&w->planes[i]);
    for(unsigned i=0;i<w->plane_count;i++)if((mask&(1u<<i))&&qualifies(w,&w->planes[i],p)) {
        if(!ps_particle_inside(w,p))return "collector_outside";
        s->deposition_loss+=0.5*p->mass*dot(p->v,p->v);s->impacts+=count;*spent+=count;
        p->deposited=1;p->collector_id=w->planes[i].id;for(unsigned k=0;k<3;k++)p->v[k]=0;
        return losses(s)?NULL:"boundary_energy_range";
    }
    return "collector_unresolved";
}
/* Normal velocity is monotone: split once at its zero, then bisect the
 * first descending gap. No missed crossing/reentry between endpoints. */
static double drag_gap(double gap,double vn,double vf,double tau,double t){double z=t/tau,q=-expm1(-z),b=z<1e-3?t*z*(0.5+z*(-1.0/6+z*(1.0/24+z*(-1.0/120+z/720)))):t-tau*q;return gap+vn*t+(vf-vn)*b;}
static double drag_hit(double gap,double vn,double vf,double tau,double left,double tolerance){
    double limit=left+tolerance;
    double split=0,ratio=(vn!=vf)?vf/(vf-vn):0;
    if(ratio>0&&ratio<1)split=-tau*log(ratio);
    double cuts[3]={0,split>0&&split<limit?split:limit,limit};
    for(unsigned i=0;i<2;i++){
        double a=cuts[i],b=cuts[i+1];if(a==b)continue;
        double va=vf+(vn-vf)*exp(-a/tau),vb=vf+(vn-vf)*exp(-b/tau);
        if(va>=0&&vb>=0)continue;
        double ga=drag_gap(gap,vn,vf,tau,a),gb=drag_gap(gap,vn,vf,tau,b);
        if(ga==0&&va<0)return fmin(a,left);
        if(ga>=0&&gb<=0){for(unsigned n=0;n<80;n++){double m=a+(b-a)*0.5;if(drag_gap(gap,vn,vf,tau,m)>0)a=m;else b=m;}return fmin(b,left);}
    }
    return INFINITY;
}
static const char *solve(PsParticle *p,const PsWorld *w,double dt,PsParticles *s,uint64_t tick,const double *fluid,double tau) {
    if(p->deposited)return NULL;
    double left=dt,time_tolerance=64*DBL_EPSILON*fmax(1,dt);unsigned spent=0;
    for(;;) {
        double a[3]={w->gravity[0],w->gravity[1],w->gravity[2]};unsigned touching=0,support=0;int capturing=0;
        for(unsigned i=0;i<w->plane_count;i++) {
            const PsPlane *q=&w->planes[i];double gap=ps_plane_gap(q,p),vn=dot(q->normal,p->v),gn=dot(q->normal,w->gravity);
            if(!isfinite(gap)||gap< -ps_gap_tolerance(q,p))return "boundary_penetration";
            if(gap<=ps_gap_tolerance(q,p)&&vn<=1e-12) {
                touching|=1u<<i;if(qualifies(w,q,p))capturing=1;
                if(fabs(vn)<=1e-12&&gn<0)support|=1u<<i;
            }
        }
        if(capturing)return capture(p,w,touching,&spent,s);
        if(!orthogonal(w,support))return "unresolved_contacts";
        for(unsigned i=0;i<w->plane_count;i++)if(support&(1u<<i)) {
            const PsPlane *q=&w->planes[i];double norm=dot(q->normal,q->normal),vn=dot(q->normal,p->v),gn=dot(q->normal,a);
            project(p,q);s->impact_loss+=0.5*p->mass*vn*vn/norm;
            for(unsigned k=0;k<3;k++){p->v[k]-=vn*q->normal[k]/norm;a[k]-=gn*q->normal[k]/norm;}
        }
        if(!losses(s))return "boundary_energy_range";
        double times[PS_PLANE_CAP],earliest=INFINITY;
        for(unsigned i=0;i<w->plane_count;i++) {
            const PsPlane *q=&w->planes[i];double gap=fmax(0,ps_plane_gap(q,p));
            times[i]=fluid?drag_hit(gap,dot(q->normal,p->v),dot(q->normal,a)*tau,tau,left,time_tolerance):ps_boundary_hit_time(gap,dot(q->normal,p->v),dot(q->normal,a),left,time_tolerance);
            if(times[i]<earliest)earliest=times[i];
        }
        if(!isfinite(earliest)){
            double g[3];for(unsigned k=0;k<3;k++)g[k]=a[k]-(fluid?fluid[k]/tau:0);
            if(fluid){const char *e=ps_field_certificate(&w->field,p,g,fluid,tau,tick,dt-left,left);if(e)return e;}
            advance(p,g,left,fluid,tau);return ps_boundary_particle(w,p,0);
        }
        unsigned mask=0;for(unsigned i=0;i<w->plane_count;i++)if(isfinite(times[i])&&fabs(times[i]-earliest)<=time_tolerance)mask|=1u<<i;
        if(!orthogonal(w,mask))return "unresolved_contacts";
        unsigned count=bits(mask);if(spent+count>PS_IMPACT_CAP)return "impact_budget";
        if(s->impacts>UINT64_MAX-count)return "impact_count_exhausted";
        double g[3];for(unsigned k=0;k<3;k++)g[k]=a[k]-(fluid?fluid[k]/tau:0);
        if(fluid){const char *e=ps_field_certificate(&w->field,p,g,fluid,tau,tick,dt-left,earliest);if(e)return e;}
        advance(p,g,earliest,fluid,tau);
        for(unsigned i=0;i<w->plane_count;i++)if(mask&(1u<<i)) {
            if(fabs(ps_plane_gap(&w->planes[i],p))>ps_gap_tolerance(&w->planes[i],p))return "impact_time_unresolved";
            project(p,&w->planes[i]);
        }
        for(unsigned i=0;i<w->plane_count;i++)if((mask&(1u<<i))&&qualifies(w,&w->planes[i],p))return capture(p,w,mask,&spent,s);
        for(unsigned i=0;i<w->plane_count;i++)if(mask&(1u<<i)) {
            const PsPlane *q=&w->planes[i];double vn=dot(q->normal,p->v),norm=dot(q->normal,q->normal);
            if(vn>1e-12)return "impact_time_unresolved";
            s->impact_loss+=0.5*p->mass*(1-q->restitution*q->restitution)*vn*vn/norm;
            for(unsigned k=0;k<3;k++)p->v[k]-=(1+q->restitution)*vn*q->normal[k]/norm;
        }
        spent+=count;s->impacts+=count;if(!losses(s))return "boundary_energy_range";
        if(fluid){const char *e=ps_field_particle(&w->field,p,tick);if(e)return e;}
        left=fmax(0,left-earliest);if(left==0)return ps_boundary_particle(w,p,0);
    }
}

const char *ps_boundary_advance(PsParticle *p,const PsWorld *w,double dt,PsParticles *s){return solve(p,w,dt,s,0,NULL,0);}
const char *ps_boundary_drag(PsParticle *p,const PsWorld *w,double dt,PsParticles *s,uint64_t tick,const double fluid[3],double tau){
    PsWorld rest=*w;for(unsigned k=0;k<3;k++)rest.gravity[k]+=fluid[k]/tau;
    return solve(p,&rest,dt,s,tick,fluid,tau);
}
