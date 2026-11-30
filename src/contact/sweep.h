#ifndef PS_CONTACT_SWEEP_H
#define PS_CONTACT_SWEEP_H
#include "../particles/particles.h"
/* Internal: bounded finite validated inputs, default IEEE round-to-nearest. */
int ps_contact_swept_candidate(const PsParticle *a,const PsParticle *b,double dt);
#endif
