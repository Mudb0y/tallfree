#ifndef TALLFREE_ROMFS_H
#define TALLFREE_ROMFS_H

#include <stdio.h>

/* eSpeak's data files, built into the image by espeak/mkrom.py and read
   through the C library as files under ROM_ROOT. */
#define ROM_ROOT "/espeak"

struct rom_file {
    const char *name;                        /* under ROM_ROOT, no leading / */
    const unsigned char *data;
    long size;
};
extern const struct rom_file rom_files[];
extern const int rom_files_count;

#define ROM_FD 16                            /* the first handle of ours */

int  rom_open(const char *path);             /* a handle, or -1 */
int  rom_read(int fd, void *buf, int len);
long rom_seek(int fd, long off, int whence);
long rom_size(int fd);                       /* -1 for no such handle */
int  rom_close(int fd);
long rom_stat(const char *path);             /* size, -2 a folder, -1 neither */

/* For espeak/include/borrow.h: malloc, fread and free, but for a file just
   opened and not yet read, whose size is asked for, the file where it lies. */
void  *rom_borrow(size_t size);
size_t rom_fread(void *to, size_t size, size_t n, FILE *f);
void   rom_free(void *p);

#endif
