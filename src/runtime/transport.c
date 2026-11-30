#include "transport.h"
#include <stdlib.h>
/* Single request is a complete stdin document; agent messages are NDJSON.
 * Oversized agent frames are drained through newline before the next request. */
int ps_transport(PsSession *session,FILE *input,FILE *output,int agent) {
    char *bytes=malloc(PS_REQUEST_BYTES+1u);
    if(!bytes)return 3;
    int last=0;
    for(;;) {
        size_t length=0;int c=EOF,too_large=0;
        while((c=fgetc(input))!=EOF && !(agent&&c=='\n')) {
            if(length<PS_REQUEST_BYTES)bytes[length++]=(char)c;else too_large=1;
        }
        if(ferror(input)){free(bytes);return 3;}
        if(agent&&c==EOF&&!length&&!too_large)break;
        char reply[PS_REPLY_BYTES];
        last=ps_dispatch(session,too_large?NULL:bytes,length,reply);
        if(fputs(reply,output)==EOF||fputc('\n',output)==EOF||fflush(output)==EOF){free(bytes);return 3;}
        if(!agent||c==EOF)break;
    }
    free(bytes);
    /* Agent command refusals are per-message; the stream itself remains usable. */
    return agent?0:last;
}
