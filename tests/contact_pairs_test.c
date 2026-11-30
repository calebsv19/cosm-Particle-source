#include "../src/contact/pairs.h"
#include <fenv.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned long checks,scenes;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"FAIL %d %s\n",__LINE__,#x);exit(1);}}while(0)
static PsParticle particle(uint64_t id,double x,double y,double z){
    PsParticle p={0};p.id=id;p.mass=1;p.radius=.125;p.x[0]=x;p.x[1]=y;p.x[2]=z;return p;
}
/* Independent exhaustive oracle on EXACT dyadic/integer fixtures. At dt=1/1024,
 * all relative starts, displacements and radii are exact integer units of1/1024.
 * No production sweep code, sorting or interval helper is reused. */
static int oracle(const PsParticle *a,const PsParticle *b,int sphere){
    long long x[3],d[3],rr=(long long)((a->radius+b->radius)*1024);
    long long xx=0,xd=0,dd=0;
    for(unsigned k=0;k<3;k++){
        x[k]=(long long)(b->x[k]*1024)-(long long)(a->x[k]*1024);
        d[k]=(long long)b->v[k]-(long long)a->v[k];
        long long end=x[k]+d[k],lo=x[k]<end?x[k]:end,hi=x[k]>end?x[k]:end;
        if(!sphere && (lo>rr || hi< -rr))return 0;
        xx+=x[k]*x[k];xd+=x[k]*d[k];dd+=d[k]*d[k];
    }
    if(!sphere)return 1;
    if(dd==0 || xd>=0)return xx<=rr*rr;
    if(-xd>=dd){long long sum=0;for(unsigned k=0;k<3;k++)sum+=(x[k]+d[k])*(x[k]+d[k]);return sum<=rr*rr;}
    return xx*dd-xd*xd<=rr*rr*dd; /* bounded fixtures keep products inside int64 */
}
static int has(const PsContactPairs *s,uint64_t a,uint64_t b){
    if(a>b){uint64_t t=a;a=b;b=t;}
    for(unsigned i=0;i<s->pair_count;i++)if(s->pairs[i].a==a&&s->pairs[i].b==b)return 1;
    return 0;
}
static void verify(const PsParticle *p,unsigned n){
    PsContactPairs result;CHECK(!ps_contact_pairs_discover(p,n,1./1024,PS_CONTACT_PAIR_CAP,PS_CONTACT_PAIR_CAP,&result));scenes++;
    CHECK(result.body_count==n&&result.pair_visits==n*(n? n-1:0)/2);
    for(unsigned i=0;i<n;i++){
        CHECK(result.slots[i].source_index<n&&p[result.slots[i].source_index].id==result.slots[i].id);
        if(i)CHECK(result.slots[i-1].id<result.slots[i].id);
    }
    unsigned expected=0;
    for(unsigned i=0;i<n;i++)for(unsigned j=i+1;j<n;j++){
        int want=oracle(&p[i],&p[j],0),found=has(&result,p[i].id,p[j].id);
        CHECK(found==want);expected+=(unsigned)want;
        CHECK(!oracle(&p[i],&p[j],1)||found);
    }
    CHECK(result.pair_count==expected);
    for(unsigned i=0;i<result.pair_count;i++){
        const PsContactPair *q=&result.pairs[i];
        CHECK(q->a<q->b&&q->slot_a>=1&&q->slot_b<=n&&q->slot_a<q->slot_b);
        CHECK(result.slots[q->slot_a-1].id==q->a&&result.slots[q->slot_b-1].id==q->b);
        if(i)CHECK(result.pairs[i-1].a<q->a || (result.pairs[i-1].a==q->a&&result.pairs[i-1].b<q->b));
    }
}
static uint32_t rng=0xa45109u;
static unsigned random_u(void){rng=rng*1664525u+1013904223u;return rng;}
static void oracle_scenes(void){
    PsParticle p[64];
    for(unsigned scene=0;scene<400;scene++){
        unsigned n=scene%65;
        for(unsigned i=0;i<n;i++){
            p[i]=particle(UINT64_MAX-i*UINT64_C(4294967297),0,0,0);
            p[i].radius=(1+(random_u()%8))*.125;
            for(unsigned k=0;k<3;k++){p[i].x[k]=((int)(random_u()%65)-32)*.125;p[i].v[k]=(int)(random_u()%201)-100;}
        }
        verify(p,n);
        for(unsigned i=0;i<n/2;i++){PsParticle t=p[i];p[i]=p[n-i-1];p[n-i-1]=t;}
        verify(p,n);
    }
}
static void refusal(PsParticle *p,unsigned n,double dt,unsigned cap,unsigned contacts,const char *error){
    struct {unsigned long long before;PsContactPairs output;unsigned long long after;} guarded;
    memset(&guarded,0xa5,sizeof guarded);unsigned char saved[sizeof guarded];memcpy(saved,&guarded,sizeof guarded);
    const char *got=ps_contact_pairs_discover(p,n,dt,cap,contacts,&guarded.output);
    CHECK(got&&strcmp(got,error)==0);CHECK(memcmp(saved,&guarded,sizeof guarded)==0);
}
static void capacities(void){
    PsParticle p[64];for(unsigned i=0;i<64;i++)p[i]=particle(i+1,0,0,0);
    PsParticle saved[64];memcpy(saved,p,sizeof p);PsContactPairs out;
    CHECK(!ps_contact_pairs_discover(p,64,.001,2016,2016,&out));
    CHECK(out.pair_count==2016&&out.pair_visits==2016);CHECK(memcmp(p,saved,sizeof p)==0);
    refusal(p,64,.001,2015,2016,"candidate_capacity");
    refusal(p,64,.001,2016,2015,"contact_work_capacity");
    refusal(p,2,.001,0,2016,"candidate_capacity");refusal(p,2,.001,2016,0,"contact_work_capacity");
    refusal(p,65,.001,2016,2016,"contact_body_capacity");
    refusal(p,2,.001,2017,2016,"pair_capacity_range");refusal(p,2,.001,2016,2017,"pair_capacity_range");
    refusal(p,2,NAN,2016,2016,"pair_interval");refusal(p,2,INFINITY,2016,2016,"pair_interval");
    refusal(p,2,-.001,2016,2016,"pair_interval");refusal(p,2,nextafter(.001,INFINITY),2016,2016,"pair_interval");
    refusal(NULL,1,.001,2016,2016,"pair_argument");
    CHECK(ps_contact_pairs_discover(p,2,.001,2016,2016,NULL)!=NULL);
    CHECK(!ps_contact_pairs_discover(NULL,0,0,0,0,&out));CHECK(out.pair_count==0&&out.pair_visits==0);
    CHECK(!ps_contact_pairs_discover(p,1,.001,0,0,&out));CHECK(out.pair_count==0);
    p[1].id=p[0].id;refusal(p,2,.001,2016,2016,"contact_duplicate_id");p[1]=saved[1];
    p[1].id=0;refusal(p,2,.001,2016,2016,"contact_body_range");p[1]=saved[1];
    p[1].deposited=1;refusal(p,2,.001,2016,2016,"contact_body_range");p[1]=saved[1];
    p[1].collector_id=1;refusal(p,2,.001,2016,2016,"contact_body_range");p[1]=saved[1];
    const double bad[]={NAN,INFINITY,-INFINITY,-1,0,.0009,1001};
    for(unsigned i=0;i<sizeof bad/sizeof *bad;i++){
        p[1].mass=bad[i];refusal(p,2,.001,2016,2016,"contact_body_range");p[1]=saved[1];
        p[1].radius=bad[i];refusal(p,2,.001,2016,2016,"contact_body_range");p[1]=saved[1];
    }
    for(unsigned k=0;k<3;k++){
        p[1].x[k]=NAN;refusal(p,2,.001,2016,2016,"contact_body_range");p[1]=saved[1];
        p[1].x[k]=1001;refusal(p,2,.001,2016,2016,"contact_body_range");p[1]=saved[1];
        p[1].v[k]=INFINITY;refusal(p,2,.001,2016,2016,"contact_body_range");p[1]=saved[1];
        p[1].v[k]=101;refusal(p,2,.001,2016,2016,"contact_body_range");p[1]=saved[1];
    }
    CHECK(fesetround(FE_DOWNWARD)==0);refusal(p,2,.001,2016,2016,"pair_rounding");CHECK(fesetround(FE_TONEAREST)==0);
    /* Recovery after every refusal class: accepted output is still usable. */
    CHECK(!ps_contact_pairs_discover(p,64,.001,2016,2016,&out));CHECK(out.pair_count==2016);
    p[1].x[0]=10;CHECK(!ps_contact_pairs_discover(p,2,.001,0,0,&out));CHECK(out.pair_count==0);
}
static void edges(void){
    PsParticle p[2]={particle(UINT64_MAX,0,0,0),particle(UINT64_C(4294967297),.25,0,0)};PsContactPairs s;
    CHECK(!ps_contact_pairs_discover(p,2,0,2016,2016,&s));CHECK(s.pair_count==1); /* inclusive touch */
    p[1].x[0]=nextafter(.25,INFINITY);CHECK(!ps_contact_pairs_discover(p,2,0,2016,2016,&s));CHECK(s.pair_count==1); /* safe extra */
    p[1].x[0]=.5;p[1].v[0]=-100;
    CHECK(!ps_contact_pairs_discover(p,2,.001,2016,2016,&s));CHECK(s.pair_count==0);
    p[0].radius=p[1].radius=.001;p[1].x[0]=.05;
    CHECK(!ps_contact_pairs_discover(p,2,.001,2016,2016,&s));CHECK(s.pair_count==1); /* crosses between separated endpoints */
    p[1].v[0]=100;CHECK(!ps_contact_pairs_discover(p,2,.001,2016,2016,&s));CHECK(s.pair_count==0);
    p[0].radius=p[1].radius=.125;p[1].x[0]=p[1].x[1]=.24;p[1].v[0]=0;
    CHECK(!ps_contact_pairs_discover(p,2,0,2016,2016,&s));CHECK(s.pair_count==1); /* cube false positive is NOT a contact */
    p[0].x[0]=1000;p[1].x[0]=nextafter(1000,-INFINITY);p[0].v[0]=100;p[1].v[0]=-100;
    CHECK(!ps_contact_pairs_discover(p,2,nextafter(0,1),2016,2016,&s));CHECK(s.pair_count==1);
    p[0].x[0]=-1000;p[1].x[0]=1000;CHECK(!ps_contact_pairs_discover(p,2,.001,2016,2016,&s));CHECK(s.pair_count==0);
}
int main(void){oracle_scenes();capacities();edges();printf("PASS P4b: %lu checks, %lu exact-oracle scenes; 64 bodies/2016 pairs; guards and recovery\n",checks,scenes);return 0;}
