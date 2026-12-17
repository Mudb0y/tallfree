/* eSpeak stops at 450 words a minute, and people who live with a screen
   reader go well past that. Squeezing its sound closer together would raise
   the voice like a tape run fast, so this takes out whole cycles of the voice
   instead: it finds how long one cycle is, fades that cycle into the one
   after it, and the two become one. The faster, the more often. */

#include <stdlib.h>
#include <string.h>
#include "quick.h"

#define RATE     22050
#define SHORTEST (RATE / 400)                /* a cycle of the highest voice */
#define LONGEST  (RATE / 65)                 /* and of the lowest */
#define STORE    4096
#define SKIP     4                           /* samples stepped in looking */

static short store[STORE];
static int held, rate = 100;
static int plain;                            /* samples to pass on untouched */

void quick_start(int percent)
{
    rate = percent < 100 ? 100 : percent > 300 ? 300 : percent;
    held = plain = 0;
}

/* The shift at which the sound best matches itself: coarsely, then by the
   sample around the best of those. */
static int cycle(const short *s)
{
    int best = SHORTEST, pass, from = SHORTEST, to = LONGEST, step = SKIP;

    for (pass = 0; pass < 2; pass++) {
        long long least = -1;
        int k, i, found = best;

        for (k = from; k <= to; k += step) {
            long long sum = 0;

            for (i = 0; i < k; i += SKIP)
                sum += abs(s[i] - s[i + k]);
            sum = sum * 1024 / ((k + SKIP - 1) / SKIP);
            if (least < 0 || sum < least) {
                least = sum;
                found = k;
            }
        }
        best = found;
        from = best - SKIP < SHORTEST ? SHORTEST : best - SKIP;
        to = best + SKIP > LONGEST ? LONGEST : best + SKIP;
        step = 1;
    }
    return best;
}

static void drop(int n)
{
    held -= n;
    memmove(store, store + n, (size_t)held * sizeof *store);
}

static void work(void (*out)(short *, int))
{
    while (held > 0) {
        int k, n, i;

        if (plain > 0) {
            n = plain < held ? plain : held;
            out(store, n);
            plain -= n;
            drop(n);
            continue;
        }
        if (held < 2 * LONGEST)
            return;
        k = cycle(store);
        /* A cycle and a bit in, the bit out: in over out is the rate. Above
           double, only part of a cycle is kept; below, some is left alone. */
        n = rate >= 200 ? k * 100 / (rate - 100) : k;
        for (i = 0; i < n; i++)
            store[i] = (short)((store[i] * (n - i) + store[i + k] * i) / n);
        out(store, n);
        drop(n + k);
        if (rate < 200)
            plain = k * (200 - rate) / (rate - 100);
    }
}

void quick_push(const short *s, int n, void (*out)(short *, int))
{
    while (n > 0) {
        int k = STORE - held < n ? STORE - held : n;

        memcpy(store + held, s, (size_t)k * sizeof *s);
        held += k;
        s += k;
        n -= k;
        work(out);
    }
}

/* What is left is too short to look for a cycle in, and goes as it is. */
void quick_end(void (*out)(short *, int))
{
    if (held > 0)
        out(store, held);
    held = 0;
}
