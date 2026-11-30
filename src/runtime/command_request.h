#ifndef PS_COMMAND_REQUEST_H
#define PS_COMMAND_REQUEST_H
#include "../document/schema.h"
#include "../experiment/store.h"
typedef enum { PS_REPLACE=1,PS_RUN,PS_STEP,PS_PAUSE,PS_RESET,PS_SCENARIO_SAVE,PS_SCENARIO_OPEN,PS_CHECKPOINT_SAVE,PS_CHECKPOINT_OPEN,PS_RESULT_EXPORT,PS_RESULT_OPEN,PS_PARTICLE_CREATE,PS_PARTICLE_REMOVE } PsOperation;
typedef struct { PsOperation operation; PsExperiment experiment; unsigned long long steps;
    PsParticle particle; uint64_t particle_id; int track; char identity[65]; char path[PS_PATH_BYTES],artifact_id[65]; } PsMutation;
PsOperation ps_operation(const cJSON *operation);
const char *ps_mutation_parse(PsOperation operation,const cJSON *args,PsMutation *out);
int ps_mutation_equal(const PsMutation *a,const PsMutation *b);
#endif
