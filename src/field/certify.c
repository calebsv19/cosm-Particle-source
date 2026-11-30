#include "field.h"
#include "grid.h"
#include <float.h>
#include <math.h>
static const char *base(const PsField *f,uint64_t tick,double seconds,double out[3]){
    double ticks=seconds*(double)f->rate,nearest=round(ticks);if(fabs(ticks-nearest)<=64*DBL_EPSILON*fmax(1,ticks))ticks=nearest;double whole=floor(ticks);return ps_field_base(f,tick+(uint64_t)whole,ticks-whole,out);
}
const char *ps_field_certificate(const PsField *f,const PsParticle *p,const double g[3],const double u[3],double tau,uint64_t tick,double offset,double dt){
    double x[3],v[3]={0},vf[3]={0},lo[3],hi[3],b0[3],b1[3];PsParticle end=*p;ps_drag_flight(&end,g,u,tau,dt);
    const char *error=base(f,tick,offset,b0);if(error)return error;
    error=base(f,tick,offset+dt,b1);if(error)return error;
    ps_field_local(f,p->x,x);
    for(unsigned i=0;i<3;i++)for(unsigned k=0;k<3;k++){v[i]+=f->rotation[k][i]*p->v[k];vf[i]+=f->rotation[k][i]*(u[k]+g[k]*tau);}
    for(unsigned i=0;i<3;i++){
        double delta=vf[i]-v[i],z=dt/tau,q=-expm1(-z),b=z<1e-3?dt*z*(0.5+z*(-1.0/6+z*(1.0/24+z*(-1.0/120+z/720)))):dt-tau*q;
        double last=x[i]+v[i]*dt+delta*b;lo[i]=fmin(x[i],last);hi[i]=fmax(x[i],last);
        if(delta!=0){double ratio=vf[i]/delta;if(ratio>0&&ratio<1){double t=-tau*log(ratio);if(t>0&&t<dt){double value=x[i]+vf[i]*t+(v[i]-vf[i])*tau*(-expm1(-t/tau));lo[i]=fmin(lo[i],value);hi[i]=fmax(hi[i],value);}}}
        double margin=128*DBL_EPSILON*(1+fabs(x[i])+fabs(last)+fabs(v[i]*dt)+fabs(delta*b));lo[i]-=margin;hi[i]+=margin;
        if(!isfinite(lo[i])||!isfinite(hi[i])||lo[i]<f->support.min[i]||hi[i]>f->support.max[i])return "field_out_of_support";
    }
    for(unsigned i=0;i<f->solid_count;i++){int overlap=1;for(unsigned k=0;k<3;k++)overlap&=hi[k]>=f->solids[i].min[k]&&lo[k]<=f->solids[i].max[k];if(overlap)return "field_solid";}
    double ul[3],uh[3];for(unsigned i=0;i<3;i++){
        ul[i]=fmin(b0[i],b1[i]);uh[i]=fmax(b0[i],b1[i]);
        for(unsigned k=0;k<3;k++){double a=f->gradient[i][k]*lo[k],b=f->gradient[i][k]*hi[k];ul[i]+=fmin(a,b);uh[i]+=fmax(a,b);}
    }
    if(f->grid.enabled){error=ps_grid_bounds(f,tick,offset,offset+dt,ul,uh);if(error)return error;}
    double norm2=0;for(unsigned i=0;i<3;i++){
        double low=0,high=0;for(unsigned k=0;k<3;k++){double a=f->rotation[i][k]*ul[k],b=f->rotation[i][k]*uh[k];low+=fmin(a,b);high+=fmax(a,b);}
        double vl=fmin(p->v[i],end.v[i]),vh=fmax(p->v[i],end.v[i]);double bound=fmax(fabs(low-vh),fabs(high-vl));
        bound+=128*DBL_EPSILON*(1+fabs(low)+fabs(high)+fabs(vl)+fabs(vh));norm2+=bound*bound;
        if(!isfinite(end.x[i])||!isfinite(end.v[i])||fabs(end.x[i])>1e12||fabs(end.v[i])>1e12)return "particle_state_range";
    }
    double re=f->density*(2*p->radius)*sqrt(norm2)/f->viscosity;return isfinite(re)&&re<=0.1?NULL:"drag_reynolds";
}
