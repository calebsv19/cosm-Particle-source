#ifndef PS_CONTACT_COULOMB_H
#define PS_CONTACT_COULOMB_H
#include "rest.h"
typedef struct {unsigned a,b,plane;PsContactTime time;} PsCoulombHit;
typedef struct {unsigned count;double max_width;PsContactEvent events[PS_CONTACT_EVENT_CAP];} PsCoulombTrace;
typedef struct {
    PsRestStep step;PsCoulombTrace trace;
    unsigned char active[PS_REST_CONSTRAINT_CAP];
} PsCoulombWork;
/* Isolated event-Coulomb law. Existing Ball cold single-point impulses only.
 * No support forces, shared-body simultaneous group, correction or warm history.
 * All input and output/trace bytes survive refusal; caller uses distinct storage. */
const char *ps_contact_coulomb_step(const PsContactBody *,unsigned,const PsWorld *,const PsRestPolicy *,PsRestStep *,PsCoulombTrace *);
const char *ps_coulomb_impulses(PsCoulombWork *,const PsWorld *,const PsRestPolicy *,const PsCoulombHit *,unsigned);
const char *ps_coulomb_events(PsCoulombWork *,const PsWorld *,const PsRestPolicy *);
const char *ps_coulomb_flight(PsParticle *,const double[3],double);
double ps_coulomb_energy(const PsParticle *);
#endif
