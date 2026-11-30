#ifndef PS_CONTACT_PAIRS_H
#define PS_CONTACT_PAIRS_H
#include "../particles/particles.h"
#define PS_CONTACT_BODY_CAP 64u
#define PS_CONTACT_PAIR_CAP 2016u
/* A slot is 1-based in stable-ID order; source_index addresses the caller's copy.
 * The authoritative uint64 ID is never narrowed into the donor's int ID. */
typedef struct { uint64_t id; unsigned source_index; } PsContactSlot;
typedef struct { uint64_t a,b; unsigned slot_a,slot_b; } PsContactPair;
typedef struct {
    unsigned body_count,pair_count,pair_visits;
    PsContactSlot slots[PS_CONTACT_BODY_CAP];
    PsContactPair pairs[PS_CONTACT_PAIR_CAP];
} PsContactPairs;
/* Conservative candidate keys, NOT geometric contacts or collision times.
 * Constant relative velocity requires one common uniform acceleration; no drag,
 * differing accelerations, boundary response or mid-interval mutation is allowed.
 * dt is a remaining segment in [0,1/1000] seconds. The caller owns frame/gravity.
 * candidate_capacity and contact_capacity reserve one later contact work slot per
 * candidate, each in [0,2016]. False/error leaves the entire output unchanged.
 * Valid inputs are copied PsParticle records, distinct from output storage.
 * Overlaps/coincident centers are candidates; later model admission owns refusal.
 * No allocation, integration, state mutation, response or runtime admission. */
const char *ps_contact_pairs_discover(const PsParticle *bodies,unsigned count,
    double dt,unsigned candidate_capacity,unsigned contact_capacity,PsContactPairs *out);
#endif
