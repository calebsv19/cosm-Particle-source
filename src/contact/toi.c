#include "step.h"
#include <math.h>
/* Outward binary64 intervals; no long-double precision assumption. */
typedef struct {double lo,hi;} I;
static double down(double x){return nextafter(x,-INFINITY);}
static double up(double x){return nextafter(x,INFINITY);}
static I exact(double x){return (I){x,x};}
static I add(I a,I b){return (I){down(a.lo+b.lo),up(a.hi+b.hi)};}
static I neg(I a){return (I){-a.hi,-a.lo};}
static I sub(I a,I b){return add(a,neg(b));}
static I mul(I a,I b){double v[]={a.lo*b.lo,a.lo*b.hi,a.hi*b.lo,a.hi*b.hi},lo=v[0],hi=v[0];for(unsigned i=1;i<4;i++){lo=fmin(lo,v[i]);hi=fmax(hi,v[i]);}return (I){down(lo),up(hi)};}
static I sq(I a){if(a.lo<=0&&a.hi>=0)return (I){0,up(fmax(a.lo*a.lo,a.hi*a.hi))};return (I){down(fmin(a.lo*a.lo,a.hi*a.hi)),up(fmax(a.lo*a.lo,a.hi*a.hi))};}
static I divide_positive(I a,I b){return mul(a,(I){down(1/b.hi),up(1/b.lo)});}
static I dot(const double a[3],const double b[3]){I s=exact(0);for(unsigned k=0;k<3;k++)s=add(s,mul(exact(a[k]),exact(b[k])));return s;}
typedef struct {I r[3],v[3],radius;} Pair;
static I pair_value(const Pair *p,I t){I s=exact(0);for(unsigned k=0;k<3;k++)s=add(s,sq(add(p->r[k],mul(p->v[k],t))));return sub(s,sq(p->radius));}
typedef struct {I gap,v,g;} Plane;
static I plane_value(const Plane *p,I t){return add(p->gap,mul(add(p->v,mul(exact(.5),mul(p->g,t))),t));}
typedef struct {I r[3],v[3],a[3],radius;} AcceleratedPair;
static I accelerated_value(const AcceleratedPair *p,I t){I s=exact(0);for(unsigned k=0;k<3;k++)s=add(s,sq(add(p->r[k],mul(t,add(p->v[k],mul(exact(.5),mul(p->a[k],t)))))));return sub(s,sq(p->radius));}
static I value(const void *data,int plane,I t){return plane==2?accelerated_value(data,t):plane?plane_value(data,t):pair_value(data,t);}
static const char *bracket(const void *data,int plane,double l,double h,unsigned budget,PsContactTime *out){
    if(!(value(data,plane,exact(l)).lo>0)||!(value(data,plane,exact(h)).hi<0))return "contact_root_unresolved";
    unsigned n=0;
    while(h-l>PS_CONTACT_TIME_TOL){
        if(n++==budget)return "contact_root_budget";
        double m=l+(h-l)*.5;I f=value(data,plane,exact(m));
        if(f.lo>0)l=m;else if(f.hi<0)h=m;else{
            /* An exactly representable root can make the midpoint ambiguous
               long before the bracket is small. Certify quarter points instead. */
            double lq=l+(m-l)*.5,hq=m+(h-m)*.5;I fl=value(data,plane,exact(lq)),fh=value(data,plane,exact(hq));
            int progress=0;if(fl.lo>0){l=lq;progress=1;}if(fh.hi<0){h=hq;progress=1;}
            if(!progress)return "contact_root_unresolved";
        }
    }
    *out=(PsContactTime){l,h,1};return NULL;
}
const char *ps_contact_pair_time(const PsParticle *a,const PsParticle *b,double left,unsigned budget,PsContactTime *out){
    Pair p;I A=exact(0),B=exact(0);double r2=0,rv=0;int stationary=1;
    for(unsigned k=0;k<3;k++){
        p.r[k]=sub(exact(b->x[k]),exact(a->x[k]));p.v[k]=sub(exact(b->v[k]),exact(a->v[k]));
        A=add(A,sq(p.v[k]));B=add(B,mul(p.r[k],p.v[k]));
        double r=b->x[k]-a->x[k],v=b->v[k]-a->v[k];r2+=r*r;rv+=r*v;if(a->v[k]!=b->v[k])stationary=0;
    }
    p.radius=add(exact(a->radius),exact(b->radius));double radius=a->radius+b->radius,gap=sqrt(r2)-radius;
    if(!isfinite(gap)||gap< -PS_CONTACT_GAP_TOL)return "contact_initial_overlap";
    if(gap<=0){if(rv< -PS_CONTACT_SPEED_TOL*radius){*out=(PsContactTime){0,0,1};return NULL;}*out=(PsContactTime){0};return NULL;}
    if(stationary || B.lo>=0 || left==0){*out=(PsContactTime){0};return NULL;}
    if(!(A.lo>0))return "contact_velocity_unresolved";
    I t=divide_positive(neg(B),A);t.lo=fmin(left,fmax(0,t.lo));t.hi=fmin(left,fmax(0,t.hi));
    if(pair_value(&p,t).lo>0){*out=(PsContactTime){0};return NULL;}
    double h=t.lo+(t.hi-t.lo)*.5;
    return bracket(&p,0,0,h,budget,out);
}
const char *ps_contact_plane_time(const PsParticle *p,const PsPlane *q,const double gravity[3],double left,unsigned budget,PsContactTime *out){
    Plane f={sub(sub(dot(q->normal,p->x),exact(q->offset)),exact(p->radius)),dot(q->normal,p->v),dot(q->normal,gravity)};
    double gap=ps_plane_gap(q,p),v=0,g=0;for(unsigned k=0;k<3;k++){v+=q->normal[k]*p->v[k];g+=q->normal[k]*gravity[k];}
    if(!isfinite(gap)||gap< -PS_CONTACT_GAP_TOL)return "contact_plane_penetration";
    if(gap<=PS_CONTACT_GAP_TOL&&fabs(v)<=PS_CONTACT_SPEED_TOL&&g<0&&left>0)return "contact_rest_unsupported";
    if(gap<=0&&v< -PS_CONTACT_SPEED_TOL){*out=(PsContactTime){0,0,1};return NULL;}
    if(left==0){*out=(PsContactTime){0};return NULL;}
    double outside=0;
    if(gap<=PS_CONTACT_GAP_TOL){
        I final_v=add(f.v,mul(f.g,exact(left)));
        if(v>PS_CONTACT_SPEED_TOL&&fmin(f.v.lo,final_v.lo)>0){*out=(PsContactTime){0};return NULL;}
        if(fabs(v)<=PS_CONTACT_SPEED_TOL&&g>=0){*out=(PsContactTime){0};return NULL;}
        if(v>PS_CONTACT_SPEED_TOL){
            if(!(f.g.hi<0))return "contact_plane_reentry_unresolved";
            outside=fmin(left,-.5*v/g);
            if(!(outside>0)||plane_value(&f,exact(outside)).lo<=0)return "contact_plane_reentry_unresolved";
        }
    }
    I t={0,left};double h=left;
    if(f.g.lo>0){t=divide_positive(neg(f.v),f.g);t.lo=fmin(left,fmax(0,t.lo));t.hi=fmin(left,fmax(0,t.hi));h=t.lo+(t.hi-t.lo)*.5;}
    else if(f.g.hi<0){t=exact(left);}
    if(plane_value(&f,t).lo>0){*out=(PsContactTime){0};return NULL;}
    /* Reuse the accepted plane root as an interior seed when available; interval
       signs, not the approximate analytic root, decide whether it can publish. */
    double seed=ps_boundary_hit_time(fmax(0,gap),v,g,left,0);
    if(isfinite(seed)){double trial=fmin(left,seed+4*PS_CONTACT_TIME_TOL);if(plane_value(&f,exact(trial)).hi<0)h=trial;}
    return bracket(&f,1,outside,h,budget,out);
}

