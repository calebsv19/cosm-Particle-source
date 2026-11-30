/* Normal reaction acceleration comes from the existing immutable Ball solver.
 * The virtual 1ms gravity kick is never committed as a physical impulse. */
#include "event.h"
#include "rest_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
unsigned ps_event_slot(unsigned a,unsigned b,unsigned plane,unsigned n,unsigned planes){
    if(plane<PS_PLANE_CAP)return n*(n-1)/2+a*planes+plane;
    if(a>b){unsigned t=a;a=b;b=t;}return a*(2*n-a-1)/2+b-a-1;
}
const char *ps_event_support(const PsParticle *bodies,unsigned count,const PsWorld *world,unsigned budget,double acceleration[3],PsEventDiagnostics *diag){
    memcpy(acceleration,world->gravity,3*sizeof(double));
    if(!count||(world->gravity[0]==0&&world->gravity[1]==0&&world->gravity[2]==0))return NULL;
    PsRestWork *w=calloc(1,sizeof(*w));if(!w)return "event_allocation";
    PsContactBody input[PS_REST_BODY_CAP];for(unsigned i=0;i<count;i++){input[i].sphere=bodies[i];memcpy(input[i].omega,bodies[i].omega,sizeof(input[i].omega));memcpy(input[i].orientation,bodies[i].orientation,sizeof(input[i].orientation));}
    PsRestPolicy policy={0,0,1,PS_REST_CONSTRAINT_CAP};
    const char *e=ps_rest_initialize(w,input,count,world);
    if(!e)e=ps_rest_assemble_support(w,input,world,&policy);
    if(!e&&w->result.constraint_count){
        if(diag->sweeps==budget)e="event_support_budget";
        else{
            BallRigid3DConvexPreparedManifold *group[PS_REST_CONSTRAINT_CAP];for(unsigned i=0;i<w->result.constraint_count;i++)group[i]=&w->constraints[i].prepared;
            diag->sweeps++;
            if(!ball_rigid3d_convex_manifold_solver_solve_coupled_points(group,w->result.constraint_count))e="event_support_solve";
            if(!e)e=ps_rest_residuals(w);
            if(!e)for(unsigned i=0;i<w->result.constraint_count;i++){
                BallRigid3DConvexManifoldSolverResult result;
                if(!ball_rigid3d_convex_manifold_solver_finish(group[i],&result)){e="event_support_finish";break;}
                PsRestWorkConstraint *c=&w->constraints[i];
                if(c->prepared.points[0].accumulated_impulse>0)diag->active[ps_event_slot(w->keys.slots[c->a].source_index,c->plane<PS_PLANE_CAP?0:w->keys.slots[c->b].source_index,c->plane,count,world->plane_count)]=1;
            }
            diag->residual=fmax(diag->residual,w->result.normal_residual);
            if(!e&&w->result.active_constraints){
                for(unsigned slot=0;slot<count;slot++){
                    unsigned i=w->keys.slots[slot].source_index;BallRigidBody3D *b=&w->bodies[slot];const double v[]={b->velocity_mps.x,b->velocity_mps.y,b->velocity_mps.z};
                    for(unsigned k=0;k<3;k++){
                        double a=(v[k]-input[i].sphere.v[k])/PS_REST_DT;
                        if(!isfinite(a)){e="event_support_acceleration";break;}
                        if(slot==0)acceleration[k]=a;
                        else if(fabs(a-acceleration[k])>1e-10){e="event_nonuniform_acceleration";break;}
                    }
                    if(e)break;
                }
            }
        }
    }
    free(w);return e;
}
