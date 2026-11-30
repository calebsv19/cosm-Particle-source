#include "particles.h"
/* Existing ballistic arithmetic shared by fixed-plane and pair event owners. */
void ps_gravity_flight(PsParticle *p,const double a[3],double t){
    for(unsigned k=0;k<3;k++){p->x[k]+=(p->v[k]+0.5*a[k]*t)*t;p->v[k]+=a[k]*t;}
}
