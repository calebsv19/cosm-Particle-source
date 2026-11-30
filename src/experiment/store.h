#ifndef PS_STORE_H
#define PS_STORE_H
#include <stddef.h>
#define PS_PATH_BYTES 4096u
#define PS_FILE_BYTES (16u*1024u*1024u)
#define PS_ENCODE_BYTES (1024u*1024u)
typedef struct { int directory_synced, temporary_removed; } PsPublication;
int ps_path_valid(const char *path);
const char *ps_file_read(const char *path,char **bytes,size_t *length);
/* Create-only publication. Any error precedes publication; post-link sync/cleanup
 * status is returned as a success receipt, never an ambiguous refusal. */
const char *ps_file_write_new(const char *path,const char *bytes,size_t length,PsPublication *out,int fault);
#endif
