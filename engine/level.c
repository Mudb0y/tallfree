/* A voice's own gain, then a compressor, so that a loud vowel does not jump
   out over a quiet consonant, then a limiter, so that nothing ever clips.

   The limiter looks ahead: the sound waits in a short queue while its peaks
   are read, and the gain is already down when a peak comes out. The gain is
   the lowest any peak in the queue asks for, averaged over the queue's
   length, which slides down to it in time and never steps. */

#include <math.h>
#include <string.h>
#include "level.h"

#define RATE      22050.0f
#define AHEAD     48                         /* 2.2 ms of queue */
#define CEILING   29200.0f                   /* 1 dB under full */
#define THRESHOLD 4600.0f                    /* 17 dB under, of the RMS */
#define SLOPE     0.6f                       /* what is over, less 60%: 2.5 to 1 */
#define MAKEUP    1.25f
#define ATTACK    (1.0f / (0.004f * RATE))
#define RELEASE   (1.0f / (0.090f * RATE))
#define RECOVER   (1.0f / (0.060f * RATE))
#define BLOCK     256

static float gain, power, squash, recent;
static float queue[AHEAD], want[AHEAD], slide[AHEAD], slid;
static int at;

void level_start(int percent)
{
    int i;

    gain = (float)percent / 100.0f;
    power = 0.0f;
    squash = recent = 1.0f;
    at = 0;
    slid = (float)AHEAD;
    for (i = 0; i < AHEAD; i++) {
        queue[i] = 0.0f;
        want[i] = slide[i] = 1.0f;
    }
}

static float compress(float x)
{
    float target = 1.0f;

    /* The loudness over about 10 ms, and how far that is over. */
    power += (x * x - power) * (1.0f / (0.010f * RATE));
    if (power > THRESHOLD * THRESHOLD)
        target = powf(THRESHOLD * THRESHOLD / power, SLOPE * 0.5f);
    squash += (target - squash) * (target < squash ? ATTACK : RELEASE);
    return x * squash * MAKEUP;
}

static short limit(float x)
{
    float peak = fabsf(x), low, y;
    int i;

    want[at] = peak > CEILING ? CEILING / peak : 1.0f;
    low = want[at];
    for (i = 0; i < AHEAD; i++)
        if (want[i] < low)
            low = want[i];
    recent = low < recent ? low : recent + (low - recent) * RECOVER;
    slid += recent - slide[at];
    slide[at] = recent;
    y = queue[at];
    queue[at] = x;
    at = (at + 1) % AHEAD;
    y *= slid / (float)AHEAD;
    return (short)(y > 32767.0f ? 32767.0f : y < -32768.0f ? -32768.0f : y);
}

void level_push(const short *s, int n, void (*out)(short *, int))
{
    short done[BLOCK];

    while (n > 0) {
        int k = n < BLOCK ? n : BLOCK, i;

        for (i = 0; i < k; i++)
            done[i] = limit(compress((float)s[i] * gain));
        out(done, k);
        s += k;
        n -= k;
    }
}

void level_end(void (*out)(short *, int))
{
    short done[AHEAD];
    int i;

    for (i = 0; i < AHEAD; i++)
        done[i] = limit(0.0f);
    out(done, AHEAD);
}
