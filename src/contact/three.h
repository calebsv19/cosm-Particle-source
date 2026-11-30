#ifndef PS_CONTACT_THREE_H
#define PS_CONTACT_THREE_H
#include "coulomb.h"
/* Opt-in axial three-sphere plastic law: no planes, forcing, friction or spin.
 * Whole tick <=64 donor sweeps and <=2 groups; no warm cache/correction.
 * Transactional candidate output/trace; existing laws never call this owner. */
const char *ps_three_state(const PsWorld *,const PsParticle *,unsigned);
const char *ps_contact_three_step(const PsContactBody *,unsigned,const PsWorld *,const PsRestPolicy *,PsRestStep *,PsCoulombTrace *);
const char *ps_three_impulses(PsCoulombWork *,const PsRestPolicy *,const PsCoulombHit *,unsigned);
#endif
