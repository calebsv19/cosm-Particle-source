#include "command.h"
#include "../experiment/persistence.h"
#include "particle_sim_engine.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
const char *ps_capabilities(void) {
    return "{\"schema\":\"particle_sim_capabilities_v1\",\"checkpoint\":\"P6b\",\"bounded_contact_supported\":true,\"contact_profile\":\"sphere_contact_friction_v1\",\"contact_laws\":[\"cold_unilateral_coulomb_plastic_0p1_v1\",\"event_resolved_frictionless_plastic_0p1_v1\",\"event_coulomb_singlepoint_plastic_0p1_v1\",\"event_coulomb_support_plastic_0p1_v1\",\"axial_three_sphere_coupled_plastic_v1\"],\"three_sphere_limits\":{\"spheres\":3,\"axial_only\":true,\"gravity\":0,\"planes\":0,\"friction\":0,\"restitution\":0,\"spin\":false,\"groups_per_tick\":2,\"total_sweeps_per_tick\":64,\"artifact_version\":10},\"transition_law_limits\":{\"spheres\":2,\"active_contacts\":2,\"curved_plane_arrivals_supported\":false,\"sweep_budget_including_trials\":64,\"general_simultaneous_groups\":false},\"coulomb_event_limits\":{\"isolated_arrivals_only\":true,\"support_forces_supported\":false,\"shared_body_simultaneous_supported\":false,\"event_budget\":256,\"root_budget\":64},\"event_law_limits\":{\"friction\":\"0\",\"common_acceleration_required\":true,\"support_sweep_budget\":64,\"event_budget\":256,\"root_budget\":64},\"contact_limits\":{\"spheres\":8,\"constraints\":76,\"sweeps\":64,\"step_seconds\":\"0.001\",\"plastic_cutoff_mps\":\"0.1\",\"population\":\"authored_only\"},\"immutable_physics_sim_adapter_supported\":true,\"analytical_airflow_supported\":true,\"lifecycle\":true,\"schema_admission_supported\":true,\"agent_dispatch_supported\":true,\"fixed_boundaries_supported\":true,\"deposition_supported\":true,\"physical_motion_supported\":true,\"simulation_time_supported\":true,\"scenario_io_supported\":true,\"checkpoint_io_supported\":true,\"result_replay_supported\":true,\"engine_id\":\"" PS_ENGINE_ID "\",\"operations\":[\"capabilities\",\"inspect\",\"validate\",\"replace\",\"time\",\"observe\",\"run\",\"step\",\"pause\",\"reset\",\"scenario_save\",\"scenario_open\",\"checkpoint_save\",\"checkpoint_open\",\"result_export\",\"result_open\",\"artifact_inspect\",\"particle_create\",\"particle_remove\",\"particle_read\",\"trajectory_read\",\"ledger\",\"field_sample\"],\"limits\":{\"planes\":6,\"impacts_per_particle_step\":8,\"particles\":4096,\"material_slots\":32,\"tracked_ids\":64,\"trajectory_entries\":256,\"physical_artifact_nodes\":65536,\"physical_parser_arena_bytes\":8388608,\"request_bytes\":1048576,\"artifact_bytes\":16777216,\"artifact_json_nodes\":32768,\"nesting_depth\":16,\"json_nodes\":4096,\"object_members\":64,\"name_bytes\":256,\"parser_arena_bytes\":4194304,\"retry_cache_entries\":64,\"model_steps_per_command\":1024,\"observation_capacity\":4096,\"total_steps\":1000000,\"ticks_per_second\":1000000000}}";
}
int ps_session_init(PsSession *s) {
    unsigned char entropy[16];FILE *f=fopen("/dev/urandom","rb");
    if(!f)return 0;
    size_t n=fread(entropy,1,sizeof(entropy),f);int closed=fclose(f);
    if(n!=sizeof(entropy)||closed)return 0;
    memset(s,0,sizeof(*s));
    for(unsigned i=0;i<16;i++)(void)snprintf(s->instance+2*i,3,"%02x",entropy[i]);
    return 1;
}
static int answer(const PsSession *s,char *out,const char *error,const char *extra) {
    int n=snprintf(out,PS_REPLY_BYTES,"{\"schema\":\"particle_sim_reply_v1\",\"ok\":%s,\"instance\":\"%s\",\"revision\":\"%llu\",\"error\":%s%s%s%s%s}",
        error?"false":"true",s->instance,s->revision,error?"\"":"null",error?error:"",error?"\"":"",extra?",":"",extra?extra:"");
    if(n<0||n>= (int)PS_REPLY_BYTES)return 3;
    return error?2:0;
}
static const cJSON *get(const cJSON *o,const char *k){return cJSON_GetObjectItemCaseSensitive(o,k);}
static int str(const cJSON *j,const char *v){return cJSON_IsString(j)&&!strcmp(j->valuestring,v);}
#define PS_EXTRA_BYTES 3072
const char *ps_field_read(const PsSession *,const cJSON *,char *,size_t);
static const char *read_command(const PsSession *s,const char *op,const cJSON *args,char *extra) {
    if(!strcmp(op,"field_sample"))return ps_field_read(s,args,extra,PS_EXTRA_BYTES);
    if(!strcmp(op,"particle_read")||!strcmp(op,"trajectory_read")||!strcmp(op,"ledger"))return ps_particle_read_command(s,op,args,extra,PS_EXTRA_BYTES);
    if(!strcmp(op,"artifact_inspect"))return ps_artifact_inspect(args,extra,PS_EXTRA_BYTES);
    if(!strcmp(op,"observe")) {
        if(!s->has_experiment)return "no_experiment";
        unsigned long long generation=s->clock.generation,sample=s->clock.completed_steps;
        const char *const keys[]={"generation","sample"};
        if(!ps_json_keys(args,NULL,0)) {
            if(!ps_json_keys(args,keys,2)||!ps_json_u64(get(args,"generation"),&generation)||
               !ps_json_u64(get(args,"sample"),&sample))return "observation_arguments";
        }
        PsObservation copied;char json[512];
        if(!ps_clock_observe(&s->clock,generation,sample,&copied))return "observation_unavailable";
        if(!ps_observation_json(&copied,json,sizeof(json)))return "response_limit";
        (void)snprintf(extra,PS_EXTRA_BYTES,"\"observation\":%s",json);return NULL;
    }
    if(!ps_json_keys(args,NULL,0))return "argument_keys";
    if(!strcmp(op,"capabilities")){(void)snprintf(extra,PS_EXTRA_BYTES,"\"capabilities\":%s",ps_capabilities());return NULL;}
    char clock[1024];
    if(s->has_experiment){if(!ps_clock_json(&s->clock,clock,sizeof(clock)))return "response_limit";}
    else strcpy(clock,"null");
    if(!strcmp(op,"time")) {
        if(!s->has_experiment)return "no_experiment";
        (void)snprintf(extra,PS_EXTRA_BYTES,"\"clock\":%s",clock);return NULL;
    }
    char experiment[1024];
    if(s->has_experiment){if(s->experiment.physical.world.contact.enabled==5)strcpy(experiment,"{\"profile\":\"sphere_contact_friction_v1\",\"law\":\"axial_three_sphere_coupled_plastic_v1\",\"descriptor_scope\":\"summary\"}");else if(s->experiment.physical.world.contact.enabled==4)strcpy(experiment,"{\"profile\":\"sphere_contact_friction_v1\",\"law\":\"event_coulomb_support_plastic_0p1_v1\",\"descriptor_scope\":\"summary\"}");else if(s->experiment.physical.world.contact.enabled==3)strcpy(experiment,"{\"profile\":\"sphere_contact_friction_v1\",\"law\":\"event_coulomb_singlepoint_plastic_0p1_v1\",\"descriptor_scope\":\"summary\"}");else if(s->experiment.physical.world.contact.enabled==2)strcpy(experiment,"{\"profile\":\"sphere_contact_friction_v1\",\"law\":\"event_resolved_frictionless_plastic_0p1_v1\",\"descriptor_scope\":\"summary\"}");else if(s->experiment.physical.world.contact.enabled)strcpy(experiment,"{\"profile\":\"sphere_contact_friction_v1\",\"descriptor_scope\":\"summary\"}");else if(s->experiment.physical.world.field.grid.enabled)strcpy(experiment,"{\"profile\":\"stokes_physics_sim_v1\",\"descriptor_scope\":\"summary\"}");else if(s->experiment.physical.world.field.enabled)strcpy(experiment,"{\"profile\":\"stokes_analytic_v1\",\"descriptor_scope\":\"summary\"}");else if(s->experiment.physical.world.plane_count)strcpy(experiment,"{\"profile\":\"fixed_planes_v1\",\"descriptor_scope\":\"summary\"}");else if(s->experiment.physical.world.enabled)strcpy(experiment,"{\"profile\":\"independent_gravity_v1\",\"descriptor_scope\":\"summary\"}");else if(!ps_experiment_json(&s->experiment,experiment,sizeof(experiment)))return "response_limit";}
    else strcpy(experiment,"null");
    char origin[900],scenario[65]="";
    if(!ps_provenance_json(&s->origin,origin,sizeof(origin)))return "response_limit";
    if(s->has_experiment&&!ps_scenario_id(&s->experiment,scenario))return "response_limit";
    int n=snprintf(extra,PS_EXTRA_BYTES,"\"experiment\":%s,\"highest_request_id\":\"%llu\",\"cache_entries\":%u,\"simulation_time_supported\":true,\"clock\":%s,\"replay\":%s,\"origin\":%s,\"scenario_id\":\"%s\"",experiment,s->highest_request_id,s->cache_count,clock,s->replay?"true":"false",origin,scenario);
    if(n<0||n>=PS_EXTRA_BYTES)return "response_limit";
    if(s->has_experiment&&s->clock.world.enabled){char ledger[1024];if(!ps_ledger_json(&s->clock.particles,ledger,sizeof(ledger)))return "response_limit";int k=snprintf(extra+n,PS_EXTRA_BYTES-(size_t)n,",\"ledger\":%s",ledger);if(k<0||(size_t)k>=PS_EXTRA_BYTES-(size_t)n)return "response_limit";}
    return NULL;
}
static const char *execute(PsSession *s,const cJSON *req,char *extra,long fault) {
    const cJSON *op=get(req,"op"),*args=get(req,"args");PsOperation operation=ps_operation(op);
    const char *const readkeys[]={"schema","op","args"};
    const char *const writekeys[]={"schema","op","args","instance","expected_revision","request_id"};
    if(!ps_json_keys(req,operation?writekeys:readkeys,operation?6:3))return "request_keys";
    if(!str(get(req,"schema"),"particle_sim_command_v1"))return "unsupported_command_schema";
    if(!cJSON_IsString(op))return "operation_type";
    if(!strcmp(op->valuestring,"capabilities")||!strcmp(op->valuestring,"inspect")||
       !strcmp(op->valuestring,"field_sample")||!strcmp(op->valuestring,"particle_read")||!strcmp(op->valuestring,"trajectory_read")||!strcmp(op->valuestring,"ledger")||!strcmp(op->valuestring,"artifact_inspect")||!strcmp(op->valuestring,"time")||!strcmp(op->valuestring,"observe"))return read_command(s,op->valuestring,args,extra);
    if(str(op,"validate")) {
        const char *const keys[]={"experiment"};if(!ps_json_keys(args,keys,1))return "argument_keys";
        PsExperiment candidate;const char *error=ps_experiment_admit(get(args,"experiment"),&candidate);if(error)return error;
        char json[1024];if(candidate.physical.world.contact.enabled==5)strcpy(json,"{\"profile\":\"sphere_contact_friction_v1\",\"law\":\"axial_three_sphere_coupled_plastic_v1\",\"descriptor_scope\":\"summary\"}");else if(candidate.physical.world.contact.enabled==4)strcpy(json,"{\"profile\":\"sphere_contact_friction_v1\",\"law\":\"event_coulomb_support_plastic_0p1_v1\",\"descriptor_scope\":\"summary\"}");else if(candidate.physical.world.contact.enabled==3)strcpy(json,"{\"profile\":\"sphere_contact_friction_v1\",\"law\":\"event_coulomb_singlepoint_plastic_0p1_v1\",\"descriptor_scope\":\"summary\"}");else if(candidate.physical.world.contact.enabled==2)strcpy(json,"{\"profile\":\"sphere_contact_friction_v1\",\"law\":\"event_resolved_frictionless_plastic_0p1_v1\",\"descriptor_scope\":\"summary\"}");else if(candidate.physical.world.contact.enabled)strcpy(json,"{\"profile\":\"sphere_contact_friction_v1\",\"descriptor_scope\":\"summary\"}");else if(candidate.physical.world.field.grid.enabled)strcpy(json,"{\"profile\":\"stokes_physics_sim_v1\",\"descriptor_scope\":\"summary\"}");else if(candidate.physical.world.field.enabled)strcpy(json,"{\"profile\":\"stokes_analytic_v1\",\"descriptor_scope\":\"summary\"}");else if(candidate.physical.world.plane_count)strcpy(json,"{\"profile\":\"fixed_planes_v1\",\"descriptor_scope\":\"summary\"}");else if(candidate.physical.world.enabled)strcpy(json,"{\"profile\":\"independent_gravity_v1\",\"descriptor_scope\":\"summary\"}");else if(!ps_experiment_json(&candidate,json,sizeof(json)))return "response_limit";
        (void)snprintf(extra,PS_EXTRA_BYTES,"\"experiment\":%s,\"validation_scope\":\"descriptor_only\"",json);return NULL;
    }
    if(!operation)return "unsupported_operation";
    PsMutation mutation;const char *error=ps_mutation_parse(operation,args,&mutation);if(error)return error;
    if(!str(get(req,"instance"),s->instance))return "stale_instance";
    unsigned long long revision,id;
    if(!ps_json_u64(get(req,"expected_revision"),&revision)||!ps_json_u64(get(req,"request_id"),&id)||!id)return "guard_range";
    for(unsigned i=0;i<s->cache_count;i++)if(s->cache[i].request_id==id) {
        const PsRequestRecord *r=&s->cache[i];
        if(r->expected_revision!=revision||strcmp(r->mutation_id,mutation.identity))return "request_id_conflict";
        (void)snprintf(extra,PS_EXTRA_BYTES,"\"duplicate\":true,\"accepted_revision\":\"%llu\",\"artifact_id\":\"%s\"",r->accepted_revision,r->artifact_id);return NULL;
    }
    if(id<=s->highest_request_id)return "expired_request_id";
    if(revision!=s->revision)return "stale_revision";
    if(s->revision==UINT64_MAX)return "revision_exhausted";
    if(operation>=PS_SCENARIO_SAVE&&operation<=PS_RESULT_OPEN)return ps_persistence_command(s,&mutation,id,revision,extra,PS_EXTRA_BYTES,fault);
    return ps_control_command(s,&mutation,id,revision,extra,PS_EXTRA_BYTES,fault);
}

