/* What only the comparison run needs, under QEMU and on the desktop: the
   sentence from in.txt, and its
   samples to out.raw for check.py. */

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "say.h"

int  sh_open(const char *path, int mode);
int  sh_write(int fd, const void *buf, int len);
int  sh_close(int fd);
int  sh_read(int fd, void *buf, int len);
int  sh_flen(int fd);
uint32_t sys_heap_used(void);

/* Samples go to out.raw as the engine makes them, for check.py to hold
   against the desktop's. Kept off the heap, which holds no more than
   the instrument's: a store of the whole utterance ran out seven seconds in. */
static int out_fd = -1;
static size_t nsamples;

void target_audio(const short *s, size_t n)
{
    if (out_fd >= 0)
        sh_write(out_fd, s, (int)(n * sizeof *s));
    nsamples += n;
}

/* The text to speak, from in.txt beside the run if there is one. */
static const char *input(void)
{
    int fd = sh_open("in.txt", 0), n;
    char *t;

    if (fd < 0)
        return NULL;
    n = sh_flen(fd);
    t = malloc((size_t)n + 1);
    if (t == NULL || sh_read(fd, t, n) != n) {
        sh_close(fd);
        return NULL;
    }
    sh_close(fd);
    t[n] = 0;
    return t;
}

/* The buffer size the instrument uses, so the run shows it changes nothing. */
#define FRAME 512

int target_main(void)
{
    const char *text = input();

    if (text == NULL)
        text = "Hello, I am the SP four oh four, and I can talk now.";
    out_fd = sh_open("out.raw", 4 | 1);   /* "wb" */
    if (out_fd < 0)
        return 1;
    if (speech_open(FRAME))
        return 1;
    /* "#speed N", "#pitch N", "#voice N" and "#accent N" lines at the head of
       in.txt set how it is said, the last two by their place in the lists. */
    while (*text == '#') {
        static const struct { const char *name; void (*set)(int); } knobs[] = {
            { "#speed ", speech_speed }, { "#pitch ", speech_pitch },
            { "#voice ", speech_voice }, { "#accent ", speech_accent },
            { "#level ", speech_level },
        };
        size_t i;

        for (i = 0; i < sizeof knobs / sizeof knobs[0]; i++)
            if (strncmp(text, knobs[i].name, strlen(knobs[i].name)) == 0)
                knobs[i].set(atoi(text + strlen(knobs[i].name)));
        text = strchr(text, '\n');
        text = text ? text + 1 : "";
    }
    if (speech_say(text))
        return 1;
    while (speech_busy())
        ;
    speech_close();
    printf("engine: %u samples, heap %lu bytes\n", (unsigned)nsamples,
           (unsigned long)sys_heap_used());
    sh_close(out_fd);
    return 0;
}

void target_done(int rc)
{
    (void)rc;
}

void target_enter(void) { }
void target_leave(void) { }

int target_launch(int (*body)(void))
{
    return body();
}
