/* The speech settings: speed, pitch, voice, accent, volume, where the speech
   goes, screen reading and the knob wait, kept on the eMMC as
   B:/TALLFREE.CFG.

   Voice and accent are separate, so any voice speaks in any accent, and each
   says its own name as it is turned to. They are saved by name, not number,
   so a voice added to the list later does not move anybody's choice.

   Speech to is mains plus headphones, line 3 words 14 and 15 as always,
   which reach both, or headphones,
   words 8 and 9, which reach PHONES and nothing else. Headphones saved
   wins over TALLFREE.DEBUG's #out at every start; mains saved leaves the
   output to #out, so a debug card can still try the others.

   The knob wait is how long a value being turned, an effect's CUTOFF as
   CTRL 1 sweeps it, must hold still before it is said: 1200 ms by
   default, as it always was, from 0, each step said as it comes, to 2000,
   in steps of 100.

   SHIFT + EXIT opens the menu from any screen; the screen hook keeps EXIT
   and the VALUE knob and its press for it while it is open, and hands
   them here. Turning VALUE moves between settings; a press starts changing
   the one it is on, turning then changes it, spoken in the new setting at
   once, and another press goes back to choosing. EXIT saves and closes.

   Holding SHIFT + EXIT for a second turns screen reading off or on without
   the menu, saying which, and saves nothing: a restart brings back what the
   menu last saved, so a reader muted for one session cannot leave the unit
   silent for good.

   SHIFT held and EXIT tapped twice reads the whole screen: the first tap
   opens the menu, the second, within half a second, closes it unsaved and
   unannounced, and the screen hook reads everything showing. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "device.h"
#include "say.h"

int screen_say_text(const char *text);

enum { SPEED, PITCH, VOICE, ACCENT, VOLUME, OUTPUT, READING, KNOB_WAIT, SETTINGS };

static struct {
    const char *name, *key;
    int min, max, step, value;
} settings[SETTINGS] = {
    { "Speed", "speed", 0, 250, 5, 50 },
    { "Pitch", "pitch", 0, 100, 5, 50 },
    /* Their ends are the lists', set in settings_load. */
    { "Voice", "voice", 0, 0, 1, 0 },
    { "Accent", "accent", 0, 0, 1, 0 },
    /* Never silent: a menu turned down to nothing could not be found again. */
    { "Volume", "volume", 10, 100, 5, 50 },
    { "Speech to", "output", 0, 1, 1, 0 },
    { "Screen reading", "reading", 0, 1, 1, 1 },
    { "Knob wait", "knobwait", 0, 2000, 100, 1200 },
};

static int current, editing, open_now;
/* A long press changes the live value. Saving another setting later
   must leave the startup preference alone. */
static int saved_reading;

void settings_debug_output(int word)
{
    if (!settings[OUTPUT].value)
        target_output(word);
}

static void apply(int which)
{
    switch (which) {
    case SPEED:
        speech_speed(settings[SPEED].value);
        break;
    case PITCH:
        speech_pitch(settings[PITCH].value);
        break;
    case VOICE:
        speech_voice(settings[VOICE].value);
        break;
    case ACCENT:
        speech_accent(settings[ACCENT].value);
        break;
    case VOLUME:
        target_volume((uint32_t)settings[VOLUME].value);
        break;
    case OUTPUT:
        target_output(settings[OUTPUT].value ? 8 : 14);
        break;
    case READING:
        screen_mute(!settings[READING].value);
        break;
    case KNOB_WAIT:
        screen_knob_wait(settings[KNOB_WAIT].value);
        break;
    }
}

static void value_text(int which, char *out, size_t cap)
{
    int v = settings[which].value;

    if (which == VOICE)
        snprintf(out, cap, "%s", say_voices[v].name);
    else if (which == ACCENT)
        snprintf(out, cap, "%s", say_accents[v].name);
    else if (which == OUTPUT)
        snprintf(out, cap, "%s", v ? "headphones" : "mains plus headphones");
    else if (which == READING)
        snprintf(out, cap, "%s", v ? "on" : "off");
    else if (which == KNOB_WAIT)
        snprintf(out, cap, "%d milliseconds", v);
    else
        snprintf(out, cap, "%d", v);
}

static void say_setting(int which)
{
    char text[64], value[32];

    value_text(which, value, sizeof value);
    snprintf(text, sizeof text, "%s %s", settings[which].name, value);
    screen_say_text(text);
}

/* The list a setting picks from, or NULL for a number. */
static const struct say_choice *choices(int which)
{
    return which == VOICE ? say_voices : which == ACCENT ? say_accents : NULL;
}

