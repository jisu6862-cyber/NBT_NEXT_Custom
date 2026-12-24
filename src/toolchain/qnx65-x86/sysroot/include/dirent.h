/* dirent.h - written for this environment, not from the SDP */
#ifndef QNXINC_DIRENT_H
#define QNXINC_DIRENT_H
#include "qnx_libc.h"
/* d_name at offset 20 (native_service: readdir() + 0x14) */
struct dirent { ino_t d_ino; ino_t d_ino_hi; off_t d_offset; off_t d_offset_hi; short d_reclen; short d_namelen; char d_name[1]; };
typedef struct _dir DIR;
#ifdef __cplusplus
extern "C" {
#endif
DIR *opendir(const char *); struct dirent *readdir(DIR *); int closedir(DIR *);
#ifdef __cplusplus
}
#endif
#endif
