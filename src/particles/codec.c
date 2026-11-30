#include "../contact/three.h"
#include "particles.h"
#include "../contact/profile.h"
#include "../field/field.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
static const cJSON *get(const cJSON *j,const char *k){return cJSON_GetObjectItemCaseSensitive(j,k);}
void ps_particles_write(const PsParticles *s,PsWriter *w) {
    ps_write(w,"{\"highest_id\":\"%llu\",\"counts\":[\"%llu\",\"%llu\",\"%llu\",\"%llu\"],\"masses\":[\"%.17g\",\"%.17g\",\"%.17g\",\"%.17g\"],\"particles\":[",(unsigned long long)s->highest_id,(unsigned long long)s->initial_count,(unsigned long long)s->created_count,(unsigned long long)s->escaped_count,(unsigned long long)s->removed_count,s->initial_mass,s->created_mass,s->escaped_mass,s->removed_mass);
    for(unsigned i=0;i<s->count;i++){char row[768];if(!ps_particle_row(&s->live[i],row,sizeof(row))){w->ok=0;return;}ps_write(w,"%s\"%s\"",i?",":"",row);}
    ps_write(w,"],\"tracks\":[");
    for(unsigned i=0;i<s->track_count;i++) {
        const PsTrajectory *t=&s->tracks[i];
        ps_write(w,"%s{\"id\":\"%llu\",\"total\":\"%llu\",\"entries\":[",i?",":"",(unsigned long long)t->id,(unsigned long long)t->total);
        for(unsigned k=0;k<t->count;k++) {
            const PsTrajectoryEntry *e=&t->entries[(t->first+k)%PS_TRACK_SAMPLES];char row[768];
            if(!ps_particle_row(&e->particle,row,sizeof(row))){w->ok=0;return;}
            ps_write(w,"%s\"%llu;%u;%s\"",k?",":"",(unsigned long long)e->sample,e->event,row);
        }
        ps_write(w,"]}");
    }
    ps_write(w,"]");
    if(s->bounded)ps_write(w,",\"boundary\":{\"impacts\":\"%llu\",\"impact_loss_j\":\"%.17g\",\"deposition_loss_j\":\"%.17g\"}",(unsigned long long)s->impacts,s->impact_loss,s->deposition_loss);
    if(s->contact.enabled){ps_write(w,",\"contact\":");ps_contact_ledger_write(&s->contact,w);}
    ps_write(w,"}");
}
static int entry(const cJSON *j,PsTrajectoryEntry *e) {
    if(!cJSON_IsString(j)||strlen(j->valuestring)>=832)return 0;
    char buf[832];strcpy(buf,j->valuestring);char *a=strchr(buf,';');if(!a)return 0;*a++=0;
    char *b=strchr(a,';');if(!b)return 0;*b++=0;cJSON value={0};value.type=cJSON_String;
    unsigned long long sample,event;value.valuestring=buf;if(!ps_json_u64(&value,&sample))return 0;
    value.valuestring=a;if(!ps_json_u64(&value,&event)||event>5||!ps_particle_unrow(b,&e->particle))return 0;
    e->sample=sample;e->event=(unsigned)event;return 1;
}
const char *ps_particles_decode(const cJSON *j,const PsParticleSpec *spec,uint64_t completed,PsParticles *s) {
    const char *const keys[]={"highest_id","counts","masses","particles","tracks","boundary"};
    int contact=!!spec->world.contact.enabled;
    int bounded=!!spec->world.plane_count;unsigned long long highest;
    const char *const ck[]={"highest_id","counts","masses","particles","tracks","boundary","contact"};
    const char *const cn[]={"highest_id","counts","masses","particles","tracks","contact"};
    if(!ps_json_keys(j,contact?(bounded?ck:cn):keys,contact?(bounded?7:6):bounded?6:5)||!ps_json_u64(get(j,"highest_id"),&highest))return "artifact_particles";
    memset(s,0,sizeof(*s));s->highest_id=highest;s->bounded=bounded;
    if(bounded){const cJSON *b=get(j,"boundary");const char *const bk[]={"impacts","impact_loss_j","deposition_loss_j"};unsigned long long impacts;
        if(!ps_json_keys(b,bk,3)||!ps_json_u64(get(b,"impacts"),&impacts)||!ps_scalar(get(b,"impact_loss_j"),&s->impact_loss,1e24)||s->impact_loss<0||
           !ps_scalar(get(b,"deposition_loss_j"),&s->deposition_loss,1e24)||s->deposition_loss<0)return "artifact_boundary";
        if(impacts>completed*PS_PARTICLE_CAP*PS_IMPACT_CAP)return "artifact_boundary";
        s->impacts=impacts;
    }
    const cJSON *counts=get(j,"counts"),*masses=get(j,"masses"),*particles=get(j,"particles"),*tracks=get(j,"tracks");
    if(!cJSON_IsArray(counts)||cJSON_GetArraySize(counts)!=4||!cJSON_IsArray(masses)||cJSON_GetArraySize(masses)!=4||
       !cJSON_IsArray(particles)||cJSON_GetArraySize(particles)>(int)PS_PARTICLE_CAP||!cJSON_IsArray(tracks)||cJSON_GetArraySize(tracks)>(int)PS_TRACK_CAP)return "artifact_particles";
    uint64_t *cv[]={&s->initial_count,&s->created_count,&s->escaped_count,&s->removed_count};
    const cJSON *p=counts->child;for(unsigned i=0;i<4;i++,p=p->next){unsigned long long v;if(!ps_json_u64(p,&v))return "artifact_ledger";*cv[i]=v;}
    double *mv[]={&s->initial_mass,&s->created_mass,&s->escaped_mass,&s->removed_mass};
    p=masses->child;for(unsigned i=0;i<4;i++,p=p->next)if(!ps_scalar(p,mv[i],1e24)||*mv[i]<0)return "artifact_ledger";
    double initial=0;for(unsigned i=0;i<spec->count;i++)initial+=spec->initial[i].mass;
    if(s->initial_count!=spec->count||s->initial_mass!=initial||(spec->count&&highest<spec->initial[spec->count-1].id))return "artifact_ledger";
    for(p=particles->child;p;p=p->next) {
        PsParticle v;if(!cJSON_IsString(p)||!ps_particle_unrow(p->valuestring,&v)||v.id>highest||!ps_particle_inside(&spec->world,&v)||
           (s->count&&v.id<=s->live[s->count-1].id))return "artifact_particles";
        if(ps_boundary_particle(&spec->world,&v,0))return "artifact_boundary";
        if(ps_field_particle(&spec->world.field,&v,completed*spec->world.field.step))return "artifact_field";
        s->live[s->count++]=v;
    }
    if(contact){if(!ps_contact_ledger_decode(get(j,"contact"),&s->contact,completed)||s->count!=spec->count||s->created_count||s->removed_count||s->escaped_count||s->impacts||s->impact_loss||s->deposition_loss)return "artifact_contact";
        const char *error=ps_contact_state_valid(&spec->world,s->live,s->count);if(error)return error;
        for(unsigned k=0;k<s->count;k++)if(s->live[k].id!=spec->initial[k].id||s->live[k].mass!=spec->initial[k].mass||s->live[k].radius!=spec->initial[k].radius||s->live[k].material!=spec->initial[k].material)return "artifact_contact";
    }else for(unsigned k=0;k<s->count;k++)if(s->live[k].rotational)return "artifact_contact";
    if(!ps_ledger_valid(s))return "artifact_ledger";
    for(p=tracks->child;p;p=p->next) {
        const char *const tk[]={"id","total","entries"};unsigned long long id,total;
        if(!ps_json_keys(p,tk,3)||!ps_json_u64(get(p,"id"),&id)||!id||id>highest||
           !ps_json_u64(get(p,"total"),&total)||!total||total>completed+2)return "artifact_trajectory";
        for(unsigned i=0;i<s->track_count;i++)if(s->tracks[i].id==id)return "artifact_trajectory";
        const cJSON *rows=get(p,"entries");unsigned count=(unsigned)(total>PS_TRACK_SAMPLES?PS_TRACK_SAMPLES:total);
        if(!cJSON_IsArray(rows)||cJSON_GetArraySize(rows)!=(int)count)return "artifact_trajectory";
        PsTrajectory *t=&s->tracks[s->track_count++];t->id=id;t->total=total;t->count=count;
        unsigned k=0;for(const cJSON *row=rows->child;row;row=row->next,k++) {
            PsTrajectoryEntry *e=&t->entries[k];
            if(!entry(row,e)||e->particle.id!=id||e->sample>completed||(k&&e->sample<t->entries[k-1].sample))return "artifact_trajectory";
            if(!!e->particle.rotational!=contact||(contact&&!ps_angular_valid(&e->particle)))return "artifact_contact";
            if(ps_field_particle(&spec->world.field,&e->particle,e->sample*spec->world.field.step))return "artifact_field";
            if(ps_boundary_particle(&spec->world,&e->particle,0))return "artifact_boundary";
            if(e->event==5&&(!bounded||!e->particle.deposited))return "artifact_trajectory";
            if(e->event!=4&&!ps_particle_inside(&spec->world,&e->particle))return "artifact_trajectory";
            if(e->event==4&&ps_particle_inside(&spec->world,&e->particle))return "artifact_trajectory";
            if(k&&(e->event==0||e->event==2||(e->event==1&&e->sample<=t->entries[k-1].sample)))return "artifact_trajectory";
            if(k&&t->entries[k-1].particle.deposited){char before[768],after[768];
                if(!e->particle.deposited||e->event==5||!ps_particle_row(&t->entries[k-1].particle,before,sizeof(before))||!ps_particle_row(&e->particle,after,sizeof(after))||strcmp(before,after))return "artifact_trajectory";}
            if(k&&(t->entries[k-1].event==3||t->entries[k-1].event==4))return "artifact_trajectory";
            if((e->event==0&&e->sample!=0)||(e->event==1&&e->sample==0))return "artifact_trajectory";
        }
        const PsParticle *live=ps_particle_find(s,id);const PsTrajectoryEntry *last=&t->entries[count-1];
        if(live) {
            char a[768],b[768];if(last->event==3||last->event==4||!ps_particle_row(live,a,sizeof(a))||!ps_particle_row(&last->particle,b,sizeof(b))||strcmp(a,b))return "artifact_trajectory";
        } else if(last->event!=3&&last->event!=4)return "artifact_trajectory";
    }
    for(unsigned i=0;i<spec->tracked_count;i++) {
        unsigned k=0;for(;k<s->track_count&&s->tracks[k].id!=spec->tracked[i];k++);
        if(k==s->track_count)return "artifact_trajectory";
    }
    if(contact){
        if(spec->world.contact.enabled==5&&ps_three_state(&spec->world,s->live,s->count))return "artifact_three_state";
        unsigned expected=s->count?(s->count*(s->count-1)/2+s->count*spec->world.plane_count):0;
        if(completed&&(s->contact.constraints!=expected||(spec->world.contact.enabled>=2?s->contact.sweeps>spec->world.contact.sweeps:s->contact.sweeps!=spec->world.contact.sweeps)))return "artifact_contact";
        if(s->track_count!=spec->tracked_count)return "artifact_contact";
        for(unsigned i=0;i<s->count;i++)if(!completed){char a[768],b[768];if(!ps_particle_row(&s->live[i],a,sizeof(a))||!ps_particle_row(&spec->initial[i],b,sizeof(b))||strcmp(a,b))return "artifact_contact";}
        for(unsigned i=0;i<s->track_count;i++){
            const PsTrajectory *t=&s->tracks[i];if(t->id!=spec->tracked[i]||t->total!=completed+1)return "artifact_contact";
            const PsParticle *initial=NULL;for(unsigned k=0;k<spec->count;k++)if(spec->initial[k].id==t->id)initial=&spec->initial[k];if(!initial)return "artifact_contact";
            for(unsigned k=0;k<t->count;k++){const PsTrajectoryEntry *e=&t->entries[k];if(e->sample!=t->total-t->count+k||e->event!=(e->sample?1u:0u)||e->particle.mass!=initial->mass||e->particle.radius!=initial->radius||e->particle.material!=initial->material||ps_contact_state_valid(&spec->world,&e->particle,1))return "artifact_contact";}
        }
    }
    return NULL;
}
