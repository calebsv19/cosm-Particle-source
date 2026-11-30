#include "workbench.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
int ps_workbench_init(PsWorkbench *w,PsViewer *viewer){
    memset(w,0,sizeof(*w));w->viewer=viewer;
    w->session=calloc(1,sizeof(*w->session));w->draft=calloc(1,sizeof(*w->draft));w->request=malloc(PS_REQUEST_BYTES);
    if(!w->session||!w->draft||!w->request||!ps_session_init(w->session)){ps_workbench_close(w);return 0;}
    strcpy(w->instance,w->session->instance);w->next_id=1;
    strcpy(w->fields[5],"1");return ps_workbench_preset(w,1);
}
void ps_workbench_close(PsWorkbench *w){free(w->session);free(w->draft);free(w->request);memset(w,0,sizeof(*w));}
static void copied_view(PsWorkbench *w){
    PsSession *s=w->session;PsSnapshot *copy=w->viewer->snapshot;
    copy->experiment=s->experiment;copy->clock=s->clock;copy->provenance=s->origin;
    if(!s->replay){copy->provenance.kind=0;strcpy(copy->provenance.engine,ps_engine_id());strcpy(copy->provenance.source_instance,s->instance);
        copy->provenance.source_revision=s->revision;(void)ps_scenario_id(&s->experiment,copy->provenance.scenario_id);}
    w->viewer->live=!s->replay;w->viewer->sample=s->clock.completed_steps;
}
int ps_workbench_call(PsWorkbench *w,const char *op,const char *args,int mutation){
    if(mutation&&(!w->next_id||w->next_id==UINT64_MAX)){strcpy(w->notice,"request_id_exhausted");return 0;}
    /* Allocate copied observation storage before any accepted mutation. */
    if(!w->viewer->snapshot){w->viewer->snapshot=calloc(1,sizeof(*w->viewer->snapshot));if(!w->viewer->snapshot)return 0;}
    int n=mutation?snprintf(w->request,PS_REQUEST_BYTES,"{\"schema\":\"particle_sim_command_v1\",\"op\":\"%s\",\"args\":%s,\"instance\":\"%s\",\"expected_revision\":\"%llu\",\"request_id\":\"%llu\"}",op,args,w->instance,w->expected_revision,w->next_id):
        snprintf(w->request,PS_REQUEST_BYTES,"{\"schema\":\"particle_sim_command_v1\",\"op\":\"%s\",\"args\":%s}",op,args);
    if(n<0||n>=(int)PS_REQUEST_BYTES){strcpy(w->notice,"request_limit");return 0;}
    int code=ps_dispatch(w->session,w->request,(size_t)n,w->reply);
    if(mutation)w->next_id++;
    if(code){if(!w->session->has_experiment){free(w->viewer->snapshot);w->viewer->snapshot=NULL;}PsJson reply;if(ps_json_parse(&reply,w->reply,strlen(w->reply),-1)){
        const cJSON *error=cJSON_GetObjectItemCaseSensitive(reply.root,"error");
        ps_workbench_refusal_notice(w,op,cJSON_IsString(error)?error->valuestring:"command_failure");
    }else strcpy(w->notice,"reply_failure");ps_json_close(&reply);return 0;}
    w->expected_revision=w->session->revision;
    if(mutation&&w->session->has_experiment)copied_view(w);
    if(!w->session->has_experiment){free(w->viewer->snapshot);w->viewer->snapshot=NULL;}
    (void)snprintf(w->notice,sizeof(w->notice),"Accepted %s | revision %llu | %s",op,w->expected_revision,w->session->replay?"frozen result":"live copied observation");return 1;
}
int ps_workbench_control(PsWorkbench *w,const char *op){
    char args[512]="{}";
    if(!strcmp(op,"step")||!strcmp(op,"run")){
        /* Keep exactly the entered integer string for the native admission gate. */
        cJSON *value=cJSON_CreateString(w->fields[5]);char *quoted=value?cJSON_PrintUnformatted(value):NULL;
        if(!quoted){cJSON_Delete(value);return 0;}
        (void)snprintf(args,sizeof(args),"{\"steps\":%s}",quoted);free(quoted);cJSON_Delete(value);
    }
    return ps_workbench_call(w,op,args,1);
}
int ps_workbench_file(PsWorkbench *w,const char *op){
    cJSON *path=cJSON_CreateString(w->path);char *quoted=path?cJSON_PrintUnformatted(path):NULL;
    char *args=malloc(PS_PATH_BYTES*2+256);int ok=0;
    if(!quoted||!args)goto done;
    (void)snprintf(args,PS_PATH_BYTES*2+256,"{\"path\":%s}",quoted);
    ok=ps_workbench_call(w,op,args,1);
done:free(args);free(quoted);cJSON_Delete(path);return ok;
}
int ps_workbench_open(PsWorkbench *w,const char *path){
    if(!ps_path_valid(path)){strcpy(w->notice,"Refused: canonical absolute path required");return 0;}
    /* Inspect first through the same native read command; then bind its exact ID. */
    cJSON *value=cJSON_CreateString(path);char *quoted=value?cJSON_PrintUnformatted(value):NULL;
    char *args=malloc(PS_PATH_BYTES*2+256);int ok=0;
    if(!quoted||!args)goto done;
    (void)snprintf(args,PS_PATH_BYTES*2+256,"{\"path\":%s}",quoted);
    if(!ps_workbench_call(w,"artifact_inspect",args,0))goto done;
    char id[65],op[32];PsJson reply;
    if(!ps_json_parse(&reply,w->reply,strlen(w->reply),-1)){ps_json_close(&reply);goto done;}
    const cJSON *artifact=cJSON_GetObjectItemCaseSensitive(reply.root,"artifact");
    const cJSON *kind=cJSON_GetObjectItemCaseSensitive(artifact,"kind"),*identity=cJSON_GetObjectItemCaseSensitive(artifact,"artifact_id");
    if(!cJSON_IsString(kind)||!cJSON_IsString(identity)||strlen(identity->valuestring)!=64){ps_json_close(&reply);goto done;}
    strcpy(id,identity->valuestring);(void)snprintf(op,sizeof(op),"%s_open",kind->valuestring);ps_json_close(&reply);
    (void)snprintf(args,PS_PATH_BYTES*2+256,"{\"path\":%s,\"artifact_id\":\"%s\"}",quoted,id);
    if(!ps_workbench_call(w,op,args,1))goto done;
    if(w->path!=path)memmove(w->path,path,strlen(path)+1);*w->draft=w->session->experiment;ps_workbench_fields(w);w->draft_dirty=0;ok=1;
done:free(args);free(quoted);cJSON_Delete(value);return ok;
}
