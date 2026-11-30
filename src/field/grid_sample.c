#include "grid.h"
#include <math.h>
#include <float.h>
void ps_grid_cell(const PsGrid *g,unsigned sample,unsigned q,double out[3]){
    unsigned strides[3]={1,g->n[0],g->n[0]*g->n[1]};
    for(unsigned a=0;a<3;a++){unsigned c=q/strides[a]%g->n[a],plus=c+1<g->n[a]?q+strides[a]:q-(g->n[a]-1)*strides[a];out[a]=.5*(g->faces[sample][q][a]+g->faces[sample][plus][a]);}
}
static const char *bracket(const PsField *f,uint64_t tick,double fraction,unsigned *i,double *q){
    double unused[3];const char *e=ps_field_base(f,tick,fraction,unused);if(e)return e;
    *i=0;while(*i+1<f->count&&f->knots[*i+1].ticks<=tick)(*i)++;
    *q=f->policy==3&&*i+1<f->count?((double)(tick-f->knots[*i].ticks)+fraction)/(double)(f->knots[*i+1].ticks-f->knots[*i].ticks):0;return NULL;
}
const char *ps_grid_sample(const PsField *f,uint64_t tick,double fraction,const double local[3],double out[3]){
    const PsGrid *g=&f->grid;unsigned q=0,stride=1,i;double alpha;
    const char *error=bracket(f,tick,fraction,&i,&alpha);if(error)return error;
    for(unsigned k=0;k<3;k++){if(!isfinite(local[k])||local[k]<0||local[k]>g->length[k])return "field_out_of_support";
        unsigned c=(unsigned)floor(local[k]*g->n[k]/g->length[k]);if(c==g->n[k])c--;q+=c*stride;stride*=g->n[k];}
    double a[3],b[3];ps_grid_cell(g,i,q,a);if(alpha)ps_grid_cell(g,i+1,q,b);
    for(unsigned k=0;k<3;k++)out[k]=a[k]+(alpha?alpha*(b[k]-a[k]):0);return NULL;
}
const char *ps_grid_bounds(const PsField *f,uint64_t tick,double start,double end,double lo[3],double hi[3]){
    const PsGrid *g=&f->grid;double ticks[2]={start*f->rate,end*f->rate};unsigned first=0,last=0;
    for(unsigned side=0;side<2;side++){double t=ticks[side],nearest=round(t);if(fabs(t-nearest)<=64*DBL_EPSILON*fmax(1,t))t=nearest;double whole=floor(t),alpha;unsigned i;const char *e=bracket(f,tick+(uint64_t)whole,t-whole,&i,&alpha);if(e)return e;if(side==0)first=i;else last=i+(alpha>0);}
    for(unsigned k=0;k<3;k++){lo[k]=INFINITY;hi[k]=-INFINITY;for(unsigned i=first;i<=last;i++){lo[k]=fmin(lo[k],g->low[i][k]);hi[k]=fmax(hi[k],g->high[i][k]);}}return NULL;
}
