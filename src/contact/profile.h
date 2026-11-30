#ifndef PS_CONTACT_PROFILE_H
#define PS_CONTACT_PROFILE_H
#include "../particles/particles.h"
#define PS_CONTACT_COLD_LAW 1u
#define PS_CONTACT_EVENT_LAW 2u
#define PS_CONTACT_COULOMB_LAW 3u
#define PS_CONTACT_TRANSITION_LAW 4u
#define PS_CONTACT_THREE_LAW 5u
const char *ps_contact_law_name(const PsRestProfilePolicy *p);
const char *ps_contact_profile_admit(const cJSON *j,PsParticleSpec *s);
void ps_contact_policy_write(const PsRestProfilePolicy *p,PsWriter *w);
const char *ps_contact_state_valid(const PsWorld *w,const PsParticle *p,unsigned count);
int ps_angular_valid(const PsParticle *p);
int ps_angular_admit(const cJSON *j,PsParticle *p);
void ps_contact_ledger_write(const PsContactLedger *p,PsWriter *w);
int ps_contact_ledger_decode(const cJSON *j,PsContactLedger *p,uint64_t completed);
const char *ps_contact_runtime_step(PsParticles *s,const PsWorld *w,uint64_t sample);
#endif
