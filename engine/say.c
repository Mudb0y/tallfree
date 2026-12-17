/* eSpeak NG as a speaker: opened once, it says phrase after phrase and hands
   each buffer of samples to the target as it is made.

   What is done with the phrases is the target's: under QEMU one sentence goes
   to a file, on the instrument a service speaks what the screen draws.

   This file links with eSpeak NG, which is under the GNU General Public
   License, version 3 or later; see espeak/README.md. */

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <espeak-ng/espeak_ng.h>
#include <espeak-ng/speak_lib.h>
#include "quick.h"
#include "romfs.h"
#include "say.h"

#ifndef SPEECH_DATA                          /* the desktop reads real files */
#define SPEECH_DATA ROM_ROOT
#endif

#define FRAME_MAX 4096
#define FASTEST   450                        /* eSpeak's own limit */

static int frame = 512;
static char text[4096];
static int waiting, stopping;
static int squeeze = 100;                    /* what quick.c adds, percent */

/* As asked for, and as eSpeak last had them. */
static struct how { int speed, pitch, voice, accent; } want = { 50, 50, 0, 0 },
    have = { -1, -1, -1, -1 };

/* The last step for every sample: the voice's own level, then the target, in
   the target's size. */
static void hand_over(short *s, int n)
{
    int level = say_voices[have.voice].level, i;

    for (i = 0; i < n; i++) {
        int v = s[i] * level / 100;
        s[i] = (short)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
    while (n > 0 && !stopping) {
        int k = n < frame ? n : frame;

        target_audio(s, (size_t)k);
        s += k;
        n -= k;
    }
}

/* eSpeak's buffer; answering 1 ends the phrase. */
static int on_samples(short *wav, int n, espeak_EVENT *events)
{
    (void)events;
    if (wav == NULL || stopping)
        return stopping;
    if (squeeze > 100)
        quick_push(wav, n, hand_over);
    else
        hand_over(wav, n);
    return stopping;
}

/* The speed setting, 0 to 250, in words a minute. The numbers are what make a
   phrase last as long as OpenEVV took over it at the same setting, so a speed
   saved before eSpeak still sounds right, up to 135; past that OpenEVV was too
   fast to follow, and this climbs gently instead. */
static int words_a_minute(int speed)
{
    static const struct { int speed, words; } at[] = {
        { 0, 80 }, { 25, 95 }, { 50, 154 }, { 75, 245 }, { 100, 410 }, { 135, 780 }, { 250, 1100 },
    };
    int i = 1;

    while (speed > at[i].speed)
        i++;
    return at[i - 1].words + (speed - at[i - 1].speed) * (at[i].words - at[i - 1].words)
                             / (at[i].speed - at[i - 1].speed);
}

/* The voice is asked for by its file. Asked for by name, eSpeak would want to
   list every voice it has, and there are no folders here to list. */
static int take_voice(void)
{
    char path[160];
    const char *voice = say_voices[want.voice].key;

    snprintf(path, sizeof path, "%s/lang/gmw/%s%s%s", SPEECH_DATA,
             say_accents[want.accent].key, *voice ? "+" : "", voice);
    if (espeak_ng_SetVoiceByFile(path) != ENS_OK) {
        printf("engine: no voice %s\n", path);
        return -1;
    }
    return 0;
}

static void take_settings(void)
{
    if (want.voice != have.voice || want.accent != have.accent) {
        take_voice();
        have.speed = have.pitch = -1;
    }
    if (want.speed != have.speed) {
        int words = words_a_minute(want.speed);

        squeeze = words > FASTEST ? words * 100 / FASTEST : 100;
        espeak_ng_SetParameter(espeakRATE, words > FASTEST ? FASTEST : words, 0);
    }
    if (want.pitch != have.pitch)
        espeak_ng_SetParameter(espeakPITCH, want.pitch, 0);
    have = want;
}

int speech_open(int frame_samples)
{
    if (frame_samples >= 64 && frame_samples <= FRAME_MAX)
        frame = frame_samples;
    espeak_ng_InitializePath(SPEECH_DATA);
    if (espeak_ng_Initialize(NULL) != ENS_OK) {
        printf("engine: no speech data\n");
        return -1;
    }
    /* A breathy voice has noise in it, which eSpeak seeds from the clock. From
       one seed it is the same noise every time, so check.py can compare it. */
    espeak_ng_SetRandSeed(1);
    if (espeak_ng_InitializeOutput(ENOUTPUT_MODE_SYNCHRONOUS, 0, NULL) != ENS_OK) {
        printf("engine: output buffer refused\n");
        return -1;
    }
    espeak_SetSynthCallback(on_samples);
    if (take_voice())
        return -1;
    take_settings();
    return 0;
}

int speech_say(const char *phrase)
{
    strncpy(text, phrase, sizeof text - 1);
    text[sizeof text - 1] = 0;
    waiting = 1;
    stopping = 0;
    return 0;
}

/* Makes the phrase handed over, all of it, and answers whether anything is
   still to come, which by then it is not. target_audio is called meanwhile
   and may call speech_stop. */
int speech_busy(void)
{
    if (waiting) {
        waiting = 0;
        take_settings();
        quick_start(squeeze);
        if (espeak_ng_Synthesize(text, strlen(text) + 1, 0, POS_CHARACTER, 0,
                                 espeakCHARS_UTF8, NULL, NULL) != ENS_OK && !stopping)
            printf("engine: text refused\n");
        if (!stopping)
            quick_end(hand_over);
    }
    return 0;
}

void speech_stop(void)
{
    stopping = 1;
}

static int within(int v, int most)
{
    return v < 0 ? 0 : v > most ? most : v;
}

void speech_speed(int speed)   { want.speed = within(speed, 250); }
void speech_pitch(int pitch)   { want.pitch = within(pitch, 100); }
void speech_voice(int which)   { want.voice = within(which, say_voices_count - 1); }
void speech_accent(int which)  { want.accent = within(which, say_accents_count - 1); }

void speech_close(void)
{
    espeak_ng_Terminate();
}

static jmp_buf way_out;
static int exit_code;

__attribute__((noreturn)) void engine_exit(int code)
{
    exit_code = code;
    longjmp(way_out, 1);
}

int engine_main(void)
{
    int rc;

    if (setjmp(way_out) == 0)
        rc = target_main();
    else
        rc = exit_code;
    target_done(rc);
    return rc;
}