void ps_command_record(PsSession *s,const PsMutation *m,unsigned long long id,unsigned long long revision,const char *artifact_id) {
    PsRequestRecord record={0};record.request_id=id;record.expected_revision=revision;
    record.accepted_revision=s->revision+1;strcpy(record.mutation_id,m->identity);strcpy(record.artifact_id,artifact_id);
    s->revision++;s->highest_request_id=id;s->cache[s->cache_next]=record;
    s->cache_next=(s->cache_next+1)%PS_CACHE_ENTRIES;
    if(s->cache_count<PS_CACHE_ENTRIES)s->cache_count++;
}
int ps_dispatch_fault(PsSession *s,const char *bytes,size_t length,char reply[PS_REPLY_BYTES],long fail_after) {
    PsJson parsed;char extra[PS_EXTRA_BYTES]={0};
    int valid=ps_json_parse(&parsed,bytes,length,fail_after);
    const char *error=valid?execute(s,parsed.root,extra,fail_after):parsed.error;
    int status=answer(s,reply,error,error?NULL:extra[0]?extra:NULL);
    ps_json_close(&parsed);return status;
}
int ps_dispatch(PsSession *s,const char *bytes,size_t length,char reply[PS_REPLY_BYTES]) {
    return ps_dispatch_fault(s,bytes,length,reply,-1);
}
