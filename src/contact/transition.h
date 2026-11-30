#ifndef PS_CONTACT_TRANSITION_H
#define PS_CONTACT_TRANSITION_H
#include "coulomb.h"
/* P7c bounded flat support / two-sphere transitions. Private staged integration;
 * existing Ball coupled-point solver owns every reaction and impact impulse. */
const char *ps_contact_transition_step(const PsContactBody *,unsigned,const PsWorld *,const PsRestPolicy *,PsRestStep *,PsCoulombTrace *);
const char *ps_transition_project(PsCoulombWork *,const PsWorld *,const PsRestPolicy *,const PsParticle *,const PsParticle *,int,double,PsParticle *,PsRestStep *);
const char *ps_transition_retract(PsCoulombWork *,const PsCoulombWork *,const PsWorld *,const PsRestPolicy *);
void ps_transition_record(PsCoulombWork *,const PsWorld *,const PsRestStep *,double);
const char *ps_transition_segment_raw(PsCoulombWork *,const PsWorld *,const PsRestPolicy *,double,double *,PsParticle *);
const char *ps_transition_segment(PsCoulombWork *,const PsWorld *,const PsRestPolicy *,double,double *,PsParticle *);
const char *ps_contact_accelerated_pair_time(const PsParticle *,const PsParticle *,const double[3],const double[3],double,unsigned,PsContactTime *);
#endif
