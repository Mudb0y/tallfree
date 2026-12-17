#ifndef TALLFREE_QUICK_H
#define TALLFREE_QUICK_H

/* Speech faster than eSpeak will go, at the pitch it was made. */
void quick_start(int percent);               /* 100 leaves it alone; to 300 */
void quick_push(const short *s, int n, void (*out)(short *s, int n));
void quick_end(void (*out)(short *s, int n));

#endif
