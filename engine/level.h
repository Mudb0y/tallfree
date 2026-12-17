#ifndef TALLFREE_LEVEL_H
#define TALLFREE_LEVEL_H

/* The end of the speech's chain: one loudness for every voice, a compressor
   and a limiter. gain is in percent. */
void level_start(int gain);
void level_push(const short *s, int n, void (*out)(short *s, int n));
void level_end(void (*out)(short *s, int n));   /* what the limiter still holds */

#endif
