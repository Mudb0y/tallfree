/* eSpeak lists a folder of voices only when a voice cannot be found by its
   file, which say.c never lets happen; newlib has no folders to list. */
#ifndef TALLFREE_DIRENT_H
#define TALLFREE_DIRENT_H

struct dirent { char d_name[64]; };
typedef struct tallfree_dir DIR;

static inline DIR *opendir(const char *path) { (void)path; return 0; }
static inline struct dirent *readdir(DIR *dir) { (void)dir; return 0; }
static inline int closedir(DIR *dir) { (void)dir; return 0; }

#endif
