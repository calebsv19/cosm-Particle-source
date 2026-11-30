/* Test-only introspection of exact production stages; never linked into the app. */
#include "../src/contact/rest.c"
#include <assert.h>
#include <stdio.h>
static void vjson(BallCollisionVec3 v){printf("[%.17g,%.17g,%.17g]",v.x,v.y,v.z);}
int main(void){
 const char *names[]={"original","storage_permutation","id_relabel","rotate_z_90","mu_0p4","mass_0p001","mass_1000","wall_supported_mu0"};
 for(unsigned case_id=0;case_id<8;case_id++){
  double r=.125,m=case_id==5?.001:case_id==6?1000:1;
  double xyz[4][3]={{-r,-r/sqrt(3),r},{r,-r/sqrt(3),r},{0,2*r/sqrt(3),r},{0,0,r+sqrt(8./3)*r}};
  PsContactBody b[4]={0};PsWorld world={0};world.enabled=1;world.gravity[2]=-9.81;world.plane_count=1;world.planes[0]=(PsPlane){.id=1,.normal={0,0,1}};
  for(unsigned k=0;k<3;k++){world.min[k]=-2;world.max[k]=2;}
  for(unsigned j=0;j<4;j++){b[j].sphere=(PsParticle){.id=j+1,.material=1,.mass=m,.radius=r};b[j].orientation[0]=1;memcpy(b[j].sphere.x,xyz[j],sizeof(xyz[j]));}
  if(case_id==1){PsContactBody t=b[0];b[0]=b[3];b[3]=t;}
  if(case_id==2){b[0].sphere.id=40;b[1].sphere.id=10;b[2].sphere.id=30;b[3].sphere.id=20;}
  if(case_id==3)for(unsigned j=0;j<4;j++){b[j].sphere.x[0]=-xyz[j][1];b[j].sphere.x[1]=xyz[j][0];}
  if(case_id==7)for(unsigned j=0;j<3;j++){double len=hypot(xyz[j][0],xyz[j][1]);world.planes[world.plane_count++]=(PsPlane){.id=j+2,.normal={-xyz[j][0]/len,-xyz[j][1]/len,0},.offset=-len-r};}
  PsRestPolicy policy={0,case_id==4?.4:case_id==7?0:.7,64,76};
  PsRestStep output;memset(&output,0xa5,sizeof(output));unsigned char saved[sizeof(output)];memcpy(saved,&output,sizeof(output));
  const char *e=ps_contact_constrained_step(b,4,&world,&policy,&output);assert(!e||!memcmp(saved,&output,sizeof(output)));
  PsRestWork *w=calloc(1,sizeof(*w));assert(w);assert(!initialize(w,b,4,&world));assert(!ps_rest_assemble(w,b,&world,&policy));
  printf("{\"case\":\"%s\",\"public_error\":\"%s\",\"atomic_refusal\":%s,\"mass\":%.17g,\"mu\":%.17g,\"sweeps\":[",names[case_id],e?e:"none",e?"true":"false",m,policy.friction);
  unsigned emitted=0;
  for(unsigned s=1;s<=64;s++){
   for(unsigned j=0;j<w->result.constraint_count;j++)assert(ball_rigid3d_convex_manifold_solver_iterate(&w->constraints[j].prepared));
   if(s&(s-1))continue;
   printf("%s{\"sweep\":%u,\"bodies\":[",emitted++?",":"",s);
   for(unsigned j=0;j<4;j++){BallRigidBody3D *a=&w->bodies[j];printf("%s{\"source\":%u,\"v\":",j?",":"",w->keys.slots[j].source_index);vjson(a->velocity_mps);printf(",\"omega\":");vjson(a->angular_velocity_radps);printf("}");}
   printf("],\"constraints\":[");
   for(unsigned j=0;j<w->result.constraint_count;j++){
    PsRestWorkConstraint *c=&w->constraints[j];BallRigid3DConvexPreparedManifold *p=&c->prepared;BallRigid3DConvexPreparedPoint *x=&p->points[0];
    printf("%s{\"slot\":%u,\"a\":%u,\"b\":%u,\"plane\":%u,\"gap\":%.17g,\"lambda\":%.17g,\"target\":%.17g,\"effective_mass\":%.17g,\"k\":[%.17g,%.17g,%.17g],\"friction\":%s,\"n\":",j?",":"",j,c->a,c->b,c->plane,c->gap,x->accumulated_impulse,x->target_closing_speed,x->effective_mass,x->tangent_k11,x->tangent_k12,x->tangent_k22,p->config.enable_friction?"true":"false");
    vjson(p->normal_from_a_to_b);printf(",\"ra\":");vjson(x->r_a);printf(",\"rb\":");vjson(x->r_b);printf(",\"t1\":");vjson(x->tangent_1);printf(",\"t2\":");vjson(x->tangent_2);printf(",\"tangent\":");vjson(x->accumulated_tangent_impulse);printf("}");
   }printf("]}");
  }
  const char *res=ps_rest_residuals(w);assert((!e&&!res)||(e&&res&&!strcmp(e,res)));printf("],\"stage_error\":\"%s\"}\n",res?res:"none");free(w);
 }
 return 0;
}
