/* Put ahead of the three eSpeak files that load its data. Each makes room for
   a whole file, reads the file into it, and never writes to it again. Here the
   files are already in memory, as part of the image, so the room they are
   given is the file itself, the reading is done, and there is nothing to free.
   That saves a second copy of it all, 440 KB, which the looper has instead. */
#ifndef TALLFREE_BORROW_H
#define TALLFREE_BORROW_H

#include <stdio.h>
#include <stdlib.h>

void  *rom_borrow(size_t size);
size_t rom_fread(void *to, size_t size, size_t n, FILE *f);
void   rom_free(void *p);

#define malloc(n)          rom_borrow(n)
#define fread(p, s, n, f)  rom_fread(p, s, n, f)
#define free(p)            rom_free(p)

#endif
