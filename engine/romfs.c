/* eSpeak reads its data with fopen. On the instrument there is nothing to
   open, so sys.c sends the C library's calls here, and the files are the
   ones linked into the image. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "romfs.h"

#define OPEN 4

static struct {
    const struct rom_file *file;
    long at;
} open_files[OPEN];

/* The path below ROM_ROOT, or NULL for one that is not ours. */
static const char *below(const char *path)
{
    size_t n = sizeof ROM_ROOT - 1;

    if (strncmp(path, ROM_ROOT, n) != 0)
        return NULL;
    if (path[n] == 0)
        return path + n;
    return path[n] == '/' ? path + n + 1 : NULL;
}

static const struct rom_file *find(const char *path)
{
    const char *name = below(path);
    int i;

    if (name != NULL)
        for (i = 0; i < rom_files_count; i++)
            if (strcmp(rom_files[i].name, name) == 0)
                return &rom_files[i];
    return NULL;
}

int rom_open(const char *path)
{
    const struct rom_file *f = find(path);
    int i;

    if (f != NULL)
        for (i = 0; i < OPEN; i++)
            if (open_files[i].file == NULL) {
                open_files[i].file = f;
                open_files[i].at = 0;
                return ROM_FD + i;
            }
    return -1;
}

static int slot(int fd)
{
    int i = fd - ROM_FD;

    return i >= 0 && i < OPEN && open_files[i].file != NULL ? i : -1;
}

int rom_read(int fd, void *buf, int len)
{
    int i = slot(fd);
    long left;

    if (i < 0)
        return -1;
    left = open_files[i].file->size - open_files[i].at;
    if (len > left)
        len = (int)left;
    if (len <= 0)
        return 0;
    memcpy(buf, open_files[i].file->data + open_files[i].at, (size_t)len);
    open_files[i].at += len;
    return len;
}

long rom_size(int fd)
{
    int i = slot(fd);

    return i < 0 ? -1 : open_files[i].file->size;
}

long rom_seek(int fd, long off, int whence)
{
    int i = slot(fd);

    if (i < 0)
        return -1;
    if (whence == SEEK_CUR)
        off += open_files[i].at;
    else if (whence == SEEK_END)
        off += open_files[i].file->size;
    if (off < 0 || off > open_files[i].file->size)
        return -1;
    open_files[i].at = off;
    return off;
}

int rom_close(int fd)
{
    int i = slot(fd);

    if (i < 0)
        return -1;
    open_files[i].file = NULL;
    return 0;
}

long rom_stat(const char *path)
{
    const struct rom_file *f = find(path);
    const char *name = below(path);
    size_t n;
    int i;

    if (f != NULL)
        return f->size;
    if (name == NULL)
        return -1;
    n = strlen(name);
    while (n > 0 && name[n - 1] == '/')
        n--;
    if (n == 0)
        return -2;
    for (i = 0; i < rom_files_count; i++)
        if (strncmp(rom_files[i].name, name, n) == 0 && rom_files[i].name[n] == '/')
            return -2;
    return -1;
}

/* mkrom.py lays the files out in the table's order. */
static int in_image(const void *p)
{
    const struct rom_file *last = &rom_files[rom_files_count - 1];

    return (const unsigned char *)p >= rom_files[0].data
        && (const unsigned char *)p < last->data + last->size;
}

void *rom_borrow(size_t size)
{
    int i;

    for (i = 0; i < OPEN; i++)
        if (open_files[i].file != NULL && open_files[i].at == 0
            && open_files[i].file->size == (long)size)
            return (void *)open_files[i].file->data;
    return malloc(size);
}

size_t rom_fread(void *to, size_t size, size_t n, FILE *f)
{
    return in_image(to) ? n : fread(to, size, n, f);
}

void rom_free(void *p)
{
    if (!in_image(p))
        free(p);
}
