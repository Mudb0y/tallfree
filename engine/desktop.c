/* qemu.c's target on the computer doing the building, with real files behind
   the calls it makes of QEMU: what check.py holds the ARM build against. */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

int engine_main(void);

static FILE *files[8];

int sh_open(const char *path, int mode)
{
    int i;

    for (i = 1; i < 8; i++)
        if (files[i] == NULL) {
            files[i] = fopen(path, mode & 4 ? "wb" : "rb");
            return files[i] != NULL ? i : -1;
        }
    return -1;
}

int sh_write(int fd, const void *buf, int len)
{
    return (int)fwrite(buf, 1, (size_t)len, files[fd]);
}

int sh_read(int fd, void *buf, int len)
{
    return (int)fread(buf, 1, (size_t)len, files[fd]);
}

int sh_flen(int fd)
{
    long n;

    fseek(files[fd], 0, SEEK_END);
    n = ftell(files[fd]);
    rewind(files[fd]);
    return (int)n;
}

int sh_close(int fd)
{
    int rc = fclose(files[fd]);

    files[fd] = NULL;
    return rc;
}

uint32_t sys_heap_used(void)
{
    return 0;
}

int main(void)
{
    return engine_main();
}
