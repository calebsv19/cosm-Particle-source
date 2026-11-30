#include "field.h"
#include <math.h>
void ps_drag_flight(PsParticle *p,const double g[3],const double u[3],double tau,double h){
    if(h==0)return;
    double z=h/tau,q=-expm1(-z),b=z<1e-3?h*z*(0.5+z*(-1.0/6+z*(1.0/24+z*(-1.0/120+z/720)))):h-tau*q;
    for(unsigned k=0;k<3;k++){double d=u[k]+g[k]*tau-p->v[k];p->x[k]+=p->v[k]*h+d*b;p->v[k]+=d*q;}
}
