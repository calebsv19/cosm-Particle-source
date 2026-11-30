#include "field.h"
#include <math.h>
const char *ps_field_advance(PsParticle *p,const PsWorld *w,uint64_t sample,PsParticles *s){
    const PsField *f=&w->field;uint64_t start=(sample-1)*f->step,end=sample*f->step;
    if(end>f->until)return "field_time_gap";
    if(f->policy==1)return "field_exact_interval_unsupported";
    if(p->deposited)return NULL;
    double tau=ps_drag_tau(f,p);if(!isfinite(tau)||tau<1e-12||tau>1e12)return "drag_relaxation_range";
    while(start<end){
        uint64_t stop=end;for(unsigned i=0;i<f->count;i++)if(f->knots[i].ticks>start&&f->knots[i].ticks<stop)stop=f->knots[i].ticks;
        double h=(double)(stop-start)/(double)f->rate,u[3];const char *error=ps_field_sample(f,start,0,p->x,u);if(error)return error;
        if(w->plane_count){error=ps_boundary_drag(p,w,h,s,start,u,tau);if(error)return error;}
        else {
            double norm=0;for(unsigned k=0;k<3;k++){double row=0;for(unsigned j=0;j<3;j++)row+=fabs(f->gradient[k][j]);norm=fmax(norm,row);}
            if(norm*h>0.1)return "field_step_gradient";
            PsParticle midpoint=*p;error=ps_field_certificate(f,p,w->gravity,u,tau,start,0,h*0.5);if(error)return error;
            ps_drag_flight(&midpoint,w->gravity,u,tau,h*0.5);
            double half=0.5*(double)(stop-start),whole=floor(half);
            error=ps_field_sample(f,start+(uint64_t)whole,half-whole,midpoint.x,u);if(error)return error;
            error=ps_field_certificate(f,p,w->gravity,u,tau,start,0,h);if(error)return error;
            ps_drag_flight(p,w->gravity,u,tau,h);
        }
        error=ps_field_particle(f,p,stop);if(error)return error;start=stop;
    }
    return NULL;
}
