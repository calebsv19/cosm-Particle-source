#include "profile.h"
#include <string.h>
#include <math.h>
static const char *const names[]={"dissipation_j","gravity_kick_work_j","gravity_position_work_j","integration_defect_j","normal_residual_mps","tangent_residual_mps","penetration_m"};
void ps_contact_ledger_write(const PsContactLedger *p,PsWriter *w){
    ps_write(w,"{\"constraints\":\"%u\",\"active\":\"%u\",\"sweeps\":\"%u\"",p->constraints,p->active,p->sweeps);
    const double v[]={p->dissipation,p->kick_work,p->position_work,p->integration_defect,p->normal_residual,p->tangent_residual,p->penetration};
    for(unsigned i=0;i<7;i++)ps_write(w,",\"%s\":\"%.17g\"",names[i],v[i]);ps_write(w,"}");
}
int ps_contact_ledger_decode(const cJSON *j,PsContactLedger *p,uint64_t completed){
    const char *keys[10]={"constraints","active","sweeps"};for(unsigned i=0;i<7;i++)keys[3+i]=names[i];
    if(!ps_json_keys(j,keys,10))return 0;
    unsigned *u[]={&p->constraints,&p->active,&p->sweeps};for(unsigned i=0;i<3;i++){unsigned long long v;if(!ps_json_u64(cJSON_GetObjectItemCaseSensitive(j,keys[i]),&v)||v>(i==2?64:76))return 0;*u[i]=(unsigned)v;}
    double *v[]={&p->dissipation,&p->kick_work,&p->position_work,&p->integration_defect,&p->normal_residual,&p->tangent_residual,&p->penetration};
    for(unsigned i=0;i<7;i++)if(!ps_scalar(cJSON_GetObjectItemCaseSensitive(j,names[i]),v[i],1e24))return 0;
    if(p->active>p->constraints||p->dissipation<0||p->normal_residual<0||p->normal_residual>1e-8||p->tangent_residual<0||p->tangent_residual>1e-8||p->penetration<0||p->penetration>1e-9||(!completed&&(p->constraints||p->active||p->sweeps||p->dissipation||p->kick_work||p->position_work||p->integration_defect||p->normal_residual||p->tangent_residual||p->penetration)))return 0;
    double scale=fmax(1,fabs(p->kick_work)+fabs(p->position_work)+fabs(p->integration_defect));
    if(fabs(p->integration_defect-p->kick_work+p->position_work)>1e-8*scale)return 0;
    p->enabled=1;return 1;
}