/* eSpeak's own voice, with no variant, has no file of its own to be named. */
static const char *key_of(const struct say_choice *c)
{
    return *c->key ? c->key : "plain";
}

static void save(void)
{
    char text[512];
    size_t n = 0;
    int i;

    for (i = 0; i < SETTINGS; i++) {
        const struct say_choice *list = choices(i);

        if (list != NULL)
            n += (size_t)snprintf(text + n, sizeof text - n, "%s %s\n", settings[i].key,
                                  key_of(&list[settings[i].value]));
        else
            n += (size_t)snprintf(text + n, sizeof text - n, "%s %d\n",
                                  settings[i].key,
                                  i == READING ? saved_reading : settings[i].value);
    }
    write_file("B:/TALLFREE.CFG", text, n);
}

/* The number in which's list of the name at t, up to the line's end, or -1. */
static int chosen(int which, const char *t)
{
    const struct say_choice *list = choices(which);
    size_t n = strcspn(t, "\r\n");
    int i;

    for (i = 0; i <= settings[which].max; i++)
        if (strlen(key_of(&list[i])) == n && strncmp(key_of(&list[i]), t, n) == 0)
            return i;
    return -1;
}

/* Saved settings, if any, over the defaults and whatever TALLFREE.DEBUG set.
   A file with no accent in it is from when the voice was OpenEVV: its voice
   is a number and its pitch another scale's, so neither is taken. */
void settings_load(int volume)
{
    const char *t = read_text("B:/TALLFREE.CFG");
    int ours = t != NULL && strstr(t, "accent ") != NULL, i;

    settings[VOICE].max = say_voices_count - 1;
    settings[ACCENT].max = say_accents_count - 1;
    settings[VOLUME].value = volume;
    while (t != NULL && *t) {
        for (i = 0; i < SETTINGS; i++) {
            size_t k = strlen(settings[i].key);
            if (strncmp(t, settings[i].key, k) == 0 && t[k] == ' '
                && (ours || (i != VOICE && i != PITCH))) {
                int v = choices(i) != NULL ? chosen(i, t + k + 1) : atoi(t + k + 1);
                if (v >= settings[i].min && v <= settings[i].max)
                    settings[i].value = v;
            }
        }
        t = strchr(t, '\n');
        if (t != NULL)
            t++;
    }
    saved_reading = settings[READING].value;
    for (i = 0; i < SETTINGS; i++)
        if (i != OUTPUT || settings[OUTPUT].value)
            apply(i);
    printf("settings: speed %d, pitch %d, voice %s, accent %s, volume %d, output %d, "
           "reading %d, knob wait %d\n",
           settings[SPEED].value, settings[PITCH].value, say_voices[settings[VOICE].value].name,
           say_accents[settings[ACCENT].value].name, settings[VOLUME].value,
           settings[OUTPUT].value, settings[READING].value, settings[KNOB_WAIT].value);
}

int menu_is_open(void)
{
    return open_now;
}

/* One control, already kept from the interface; answers 1 when the menu
   has just closed, so the screen can be announced after it, and 2 when the
   whole screen is to be read. */
int menu_action(int action, int step)
{
    int s;

    switch (action) {
    case MENU_OPEN:
        open_now = 1;
        editing = 0;
        screen_say_text("Speech settings");
        say_setting(current);
        return 0;
    case MENU_TOGGLE:
        settings[READING].value = !settings[READING].value;
        apply(READING);
        screen_say_text(settings[READING].value ? "Speech on" : "Speech off");
        return 1;
    case MENU_SAY_ALL:
        open_now = 0;
        editing = 0;
        return 2;
    case MENU_CLOSE:
        open_now = 0;
        editing = 0;
        save();
        screen_say_text("Settings saved");
        return 1;
    case MENU_PRESS:
        editing = !editing;
        if (editing) {
            char value[32];
            value_text(current, value, sizeof value);
            screen_say_text(value);
        } else {
            screen_say_text(settings[current].name);
        }
        return 0;
    case MENU_TURN:
        if (step == 0)
            return 0;
        if (!editing) {
            current = (current + (step > 0 ? 1 : SETTINGS - 1)) % SETTINGS;
            say_setting(current);
            return 0;
        }
        s = settings[current].value + (step > 0 ? 1 : -1) * settings[current].step;
        if (s < settings[current].min)
            s = settings[current].min;
        if (s > settings[current].max)
            s = settings[current].max;
        settings[current].value = s;
        if (current == READING)
            saved_reading = s;
        apply(current);
        {
            char value[32];
            value_text(current, value, sizeof value);
            screen_say_text(value);
        }
        return 0;
    }
    return 0;
}
