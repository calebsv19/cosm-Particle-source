#include "sweep.h"
#include <math.h>
/* Outward interval arithmetic over the exact values of binary64 inputs.
 * Every subtraction, multiply and add is expanded by one representable value.
 * Relative uniform acceleration cancels, so the relative path is a segment.
 * An axis-separated segment cannot touch the Minkowski radius cube. This cube
 * deliberately contains the sphere: diagonal/temporal false positives remain. */
int ps_contact_swept_candidate(const PsParticle *a,const PsParticle *b,double dt){
    const double radius=nextafter(a->radius+b->radius,INFINITY);
    for(unsigned k=0;k<3;k++){
        const double x=b->x[k]-a->x[k],v=b->v[k]-a->v[k];
        const double lo=nextafter(x,-INFINITY),hi=nextafter(x,INFINITY);
        const double dlo=nextafter(nextafter(v,-INFINITY)*dt,-INFINITY);
        const double dhi=nextafter(nextafter(v,INFINITY)*dt,INFINITY);
        const double endlo=nextafter(lo+dlo,-INFINITY);
        const double endhi=nextafter(hi+dhi,INFINITY);
        if(fmin(lo,endlo)>radius || fmax(hi,endhi)<-radius)return 0;
    }
    return 1;
}
