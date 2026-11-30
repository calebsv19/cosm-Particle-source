#ifndef PS_RECORDING_H
#define PS_RECORDING_H
#include "../runtime/command.h"
#define PS_RECORD_BODIES 8u
#define PS_RECORD_FRAMES 4097u
#define PS_RECORD_FILE_BYTES (16u*1024u*1024u)
typedef enum { PS_RECORD_CAPTURING=1,PS_RECORD_COMPLETE,PS_RECORD_STOPPED,PS_RECORD_EXHAUSTED } PsRecordStatus;
typedef struct { uint64_t step,ticks;unsigned count;PsParticle bodies[PS_RECORD_BODIES]; } PsRecordFrame;
typedef struct {
 char name[257],engine[65],scenario[65],instance[33];
 uint64_t first_revision,last_revision,generation,domain,rate,step_ticks,total_steps;
 PsWorld visual_world;PsRecordStatus status;unsigned count;PsRecordFrame *frames;
} PsRecording;
_Static_assert(sizeof(PsRecordFrame)*PS_RECORD_FRAMES<=8u*1024u*1024u,"recording frame budget");
const char *ps_recording_begin(const PsSession *,PsRecording **);
const char *ps_recording_append(PsRecording *,const PsSession *);
void ps_recording_stop(PsRecording *);
void ps_recording_free(PsRecording *);
const char *ps_recording_status(const PsRecording *);
const char *ps_recording_validate(const PsRecording *);
const char *ps_recording_save(const PsRecording *,const char *);
const char *ps_recording_open(const char *,PsRecording **);
#endif
