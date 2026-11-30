#include "particles.h"
#include <math.h>
double ps_boundary_hit_time(double gap,double vn,double gn,double left,double tolerance) {
    double best=INFINITY;
    if(gn==0) {
        if(vn<0){double t=-gap/vn;if(t>=0&&t<=left+tolerance)best=fmin(t,left);}return best;
    }
    double d=vn*vn-2*gn*gap;if(d<0)return best;
    double q=-0.5*(vn+copysign(sqrt(d),vn)),a=0.5*gn;
    double roots[2]={q/a,q?gap/q:0};
    for(unsigned i=0;i<2;i++) {
        double t=roots[i];if(isfinite(t)&&t>=0&&t<=left+tolerance&&vn+gn*t<0&&t<best)best=fmin(t,left);
    }
    return best;
}
