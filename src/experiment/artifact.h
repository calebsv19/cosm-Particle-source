#ifndef PS_ARTIFACT_H
#define PS_ARTIFACT_H
#include "../runtime/clock.h"
#include "store.h"
#define PS_DIGEST_BYTES 65u
typedef enum { PS_SCENARIO_FILE=1,PS_CHECKPOINT_FILE,PS_RESULT_FILE } PsArtifactKind;
typedef struct {
    PsArtifactKind kind;
    char artifact_id[65],engine[65],scenario_id[65],source_instance[33],parent_artifact_id[65];
    unsigned long long source_revision,source_highest_request_id,source_generation;
} PsProvenance;
typedef struct { PsExperiment experiment; PsClock clock; PsProvenance provenance; } PsSnapshot;
const char *ps_engine_id(void);
int ps_hex(const char *text,size_t length);
int ps_digest(const void *data,size_t length,char out[65]);
int ps_scenario_id(const PsExperiment *e,char out[65]);
const char *ps_artifact_encode(PsArtifactKind kind,const PsExperiment *e,const PsClock *clock,
    const char *instance,const char *parent_id,unsigned long long revision,unsigned long long highest,
    char **bytes,size_t *length,PsProvenance *out);
const char *ps_artifact_decode(const char *bytes,size_t length,PsSnapshot *out,long parse_fault);
const char *ps_artifact_read(const char *path,const char *expected_id,PsSnapshot *out);
const char *ps_kind_name(PsArtifactKind kind);
#endif
