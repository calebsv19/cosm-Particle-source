#if defined(__APPLE__)
#define _DARWIN_C_SOURCE
#endif
#define _POSIX_C_SOURCE 200809L
#include "store.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
int ps_path_valid(const char *path) {
    if(!path||path[0]!='/'||strlen(path)>=PS_PATH_BYTES||!path[1])return 0;
    const char *begin=path+1;
    for(const unsigned char *p=(const unsigned char *)path;*p;p++)if(*p<32||*p==127)return 0;
    for(const char *p=begin;;p++)if(*p=='/'||!*p) {
        size_t n=(size_t)(p-begin);
        if(!n||n>255||(n==1&&begin[0]=='.')||(n==2&&!memcmp(begin,"..",2)))return 0;
        if(!*p)break;
        begin=p+1;
    }
    return 1;
}
static int parent(const char *path,char name[256]) {
    if(!ps_path_valid(path))return -1;
    char copy[PS_PATH_BYTES];strcpy(copy,path+1);
    int dir=open("/",O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(dir<0)return -1;
    char *part=copy,*slash;
    while((slash=strchr(part,'/'))) {
        *slash=0;int next=openat(dir,part,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
        close(dir);if(next<0)return -1;dir=next;part=slash+1;
    }
    strcpy(name,part);return dir;
}
const char *ps_file_read(const char *path,char **bytes,size_t *length) {
    char name[256];int dir=parent(path,name);if(dir<0)return "file_parent_refused";
    int fd=openat(dir,name,O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);close(dir);
    if(fd<0)return "file_open_refused";
    struct stat before,after;
    if(fstat(fd,&before)||!S_ISREG(before.st_mode)||before.st_size<=0||before.st_size>PS_FILE_BYTES){close(fd);return "file_type_or_size";}
    size_t n=(size_t)before.st_size;char *data=malloc(n+1);
    if(!data){close(fd);return "file_allocation";}
    size_t used=0;
    while(used<n){ssize_t got=read(fd,data+used,n-used);if(got<0&&errno==EINTR)continue;if(got<=0)break;used+=(size_t)got;}
    char extra;ssize_t tail=read(fd,&extra,1);
    int ok=used==n&&tail==0&&!fstat(fd,&after)&&before.st_size==after.st_size&&
        before.st_mtime==after.st_mtime&&before.st_ctime==after.st_ctime;
    if(close(fd))ok=0;
    if(!ok||memchr(data,0,n)){free(data);return "file_read_changed_or_invalid";}
    data[n]=0;*bytes=data;*length=n;return NULL;
}
const char *ps_file_write_new(const char *path,const char *bytes,size_t length,PsPublication *out,int fault) {
    if(!length||length>PS_FILE_BYTES)return "file_size";
    char name[256];int dir=parent(path,name);if(dir<0)return "file_parent_refused";
    /* Exclusive random sibling inside the already-opened parent; no path traversal. */
    char temp[64];int fd=-1;
    FILE *random=fopen("/dev/urandom","rb");unsigned char token[16];
    if(!random){close(dir);return "file_random";}
    size_t got=fread(token,1,sizeof(token),random);int random_closed=fclose(random);
    if(got!=sizeof(token)||random_closed){close(dir);return "file_random";}
    strcpy(temp,".particle-sim-");
    for(unsigned i=0;i<16;i++)(void)snprintf(temp+14+2*i,3,"%02x",token[i]);
    fd=openat(dir,temp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
    if(fd<0){close(dir);return "file_stage_open";}
    size_t used=0;const char *error=NULL;
    while(used<length) {
        size_t amount=length-used;if(fault==1&&amount>7)amount=7;
        ssize_t n=write(fd,bytes+used,amount);
        if(n<0&&errno==EINTR)continue;
        if(n<=0){error="file_stage_write";break;}
        used+=(size_t)n;if(fault==1){error="file_stage_write";break;}
    }
    if(!error&&(fault==2||fsync(fd)))error="file_stage_sync";
    if(close(fd)&&!error)error="file_stage_close";
    if(!error&&(fault==3||linkat(dir,temp,dir,name,0)))error="file_publish_refused";
    PsPublication receipt={0,0};
    receipt.temporary_removed=!unlinkat(dir,temp,0);
    if(!error)receipt.directory_synced=fault!=4&&!fsync(dir);
    close(dir);
    if(error)return error;
    *out=receipt;return NULL;
}
