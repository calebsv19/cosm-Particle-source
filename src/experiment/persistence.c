#include "persistence.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int ps_provenance_json(const PsProvenance *p,char *out,size_t size) {
    if(!p->kind){if(size<5)return 0;strcpy(out,"null");return 1;}
    int n=snprintf(out,size,"{\"kind\":\"%s\",\"artifact_id\":\"%s\",\"engine_id\":\"%s\",\"scenario_id\":\"%s\",\"source_instance\":\"%s\",\"source_revision\":\"%llu\",\"source_highest_request_id\":\"%llu\",\"source_generation\":\"%llu\",\"parent_artifact_id\":\"%s\"}",ps_kind_name(p->kind),p->artifact_id,p->engine,p->scenario_id,p->source_instance,p->source_revision,p->source_highest_request_id,p->source_generation,p->parent_artifact_id);
    return n>=0&&(size_t)n<size;
}
const char *ps_persistence_prepare(const PsSession *s,const PsMutation *m,PsPendingFile *p) {
    int opening=m->operation==PS_SCENARIO_OPEN||m->operation==PS_CHECKPOINT_OPEN||m->operation==PS_RESULT_OPEN;
    if(s->has_experiment&&s->clock.running)return "pause_required";
    if(opening) {
        const char *error=ps_artifact_read(m->path,m->artifact_id,&p->snapshot);if(error)return error;
        PsArtifactKind expected=m->operation==PS_SCENARIO_OPEN?PS_SCENARIO_FILE:m->operation==PS_CHECKPOINT_OPEN?PS_CHECKPOINT_FILE:PS_RESULT_FILE;
        if(p->snapshot.provenance.kind!=expected)return "artifact_kind_mismatch";
        if(expected==PS_CHECKPOINT_FILE&&strcmp(p->snapshot.provenance.engine,ps_engine_id()))return "checkpoint_engine_mismatch";
        if(s->clock.generation==UINT64_MAX)return "generation_exhausted";
        uint64_t generation=s->clock.generation+1;
        if(expected==PS_SCENARIO_FILE){error=ps_clock_init(&p->snapshot.experiment,generation,&p->snapshot.clock);if(error)return error;}
        else {
            p->snapshot.clock.generation=generation;
            for(unsigned i=0;i<p->snapshot.clock.count;i++)p->snapshot.clock.records[i].generation=generation;
        }
        p->artifact=p->snapshot.provenance;p->imports=1;p->replay=expected==PS_RESULT_FILE;return NULL;
    }
    if(!s->has_experiment)return "no_experiment";
    if(s->replay)return "frozen_result";
    PsArtifactKind kind=m->operation==PS_SCENARIO_SAVE?PS_SCENARIO_FILE:m->operation==PS_CHECKPOINT_SAVE?PS_CHECKPOINT_FILE:PS_RESULT_FILE;
    return ps_artifact_encode(kind,&s->experiment,&s->clock,s->instance,s->origin.artifact_id,
        s->revision,s->highest_request_id,&p->bytes,&p->length,&p->artifact);
}
const char *ps_artifact_inspect(const cJSON *args,char *extra,size_t size) {
    const char *const keys[]={"path"};const cJSON *path=cJSON_GetObjectItemCaseSensitive(args,"path");
    if(!ps_json_keys(args,keys,1)||!cJSON_IsString(path)||!ps_path_valid(path->valuestring))return "path_refused";
    PsSnapshot *snapshot=calloc(1,sizeof(*snapshot));if(!snapshot)return "artifact_allocation";
    const char *error=ps_artifact_read(path->valuestring,NULL,snapshot);char artifact[900],clock[1024];
    if(!error) {
        if(snapshot->provenance.kind==PS_SCENARIO_FILE)strcpy(clock,"null");
        else if(!ps_clock_json(&snapshot->clock,clock,sizeof(clock)))error="response_limit";
        if(!error&&!ps_provenance_json(&snapshot->provenance,artifact,sizeof(artifact)))error="response_limit";
        if(!error) {
            int compatible=snapshot->provenance.kind!=PS_CHECKPOINT_FILE||!strcmp(snapshot->provenance.engine,ps_engine_id());
            int n=snprintf(extra,size,"\"artifact\":%s,\"checkpoint_compatible\":%s,\"clock\":%s",artifact,compatible?"true":"false",clock);
            if(n<0||(size_t)n>=size)error="response_limit";
        }
    }
    free(snapshot);return error;
}
const char *ps_persistence_command(PsSession *s,const PsMutation *m,unsigned long long id,
    unsigned long long revision,char *extra,size_t size,long fault) {
    if(fault==-4)return "artifact_allocation";
    PsPendingFile *p=calloc(1,sizeof(*p));if(!p)return "artifact_allocation";
    const char *error=ps_persistence_prepare(s,m,p);
    char clock[1024],artifact[900];int n=0;
    if(!error) {
        if(!ps_clock_json(p->imports?&p->snapshot.clock:&s->clock,clock,sizeof(clock))||
           !ps_provenance_json(&p->artifact,artifact,sizeof(artifact)))error="response_limit";
        else {
            n=snprintf(extra,size,"\"duplicate\":false,\"accepted_revision\":\"%llu\",\"artifact\":%s,\"clock\":%s,\"replay\":%s",s->revision+1,artifact,clock,(p->imports?p->replay:s->replay)?"true":"false");
            if(n<0||(size_t)n+100>=size)error="response_limit";
        }
    }
    if(!error&&fault==-3)error="staged_candidate_refused";
    PsPublication receipt={0};
    if(!error&&p->bytes)error=ps_file_write_new(m->path,p->bytes,p->length,&receipt,
        fault==-5?1:fault==-6?2:fault==-7?3:fault==-8?4:0);
    if(!error) {
        if(p->bytes)(void)snprintf(extra+n,size-(size_t)n,",\"publication\":{\"directory_synced\":%s,\"temporary_removed\":%s}",receipt.directory_synced?"true":"false",receipt.temporary_removed?"true":"false");
        if(p->imports){s->experiment=p->snapshot.experiment;s->clock=p->snapshot.clock;s->origin=p->snapshot.provenance;s->has_experiment=1;s->replay=p->replay;}
        ps_command_record(s,m,id,revision,p->artifact.artifact_id);
    }
    free(p->bytes);free(p);return error;
}