/* Same outward interval/bracket owner for nonuniform constant accelerations.
 * Refuse uncertified nonmonotone/tangent paths instead of guessing a root. */
const char *ps_contact_accelerated_pair_time(const PsParticle *a,const PsParticle *b,const double aa[3],const double ab[3],double left,unsigned budget,PsContactTime *out){
 if(aa[0]==ab[0]&&aa[1]==ab[1]&&aa[2]==ab[2])return ps_contact_pair_time(a,b,left,budget,out);
 AcceleratedPair p;I derivative=exact(0);I t={0,left};double gap=0;
 for(unsigned k=0;k<3;k++){p.r[k]=sub(exact(b->x[k]),exact(a->x[k]));p.v[k]=sub(exact(b->v[k]),exact(a->v[k]));p.a[k]=sub(exact(ab[k]),exact(aa[k]));double x=b->x[k]-a->x[k];gap+=x*x;I r=add(p.r[k],mul(t,add(p.v[k],mul(exact(.5),mul(p.a[k],t)))));I v=add(p.v[k],mul(p.a[k],t));derivative=add(derivative,mul(r,v));}
 /* Horner derivative bounds retain coefficient cancellation before the time
    interval is introduced, certifying outward separation near lift-off. */
 I c0=exact(0),c1=exact(0),c2=exact(0),c3=exact(0);
 for(unsigned k=0;k<3;k++){c0=add(c0,mul(p.r[k],p.v[k]));c1=add(c1,add(sq(p.v[k]),mul(p.r[k],p.a[k])));c2=add(c2,mul(exact(1.5),mul(p.v[k],p.a[k])));c3=add(c3,mul(exact(.5),sq(p.a[k])));}
 derivative=add(c0,mul(t,add(c1,mul(t,add(c2,mul(t,c3))))));
 p.radius=add(exact(a->radius),exact(b->radius));gap=sqrt(gap)-a->radius-b->radius;
 if(gap<=0)return ps_contact_pair_time(a,b,left,budget,out);
 if((derivative.lo>=0&&accelerated_value(&p,exact(0)).lo>0)||accelerated_value(&p,t).lo>0||(accelerated_value(&p,exact(left)).lo>0&&derivative.hi<0)){*out=(PsContactTime){0};return NULL;}
 if(derivative.hi>=0)return "contact_acceleration_unresolved";
 return bracket(&p,2,0,left,budget,out);
}
