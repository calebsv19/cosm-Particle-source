/* Local engineering capture: native producer code, no producer source writes.
 * Observation wrapper borrows its own unforced transient; never copies owners. */
#include "app/cfd_3d_session.h"
#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static struct json_object *get(struct json_object *o,const char *k){struct json_object *v=NULL;json_object_object_get_ex(o,k,&v);return v;}
static struct json_object *array(const double *v,int n){struct json_object *a=json_object_new_array();for(int k=0;k<n;k++)json_object_array_add(a,json_object_new_double(v[k]));return a;}
static struct json_object *capture(Cfd3dSession *s,int step,int rate){
    CfdPeriodic3d *p=&s->transient;double saved[1536];assert(p->grid.count<=512);size_t bytes=(size_t)3*p->grid.count*sizeof(double);memcpy(saved,p->velocity,bytes);double t=p->time;
    assert(fabs(t-(double)step/rate)<=256*DBL_EPSILON*fmax(1,t));
    s->grid=p->grid;s->time=t;s->ready=true;s->observed=true;
    struct json_object *snapshot=json_object_new_object();cfd_3d_session_snapshot(s,snapshot,true);
    struct json_object *req=json_object_new_object(),*points=json_object_new_array();
    json_object_object_add(req,"plane",json_object_new_string("XY"));json_object_object_add(req,"resolution",json_object_new_int(8));
    double probes[5][3]={{.31,.61,.91},{1.99,1.99,1.99},{0,0,0},{2,2,2},{1.2,.8,.4}};
    for(int i=0;i<5;i++)json_object_array_add(points,array(probes[i],3));json_object_object_add(req,"points",points);
    struct json_object *sample=cfd_3d_session_sample(s,req),*row=json_object_new_object();
    json_object_object_add(row,"ticks",json_object_new_int(step));json_object_object_add(row,"residual",json_object_new_double(p->true_residual));json_object_object_add(row,"divergence",json_object_new_double(p->max_divergence));
    json_object_object_add(row,"fields",json_object_get(get(snapshot,"cartesian_fields")));json_object_object_add(row,"probes",json_object_get(get(sample,"probes")));
    assert(!memcmp(saved,p->velocity,bytes)&&p->time==t&&p->steps==step);json_object_put(snapshot);json_object_put(req);json_object_put(sample);return row;
}
int main(int argc,char **argv){
    assert(argc==5||argc==6);int n=atoi(argv[1]),rate=atoi(argv[2]),steps=atoi(argv[4]);int uniform=!strcmp(argv[3],"constant");
    assert(n>=4&&n<=8&&rate>=10&&rate<=1000&&steps>=2&&steps<=200&&steps%2==0);
    Cfd3dSession s={0};s.memory.limit_bytes=32u*1024u*1024u;CfdMemoryBudget *previous=cfd_memory_scope(&s.memory);
    int counts[3]={n,n,n};double length[3]={2,2,2};CfdCartesian3d grid;assert(cfd_cartesian3d_init(&grid,counts,length));
    double initial[1536]={0};for(int q=0;q<grid.count;q++)for(int a=0;a<3;a++){
        double x[3];cfd_cartesian3d_position(&grid,q,a,x);initial[a*grid.count+q]=uniform?(a==0?.1:a==1?.02:0):(a==0?.02*sin(3.14159265358979323846*x[1]):0);
    }
    s.rho=1;s.mu=.05;s.dt=1.0/rate;assert(cfd_periodic3d_init_unforced(&s.transient,counts,length,s.rho,s.mu,s.dt,initial,(size_t)3*grid.count));
    struct json_object *out=json_object_new_object(),*history=json_object_new_array();json_object_array_add(history,capture(&s,0,rate));
    for(int i=1;i<=steps;i++){
        assert(cfd_periodic3d_step(&s.transient)&&!s.transient.failed&&s.transient.true_residual<=1e-11&&s.transient.max_divergence<1e-8);
        if(!uniform&&((argc==6?(i==steps/3||i==2*steps/3||i==steps):(i==steps/2||i==steps))))json_object_array_add(history,capture(&s,i,rate));
    }
    if(uniform)for(int q=0;q<3*grid.count;q++)assert(fabs(s.transient.velocity[q]-initial[q])<1e-12);
    json_object_object_add(out,"capture_schema",json_object_new_string("particle_sim_native_periodic_capture_v1"));json_object_object_add(out,"n",json_object_new_int(n));json_object_object_add(out,"rate",json_object_new_int(rate));json_object_object_add(out,"kind",json_object_new_string(argv[3]));json_object_object_add(out,"history",history);json_object_object_add(out,"peak_owned_bytes",json_object_new_int64((int64_t)s.memory.peak_bytes));
    puts(json_object_to_json_string_ext(out,JSON_C_TO_STRING_PLAIN));json_object_put(out);cfd_periodic3d_destroy(&s.transient);assert(s.memory.live_bytes==0);cfd_memory_scope(previous);return 0;
}
