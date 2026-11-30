/* Diagnosis only: include unchanged production stages; never linked into the app. */
#include "../src/contact/rest.c"
#include "../src/document/schema.h"
#include "../src/experiment/store.h"
#include <assert.h>
#include <stdio.h>
static void vector_json(const double *v,unsigned n){putchar('[');for(unsigned i=0;i<n;i++)printf("%s%.17g",i?",":"",v[i]);putchar(']');}
static void body_json(const PsContactBody *p){printf("{\"id\":\"%llu\",\"mass\":%.17g,\"radius\":%.17g,\"position\":",(unsigned long long)p->sphere.id,p->sphere.mass,p->sphere.radius);vector_json(p->sphere.x,3);printf(",\"velocity\":");vector_json(p->sphere.v,3);printf(",\"omega\":");vector_json(p->omega,3);printf(",\"orientation\":");vector_json(p->orientation,4);putchar('}');}
static void bodies_json(const PsContactBody *p,unsigned n){putchar('[');for(unsigned i=0;i<n;i++){if(i)putchar(',');body_json(p+i);}putchar(']');}
static void trace(const PsContactBody *input,unsigned n,const PsWorld *world,const PsRestPolicy *policy,unsigned long long step){
 PsRestWork *w=calloc(1,sizeof(*w));assert(w);const char *e=initialize(w,input,n,world),*stage="initialize";
 if(!e){stage="assemble";e=ps_rest_assemble(w,input,world,policy);}
 if(!e){BallRigid3DConvexPreparedManifold *group[PS_REST_CONSTRAINT_CAP];for(unsigned i=0;i<w->result.constraint_count;i++)group[i]=&w->constraints[i].prepared;stage="solve";if(!ball_rigid3d_convex_manifold_solver_solve_coupled_points(group,w->result.constraint_count))e="rest_solve";}
 if(!e){stage="residuals";e=ps_rest_residuals(w);}
 if(!e){stage="donor_finish";for(unsigned i=0;i<w->result.constraint_count;i++){BallRigid3DConvexManifoldSolverResult result;if(!ball_rigid3d_convex_manifold_solver_finish(&w->constraints[i].prepared,&result)){e="rest_finish";break;}}}
 if(!e){stage="owner_finish";e=finish(w,input,world);}
 printf("{\"step\":\"%llu\",\"last_stage\":\"%s\",\"error\":\"%s\",\"normal_residual\":%.17g,\"tangent_residual\":%.17g,\"penetration\":%.17g,\"before\":",step,stage,e?e:"none",w->result.normal_residual,w->result.tangent_residual,w->result.penetration);bodies_json(input,n);printf(",\"staged_after\":");bodies_json(w->result.bodies,n);printf(",\"constraints\":[");
 for(unsigned i=0;i<w->result.constraint_count;i++){
  PsRestWorkConstraint *c=&w->constraints[i];const PsParticle *a=&w->result.bodies[w->keys.slots[c->a].source_index].sphere;double gap;
  if(c->plane<PS_PLANE_CAP)gap=ps_plane_gap(&world->planes[c->plane],a);else{const PsParticle *b=&w->result.bodies[w->keys.slots[c->b].source_index].sphere;double d=0;for(unsigned k=0;k<3;k++){double z=b->x[k]-a->x[k];d+=z*z;}gap=sqrt(d)-a->radius-b->radius;}
  printf("%s{\"a\":%u,\"b\":%u,\"plane\":%u,\"gap_before\":%.17g,\"gap_after\":%.17g,\"normal_impulse\":%.17g,\"target\":%.17g,\"closing_after\":%.17g}",i?",":"",c->a,c->b,c->plane,c->gap,gap,c->prepared.points[0].accumulated_impulse,c->prepared.points[0].target_closing_speed,w->result.constraints[i].closing_after);
 }
 PsParticle particles[PS_REST_BODY_CAP];for(unsigned i=0;i<n;i++)particles[i]=input[i].sphere;PsContactPolicy cp={policy->restitution,PS_CONTACT_PAIR_CAP,PS_CONTACT_PAIR_CAP,PS_CONTACT_EVENT_CAP,PS_CONTACT_ROOT_CAP};PsContactStep *ccd=calloc(1,sizeof(*ccd));assert(ccd);const char *ce=ps_contact_advance(particles,n,world,PS_REST_DT,&cp,ccd);
 printf("],\"native_p4c_comparison\":{\"error\":\"%s\",\"events\":%u,\"max_time_width\":%.17g,\"bodies\":[",ce?ce:"none",ccd->events,ccd->max_time_width);
 if(!ce)for(unsigned i=0;i<n;i++){PsContactBody b={.sphere=ccd->bodies[i],.orientation={1,0,0,0}};if(i)putchar(',');body_json(&b);}printf("],\"event_brackets\":[");if(!ce)for(unsigned i=0;i<ccd->events;i++)printf("%s[%.17g,%.17g]",i?",":"",ccd->event[i].time_lo,ccd->event[i].time_hi);printf("]}}");free(ccd);free(w);
}
int main(int argc,char **argv){
 assert(argc==2);char *raw=NULL;size_t length=0;assert(!ps_file_read(argv[1],&raw,&length));PsJson parsed;assert(ps_json_parse_physical(&parsed,raw,length,-1));PsExperiment *e=calloc(1,sizeof(*e));assert(e);const char *error=ps_experiment_admit(parsed.root,e);if(error)fprintf(stderr,"admission:%s\n",error);assert(!error);ps_json_close(&parsed);free(raw);
 unsigned n=e->physical.count;PsContactBody b[PS_REST_BODY_CAP]={0},saved[PS_REST_BODY_CAP];for(unsigned i=0;i<n;i++){b[i].sphere=e->physical.initial[i];memcpy(b[i].omega,b[i].sphere.omega,sizeof(b[i].omega));memcpy(b[i].orientation,b[i].sphere.orientation,sizeof(b[i].orientation));}
 PsRestPolicy policy={e->physical.world.contact.restitution,e->physical.world.contact.friction,e->physical.world.contact.sweeps,e->physical.world.contact.capacity};PsRestStep *out=malloc(sizeof(*out)),*poison=malloc(sizeof(*poison));assert(out&&poison);memset(poison,0xa5,sizeof(*poison));unsigned traces=0;unsigned long long completed=0,first_active=0;double nr=0,tr=0,pen=0,qe=0,work=0,loss=0,defect=0,energy_error=0,k0=0;
 for(unsigned i=0;i<n;i++){double v2=0,w2=0;for(unsigned j=0;j<3;j++){v2+=b[i].sphere.v[j]*b[i].sphere.v[j];w2+=b[i].omega[j]*b[i].omega[j];}k0+=.5*b[i].sphere.mass*v2+.2*b[i].sphere.mass*b[i].sphere.radius*b[i].sphere.radius*w2;}
 printf("{\"stage_traces\":[");
 for(;completed<e->total_steps;completed++){
  memcpy(saved,b,sizeof(b));memcpy(out,poison,sizeof(*out));error=ps_contact_constrained_step(b,n,&e->physical.world,&policy,out);assert(!memcmp(saved,b,sizeof(b)));
  if(error){assert(!memcmp(out,poison,sizeof(*out)));if(traces++)putchar(',');trace(b,n,&e->physical.world,&policy,completed+1);break;}
  if(out->active_constraints&&!first_active){first_active=completed+1;if(traces++)putchar(',');trace(b,n,&e->physical.world,&policy,completed+1);}
  nr=fmax(nr,out->normal_residual);tr=fmax(tr,out->tangent_residual);pen=fmax(pen,out->penetration);work+=out->gravity_position_work;loss+=out->dissipation;defect+=out->integration_defect;double k=0;
  for(unsigned i=0;i<n;i++){double v2=0,w2=0,q=0;for(unsigned j=0;j<3;j++){v2+=out->bodies[i].sphere.v[j]*out->bodies[i].sphere.v[j];w2+=out->bodies[i].omega[j]*out->bodies[i].omega[j];}for(unsigned j=0;j<4;j++)q+=out->bodies[i].orientation[j]*out->bodies[i].orientation[j];qe=fmax(qe,fabs(sqrt(q)-1));k+=.5*b[i].sphere.mass*v2+.2*b[i].sphere.mass*b[i].sphere.radius*b[i].sphere.radius*w2;}
  energy_error=fmax(energy_error,fabs(k-k0-work+loss-defect)/fmax(1,k+k0+fabs(work)+loss+fabs(defect)));assert(nr<=1e-8&&tr<=1e-8&&pen<=1e-9&&qe<=1e-10&&energy_error<=1e-8);memcpy(b,out->bodies,n*sizeof(*b));
 }
 printf("],\"completed_steps\":\"%llu\",\"failed_step\":\"%llu\",\"error\":\"%s\",\"first_active_step\":\"%llu\",\"input_and_refusal_output_preserved\":true,\"peak\":{\"normal_residual\":%.17g,\"tangent_residual\":%.17g,\"penetration\":%.17g,\"quaternion_error\":%.17g,\"scaled_energy_balance\":%.17g},\"bodies\":",completed,error?completed+1:0,error?error:"none",first_active,nr,tr,pen,qe,energy_error);bodies_json(b,n);printf("}\n");free(out);free(poison);free(e);return 0;
}
