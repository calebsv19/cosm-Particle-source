#include "field.h"
#include "grid.h"
#include <math.h>
void ps_field_local(const PsField *f,const double x[3],double out[3]){for(unsigned i=0;i<3;i++){out[i]=0;for(unsigned k=0;k<3;k++)out[i]+=f->rotation[k][i]*(x[k]-f->origin[k]);}}
void ps_field_rotate(const PsField *f,const double x[3],double out[3]){for(unsigned i=0;i<3;i++){out[i]=0;for(unsigned k=0;k<3;k++)out[i]+=f->rotation[i][k]*x[k];}}
const char *ps_field_base(const PsField *f,uint64_t tick,double fraction,double out[3]){
    if(tick>f->until||fraction<0||!isfinite(fraction)||(tick==f->until&&fraction>0))return "field_time_gap";
    unsigned i=0;while(i+1<f->count&&f->knots[i+1].ticks<=tick)i++;
    if(f->policy==1&&(tick!=f->knots[i].ticks||fraction!=0))return "field_exact_unavailable";
    double q=0;if(f->policy==3&&i+1<f->count)q=((double)(tick-f->knots[i].ticks)+fraction)/(double)(f->knots[i+1].ticks-f->knots[i].ticks);
    if(q>1)return "field_time_gap";
    for(unsigned k=0;k<3;k++)out[k]=f->knots[i].velocity[k]+(q? q*(f->knots[i+1].velocity[k]-f->knots[i].velocity[k]):0);
    return NULL;
}
const char *ps_field_sample(const PsField *f,uint64_t tick,double fraction,const double x[3],double out[3]){
    double local[3],base[3];const char *error=ps_field_base(f,tick,fraction,base);if(error)return error;
    ps_field_local(f,x,local);
    for(unsigned k=0;k<3;k++)if(!isfinite(local[k])||local[k]<f->support.min[k]||local[k]>f->support.max[k])return "field_out_of_support";
    for(unsigned i=0;i<f->solid_count;i++){int inside=1;for(unsigned k=0;k<3;k++)inside&=local[k]>=f->solids[i].min[k]&&local[k]<=f->solids[i].max[k];if(inside)return "field_solid";}
    if(f->grid.enabled){error=ps_grid_sample(f,tick,fraction,local,base);if(error)return error;ps_field_rotate(f,base,out);return NULL;}
    for(unsigned k=0;k<3;k++)for(unsigned j=0;j<3;j++)base[k]+=f->gradient[k][j]*local[j];ps_field_rotate(f,base,out);return NULL;
}
double ps_drag_tau(const PsField *f,const PsParticle *p){return p->mass/(18.8495559215387594308*f->viscosity*p->radius);}
const char *ps_field_particle(const PsField *f,const PsParticle *p,uint64_t tick){
    if(!f->enabled)return NULL;
    double tau=ps_drag_tau(f,p),u[3];if(!isfinite(tau)||tau<1e-12||tau>1e12)return "drag_relaxation_range";
    const char *error=ps_field_sample(f,tick,0,p->x,u);if(error)return error;
    if(p->deposited)return NULL;
    double d=0;for(unsigned k=0;k<3;k++)d+=(u[k]-p->v[k])*(u[k]-p->v[k]);
    return f->density*(2*p->radius)*sqrt(d)/f->viscosity<=0.1?NULL:"drag_reynolds";
}
