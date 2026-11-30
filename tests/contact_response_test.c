#include "../src/contact/step.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"FAIL line%d %s\n",__LINE__,#x);exit(1);}}while(0)
static int near(double a,double b){return isfinite(a)&&isfinite(b)&&fabs(a-b)<=1e-8*fmax(1,fmax(fabs(a),fabs(b)));}
static PsParticle particle(uint64_t id,double x,double vx){PsParticle p={0};p.id=id;p.mass=1;p.radius=.125;p.x[0]=x;p.v[0]=vx;return p;}
static PsWorld world(void){PsWorld w={0};w.enabled=1;for(unsigned k=0;k<3;k++){w.min[k]=-1000;w.max[k]=1000;}return w;}
static PsContactPolicy policy(void){return (PsContactPolicy){1,2016,2016,256,64};}
static void advance(const PsParticle *b,unsigned n,PsWorld *w,double dt,PsContactPolicy *p,PsContactStep *out){const char *e=ps_contact_advance(b,n,w,dt,p,out);if(e){fprintf(stderr,"unexpected advance error: %s\n",e);exit(1);}checks++;}
static void refused(const PsParticle *b,unsigned n,PsWorld *w,double dt,PsContactPolicy *p,const char *want){
    PsContactStep s;memset(&s,0xa5,sizeof s);unsigned char saved[sizeof s];memcpy(saved,&s,sizeof s);
    const char *e=ps_contact_advance(b,n,w,dt,p,&s);CHECK(e!=NULL);if(want){if(strcmp(e,want)){fprintf(stderr,"wanted %s got %s\n",want,e);exit(1);}checks++;}CHECK(!memcmp(saved,&s,sizeof s));
}
static void primitive_references(void){
    const double masses[]={.25,1,4},es[]={0,.25,1},normals[][3]={{1,0,0},{0,1,0},{0,0,1},{.6,.8,0}};
    for(unsigned axis=0;axis<4;axis++)for(unsigned ia=0;ia<3;ia++)for(unsigned ib=0;ib<3;ib++)for(unsigned ie=0;ie<3;ie++){
        PsParticle a=particle(UINT64_C(4294967297),0,0),b=particle(UINT64_MAX,0,0);a.mass=masses[ia];b.mass=masses[ib];
        const double *n=normals[axis];for(unsigned k=0;k<3;k++){b.x[k]=.25*n[k];a.v[k]=2*n[k];b.v[k]=-n[k];}
        double e=es[ie],loss=-1,ua=(2*a.mass-b.mass-3*e*b.mass)/(a.mass+b.mass),ub=(2*a.mass-b.mass+3*e*a.mass)/(a.mass+b.mass);
        const char *error=ps_contact_pair_response(&a,&b,e,&loss);if(error){fprintf(stderr,"adapter reference %u/%u/%u/%u %s\n",axis,ia,ib,ie,error);exit(1);}checks++;
        for(unsigned k=0;k<3;k++){CHECK(near(a.v[k],ua*n[k]));CHECK(near(b.v[k],ub*n[k]));}
        CHECK(near(loss,.5*a.mass*b.mass/(a.mass+b.mass)*(1-e*e)*9));
    }
    PsParticle a=particle(1,0,2),b=particle(2,.25,-1),saved_a=a,saved_b=b;double loss=123;
    CHECK(ps_contact_pair_response(&a,&b,NAN,&loss)!=NULL);CHECK(!memcmp(&a,&saved_a,sizeof a)&&!memcmp(&b,&saved_b,sizeof b)&&loss==123);
    b.x[0]=NAN;saved_b=b;CHECK(ps_contact_pair_response(&a,&b,1,&loss)!=NULL);CHECK(!memcmp(&a,&saved_a,sizeof a)&&!memcmp(&b,&saved_b,sizeof b)&&loss==123);
}
static void times(void){
    PsParticle a=particle(1,0,0),b=particle(2,.05,-100);a.radius=b.radius=.001;PsContactTime t;
    CHECK(!ps_contact_pair_time(&a,&b,.001,64,&t));CHECK(t.hit&&t.lo<=.00048&&t.hi>=.00048&&t.hi-t.lo<=PS_CONTACT_TIME_TOL);
    CHECK(ps_contact_pair_time(&a,&b,.001,0,&t)!=NULL);
    b.x[1]=.003;CHECK(!ps_contact_pair_time(&a,&b,.001,64,&t));CHECK(!t.hit);
    b.x[1]=.002;CHECK(ps_contact_pair_time(&a,&b,.001,64,&t)!=NULL); /* unresolved tangent refuses */
    b=particle(2,.5,-1);a=particle(1,0,0);CHECK(!ps_contact_pair_time(&a,&b,.001,64,&t));CHECK(!t.hit);
    b.x[0]=.25;CHECK(!ps_contact_pair_time(&a,&b,.001,64,&t));CHECK(t.hit&&t.hi==0);
    b.v[0]=1;CHECK(!ps_contact_pair_time(&a,&b,.001,64,&t));CHECK(!t.hit);
}
static void runs(void){
    PsWorld w=world();PsContactPolicy p=policy();PsContactStep out;
    const double masses[]={.25,1,4},es[]={0,.5,1};
    for(unsigned ia=0;ia<3;ia++)for(unsigned ib=0;ib<3;ib++)for(unsigned ie=0;ie<3;ie++){
        PsParticle b[2]={particle(1,0,2),particle(UINT64_MAX,.2505,-1)};b[0].mass=masses[ia];b[1].mass=masses[ib];p.restitution=es[ie];w.gravity[2]=-9.81;
        PsParticle saved[2];memcpy(saved,b,sizeof b);advance(b,2,&w,.001,&p,&out);
        CHECK(!memcmp(saved,b,sizeof b));CHECK(out.pair_impacts==1&&out.events==1&&out.groups==1);
        double ma=b[0].mass,mb=b[1].mass,e=p.restitution,ua=(2*ma-mb-3*e*mb)/(ma+mb),ub=(2*ma-mb+3*e*ma)/(ma+mb),time=.0005/3;
        CHECK(near(out.bodies[0].v[0],ua)&&near(out.bodies[1].v[0],ub));
        CHECK(near(out.bodies[0].x[0],2*time+ua*(.001-time)));
        CHECK(near(out.bodies[1].x[0],.2505-time+ub*(.001-time)));
        CHECK(near(out.pair_loss,.5*ma*mb/(ma+mb)*(1-e*e)*9));
        CHECK(near(out.bodies[0].x[2],-.5*9.81e-6)&&near(out.bodies[0].v[2],-.00981));
        CHECK(out.event[0].a==1&&out.event[0].b==UINT64_MAX&&out.event[0].time_lo<=time&&out.event[0].time_hi>=time);
        CHECK(out.max_time_width<=4*PS_CONTACT_TIME_TOL);
        PsParticle reversed[2]={b[1],b[0]};PsContactStep reverse;advance(reversed,2,&w,.001,&p,&reverse);
        CHECK(near(reverse.bodies[1].x[0],out.bodies[0].x[0])&&near(reverse.bodies[0].x[0],out.bodies[1].x[0]));
    }
    w=world();p=policy();PsParticle crossing[2]={particle(1,0,0),particle(2,.05,-100)};crossing[0].radius=crossing[1].radius=.001;
    advance(crossing,2,&w,.001,&p,&out);CHECK(out.pair_impacts==1&&near(out.bodies[0].v[0],-100)&&near(out.bodies[1].v[0],0));
    /* Multiple events and rediscovery: A hits B, then B hits C. */
    PsParticle chain[3]={particle(1,0,2),particle(2,.2505,0),particle(3,.501,0)};
    advance(chain,3,&w,.001,&p,&out);CHECK(out.events==2&&out.pair_impacts==2&&near(out.bodies[2].v[0],2));
    p.event_budget=1;refused(chain,3,&w,.001,&p,"contact_event_budget");p=policy();
    /* Simultaneous independent groups succeed; shared-body groups refuse. */
    PsParticle disjoint[4]={particle(1,0,2),particle(2,.2505,0),particle(3,0,2),particle(4,.2505,0)};disjoint[2].x[1]=disjoint[3].x[1]=1;
    advance(disjoint,4,&w,.001,&p,&out);CHECK(out.events==2&&out.groups==1);
    PsParticle permutation[4]={disjoint[3],disjoint[1],disjoint[2],disjoint[0]};PsContactStep permuted;advance(permutation,4,&w,.001,&p,&permuted);
    CHECK(permuted.events==out.events);for(unsigned i=0;i<out.events;i++)CHECK(permuted.event[i].a==out.event[i].a&&permuted.event[i].b==out.event[i].b);
    PsParticle tied[3]={particle(1,0,1),particle(2,.25,0),particle(3,.5,-1)};
    refused(tied,3,&w,.001,&p,"contact_simultaneous_shared_body");
    p.root_budget=0;refused(crossing,2,&w,.001,&p,"contact_root_budget");p=policy();
    p.event_budget=0;refused(crossing,2,&w,.001,&p,"contact_event_budget");p=policy();
    p.candidate_capacity=0;refused(crossing,2,&w,.001,&p,"candidate_capacity");p=policy();
    p.contact_capacity=0;refused(crossing,2,&w,.001,&p,"contact_work_capacity");p=policy();
    crossing[1].x[0]=0;refused(crossing,2,&w,.001,&p,"contact_initial_overlap");
    advance(NULL,0,&w,.001,&p,&out);CHECK(out.count==0&&out.events==0);
}
static void planes(void){
    PsWorld w=world();w.plane_count=1;w.planes[0].id=7;w.planes[0].normal[0]=1;w.planes[0].restitution=1;
    PsContactPolicy p=policy();PsContactStep out;
    PsParticle b[2]={particle(1,.12525,-2),particle(2,.37575,0)};
    advance(b,2,&w,.001,&p,&out);CHECK(out.plane_impacts==1&&out.pair_impacts==1&&out.events==2);
    CHECK(out.event[0].plane_id==7&&out.event[1].b==2&&near(out.bodies[1].v[0],2));
    /* Existing plane owner parity for an isolated restitution impact. */
    PsParticle alone=particle(1,.12525,-2),reference=alone;PsParticles *ledger=calloc(1,sizeof *ledger);CHECK(ledger!=NULL);
    w.planes[0].restitution=.5;w.gravity[0]=-9.81;advance(&alone,1,&w,.001,&p,&out);
    CHECK(!ps_boundary_advance(&reference,&w,.001,ledger));CHECK(near(reference.x[0],out.bodies[0].x[0])&&near(reference.v[0],out.bodies[0].v[0]));CHECK(near(ledger->impact_loss,out.plane_loss));free(ledger);
    w.gravity[0]=-1;w.planes[0].restitution=0;alone=particle(1,.12525,-2);refused(&alone,1,&w,.001,&p,"contact_rest_unsupported");
    alone=particle(1,.125,0);refused(&alone,1,&w,.001,&p,"contact_rest_unsupported");w.gravity[0]=0;
    w.planes[0].collector[0]='x';refused(&alone,1,&w,.001,&p,"contact_plane");w.planes[0].collector[0]=0;
    w.field.enabled=1;refused(&alone,1,&w,.001,&p,"contact_world");w.field.enabled=0;
    w.plane_count=2;w.planes[1]=w.planes[0];w.planes[1].id=8;w.planes[1].normal[0]=0;w.planes[1].normal[1]=1;
    alone=particle(1,.125,-1);alone.x[1]=.125;alone.v[1]=-1;refused(&alone,1,&w,.001,&p,"contact_simultaneous_shared_body");
}
static void extra_cases(void){
    PsWorld w=world();PsContactPolicy p=policy();PsContactStep out;
    PsParticle oblique[2]={particle(1,0,2),particle(2,.2506,-1)};
    oblique[0].mass=2;oblique[1].mass=3;oblique[0].v[1]=.7;oblique[1].v[1]=-.3;oblique[1].x[1]=.0002;p.restitution=.5;
    advance(oblique,2,&w,.001,&p,&out);
    CHECK(out.events==1&&near(out.bodies[0].v[0],-.7)&&near(out.bodies[1].v[0],.8));
    CHECK(near(out.bodies[0].v[1],.7)&&near(out.bodies[1].v[1],-.3)&&near(out.pair_loss,4.05));
    /* Two native advances resume from copied state, no hidden warm-start cache. */
    PsContactStep first,second;advance(oblique,2,&w,.0004,&p,&first);advance(first.bodies,2,&w,.0006,&p,&second);
    for(unsigned i=0;i<2;i++)for(unsigned k=0;k<3;k++){CHECK(near(second.bodies[i].x[k],out.bodies[i].x[k]));CHECK(near(second.bodies[i].v[k],out.bodies[i].v[k]));}
    CHECK(near(first.pair_loss+second.pair_loss,out.pair_loss));
    p=policy();w.plane_count=1;w.planes[0].id=9;w.planes[0].normal[0]=1;w.planes[0].restitution=1;
    PsParticle reversed[2]={particle(1,.12575,0),particle(2,.37625,-2)};
    advance(reversed,2,&w,.0009,&p,&out);CHECK(out.events==2&&out.event[0].b==2&&out.event[1].plane_id==9);
    /* Upward acceleration: gap crosses and reenters despite positive endpoints. */
    PsParticle arc=particle(1,.125005,-.05);w.gravity[0]=100;advance(&arc,1,&w,.001,&p,&out);CHECK(out.plane_impacts==1&&out.bodies[0].v[0]>0);
    /* Departing a touching plane may turn and return within this segment. */
    arc=particle(1,.125,.02);w.gravity[0]=-100;advance(&arc,1,&w,.001,&p,&out);CHECK(out.plane_impacts==2);
    w.gravity[0]=0;w.plane_count=2;w.planes[1]=w.planes[0];w.planes[1].id=10;w.planes[1].normal[0]=-1;w.planes[1].offset=-.25001;
    PsParticle rapid=particle(1,.125005,100);p.event_budget=2;refused(&rapid,1,&w,.001,&p,"contact_event_budget");
    w=world();p=policy();PsParticle horizon[2]={particle(1,0,0),particle(2,.25+1./1024,-1)};
    refused(horizon,2,&w,1./1024,&p,"contact_root_unresolved"); /* honest endpoint uncertainty */
    PsParticle a=particle(1,0,100),b=particle(2,.25,-100);a.mass=1000;b.mass=.001;PsParticle sa=a,sb=b;double loss=17;
    CHECK(ps_contact_pair_response(&a,&b,1,&loss)!=NULL);CHECK(!memcmp(&a,&sa,sizeof a)&&!memcmp(&b,&sb,sizeof b)&&loss==17);
    PsParticle many[64];for(unsigned i=0;i<64;i++)many[i]=particle(UINT64_MAX-i,(double)i*.5,0);
    advance(many,64,&w,.001,&p,&out);CHECK(out.count==64&&out.events==0);
    p.root_budget=65;refused(many,64,&w,.001,&p,"contact_policy");p=policy();
    p.event_budget=257;refused(many,64,&w,.001,&p,"contact_policy");p=policy();
    p.restitution=NAN;refused(many,64,&w,.001,&p,"contact_policy");p=policy();
    refused(many,65,&w,.001,&p,"contact_body_capacity");
    w.plane_count=1;w.planes[0].id=1;w.planes[0].normal[0]=1;w.planes[0].restitution=1;
    PsParticle tie[2]={particle(1,.125,-1),particle(2,.375,-2)};
    refused(tie,2,&w,.001,&p,"contact_simultaneous_shared_body");
}
int main(void){primitive_references();times();runs();planes();extra_cases();printf("PASS P4c: %u checks; immutable Ball seam, bracket timing, pair/plane events, conservation, rollback\n",checks);return 0;}
