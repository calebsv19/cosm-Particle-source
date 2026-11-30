#ifndef PS_TRANSPORT_H
#define PS_TRANSPORT_H
#include <stdio.h>
#include "command.h"
int ps_transport(PsSession *session,FILE *input,FILE *output,int agent);
#endif
