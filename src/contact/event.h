#ifndef PS_CONTACT_EVENT_H
#define PS_CONTACT_EVENT_H
#include "rest.h"
/* Opt-in frictionless arrival law. No cache, no correction, no speculative impulse.
 * Each outer tick has <=256 event groups and <=policy.sweeps support sweeps total.
 * One-sweep Ball support must converge and yield a common acceleration; otherwise
 * refuse the complete tick. All outputs remain unchanged on refusal. */
typedef struct { unsigned sweeps;unsigned char active[PS_REST_CONSTRAINT_CAP];double residual; } PsEventDiagnostics;
const char *ps_event_support(const PsParticle *bodies,unsigned count,const PsWorld *world,unsigned budget,double acceleration[3],PsEventDiagnostics *diag);
const char *ps_contact_advance_event(const PsParticle *bodies,unsigned count,const PsWorld *world,const PsContactPolicy *policy,unsigned sweeps,PsContactStep *out,PsEventDiagnostics *diag);
const char *ps_contact_event_step(const PsContactBody *bodies,unsigned count,const PsWorld *world,const PsRestPolicy *policy,PsRestStep *out);
unsigned ps_event_slot(unsigned a,unsigned b,unsigned plane,unsigned count,unsigned planes);
#endif
