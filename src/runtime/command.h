#ifndef PS_COMMAND_H
#define PS_COMMAND_H
#include "command_request.h"
#include "clock.h"
#include "../experiment/artifact.h"
#define PS_REPLY_BYTES 4096u
#define PS_CACHE_ENTRIES 64u
#define PS_INSTANCE_BYTES 32u
typedef struct {
    unsigned long long request_id, expected_revision, accepted_revision;
    char mutation_id[65];
    char artifact_id[65];
} PsRequestRecord;
typedef struct PsSession {
    char instance[PS_INSTANCE_BYTES+1];
    unsigned long long revision, highest_request_id;
    int has_experiment;
    PsExperiment experiment;
    PsClock clock;
    PsProvenance origin;
    int replay;
    PsRequestRecord cache[PS_CACHE_ENTRIES];
    unsigned cache_count, cache_next;
} PsSession;
void ps_command_record(PsSession *s,const PsMutation *m,unsigned long long id,unsigned long long revision,const char *artifact_id);
int ps_session_init(PsSession *s);
const char *ps_control_command(PsSession *s,const PsMutation *m,unsigned long long id,unsigned long long revision,char *extra,size_t size,long fault);
const char *ps_particle_read_command(const PsSession *s,const char *op,const cJSON *args,char *extra,size_t size);
const char *ps_capabilities(void);
/* Returns 0 on success, 2 on typed refusal; reply is copied into caller storage.
 * Calls are serial; no live desktop attachment or shared global session. */
int ps_dispatch(PsSession *s,const char *bytes,size_t length,char reply[PS_REPLY_BYTES]);
/* Native qualification only: -1 normal, -2 arena refusal, >=0 fail allocation N, -3 refuse staged candidate. */
int ps_dispatch_fault(PsSession *s,const char *bytes,size_t length,char reply[PS_REPLY_BYTES],long fail_after);
#endif
