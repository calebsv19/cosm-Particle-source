#ifndef PS_JSON_H
#define PS_JSON_H
#include <stddef.h>
#include "cJSON.h"
#define PS_REQUEST_BYTES (1024u * 1024u)
#define PS_PARSE_BYTES (4u * 1024u * 1024u)
#define PS_JSON_NODES 4096u
#define PS_JSON_DEPTH 16u
#define PS_OBJECT_MEMBERS 64u
/* Serial parser: hooks are scoped to a single call, restored before return. */
typedef struct { void *arena; cJSON *root; const char *error; size_t allocations; } PsJson;
int ps_json_parse(PsJson *parsed, const char *bytes, size_t length, long fail_after);
int ps_json_parse_file(PsJson *parsed,const char *bytes,size_t length,long fail_after);
int ps_json_parse_physical(PsJson *parsed,const char *bytes,size_t length,long fail_after);
void ps_json_close(PsJson *parsed);
int ps_json_keys(const cJSON *object, const char *const *keys, size_t count);
int ps_json_u64(const cJSON *value, unsigned long long *out);
#endif
