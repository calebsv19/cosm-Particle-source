#ifndef PS_PERSISTENCE_H
#define PS_PERSISTENCE_H
#include "../runtime/command.h"
typedef struct {
    PsSnapshot snapshot;
    int imports, replay;
    char *bytes;
    size_t length;
    PsProvenance artifact;
} PsPendingFile;
const char *ps_persistence_prepare(const PsSession *session,const PsMutation *mutation,PsPendingFile *out);
const char *ps_persistence_command(PsSession *s,const PsMutation *m,unsigned long long id,unsigned long long revision,char *extra,size_t size,long fault);
int ps_provenance_json(const PsProvenance *p,char *out,size_t size);
const char *ps_artifact_inspect(const cJSON *args,char *extra,size_t size);
#endif
