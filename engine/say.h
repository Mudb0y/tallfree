#ifndef TALLFREE_SAY_H
#define TALLFREE_SAY_H

#include <stddef.h>

#define SPEECH_RATE 22050u                   /* samples a second, mono */

/* The speaker, in say.c. A change to how it speaks is taken up by the next
   phrase, so it can be asked for at any time, even by what target_audio
   calls in the middle of one. */
int  speech_open(int frame_samples);
int  speech_say(const char *text);
int  speech_busy(void);
void speech_stop(void);                      /* the phrase being made, abandoned */
void speech_close(void);
void speech_speed(int speed);                /* 0 to 250 */
void speech_pitch(int pitch);                /* 0 to 100 */
void speech_voice(int which);                /* into say_voices */
void speech_accent(int which);               /* into say_accents */
void speech_level(int percent);              /* over the voice's own, for levels.py */

/* The menu's lists, written by espeak/mkrom.py: the file, kept in
   TALLFREE.CFG, the name said, and for a voice how much louder or quieter it
   is played than eSpeak makes it, in percent, so that all are as loud. */
struct say_choice {
    const char *key, *name;
    int level;
};
extern const struct say_choice say_voices[], say_accents[];
extern const int say_voices_count, say_accents_count;

/* What each target supplies. */
int  target_main(void);
void target_audio(const short *samples, size_t n);
void target_done(int rc);

#endif
