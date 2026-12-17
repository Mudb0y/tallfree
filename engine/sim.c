/* The resident service under QEMU, with the instrument simulated round it.

   Time is virtual and moves only when the service sleeps, 0.75 audio ticks
   and 11.025 samples of playback to the millisecond. Draws, clears and VALUE
   presses come from sim_draws.txt at their times, through the same vtable
   words the instrument's interface would call through, so the hooks, the
   model, the cut-offs and the unload path all run as they would on the unit.
   The debug script comes from sim_say.txt, saved settings from the optional
   sim_settings.txt. Files the service writes land beside the run as
   sim_*.TXT or sim_TALLFREE.CFG, and what was played goes to sim.raw.

   sim_draws.txt, one event a line; MS is ms after screen reading goes live,
   or after the start with @ before it, and sN picks surface N, 0 to 3:
     MS [sN] X Y TEXT          drawn; TEXT may start with flags:
                               ! on white, ~ on a pop-up layer, _ on black,
                               ^ drawn by the page-title setter,
                               =XXXXXXXX: drawn from that site
     MS [sN] CLEAR             the surface cleared
     MS [sN] FILL X0 Y0 X1 Y1  a rectangle cleared
     MS [sN] BOX X0 Y0 X1 Y1 [=XXXXXXXX]
                               a rectangle's outline, drawn from that site
     MS [sN] ICON X Y SEL NAME an icon menu's icon, selected if SEL is 1
     MS [sN] ROW Y SEL         a settings row whose text is at Y, selected if 1
     MS [sN] TAB CUR A,B,...   a tab strip drawn, tab CUR of those current
     MS [sN] SCROLL K X Y TEXT a name scrolling in a list, drawn from its
                               Kth character, flags as for a draw; the list
                               keeps it whole, and the page K, as the import
                               list and REMAIN do; the list draws a folder
                               named .. as ^
     MS PAGE N                 page factory N called: a page being built
     MS WAVE START END         SKIP BACK waveform markers in samples
     MS RENAME S POS MODE TXT  project (S=0) or sample (S=1), cursor, mode
                               (1 name, 0 picking), and the name
     MS KEY DOWN|UP HEX        a key sent to the page last built, 84 at first
     MS KNOB N STEP            knob N turned by STEP, to that page
     MS CTRL N POS             CTRL knob N moved to POS, 0 to 127, to that page
     MS PAD N                  pad N, 1 to 16, pressed, to the page last built
     MS MSG N                  message type N sent to the page last built, as
                               the interface sends 10 when a dialog closes
     MS MODE M                 the page last built is in mode M
     MS BANK B                 the current bank is B, 0 to 9
     MS PMODE M                the pattern store's mode is M, 8 for COPY
     MS PKEEP 0|1              COPY choosing the samples to keep, or not
     MS TRREC NOTE             TR-REC inputting NOTE, 47 for A 1, or 0 for
                               not in TR-REC; its pads set steps 60 ms on
     MS CARD OUT|IN|OTHER|CUT  the card slot: the run's card taken out, put
                               back, another card in, one with no
                               TALLFREE.DEBUG, whose files land as
                               sim_other_*, or the run's card coming out
                               halfway through the next write to it
     MS SEED PATH TEXT         the file PATH there already, holding TEXT,
                               its folders with it, as an earlier run left
     MS EFX ROW CHOOSING       INPUT FX Setting's cursor on EFX Type, 0, or a
                               row of parameters, 1 or 2, and whether an
                               effect is being chosen, read as it next draws
                               EFX Type:
     MS VALUE                  the run ends: speech off and unload

   sim_expect.txt, if present, holds what each spoken batch should be, one
   batch a line, phrases separated by " | ", "(stop)" for speech stopped
   with nothing in its place, and checks on the files the
   run leaves: "@has FILE TEXT" and "@lacks FILE TEXT" say whether FILE
   holds TEXT, "@once FILE TEXT" that it holds it once, "@order FILE TEXT
   >> LATER" that LATER first comes after TEXT first does, and "@absent
   FILE" that it is not
   there; "@own TEXT" that
   the engine said TEXT of its own, apart from the screen's batches, once;
   and "@owns A | B | ..." all it said of its own, in order. "@outputs 8 14"
   checks each change of output word in order. */

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "device.h"
#include "say.h"

int  sh_open(const char *path, int mode);
int  sh_write(int fd, const void *buf, int len);
int  sh_close(int fd);
int  sh_read(int fd, void *buf, int len);
int  sh_flen(int fd);
int  sh_remove(const char *path);

#define TITLE_SITE 0x80081011u

volatile uint32_t sim_vtables[7][0x130 / 4], sim_site;
volatile uint32_t sim_icon_slots[2], sim_icon_ctx;
volatile uint32_t sim_page_table[94], sim_row_word, sim_tab_word;

/* The firmware's record of what the screens that ask for pads have chosen,
   the store at 0x82E01144, the current bank, and the export and pad
   operations pages, each with its mode at 0x1A90. */
volatile uint32_t sim_store[0x600 / 4], sim_export_page, sim_padops_page;
volatile int32_t sim_bank;
/* Each pad's playback settings, 0xAC bytes a pad from 0x82E2CD08, and the
   current pad in its bank. */
/* The bus of J 16 is the last word read, at 0x120 past record 159. */
volatile uint32_t sim_padstore[(159 * 0xAC + 0x120) / 4 + 1];
volatile int32_t sim_padnow;
/* The external input's bus, the word at 0x83FFB4AC: 0 DRY, 1 BUS 1. */
volatile int32_t sim_extbus;
/* Each bus's effect, BUS 1 to BUS 4 at 1 to 4, as at 0x82DFEF94: BUS 1
   Filter+Drive and BUS 2 Reverb to start; and the effects' names, as the
   firmware's table at 0x8020B3D8 has them. */
volatile int16_t sim_fxtype[5] = { 0, 1, 10, 0, 0 };
/* And whether each is on, as at 0x82DFEF60: BUS 1's and BUS 2's are. */
volatile int16_t sim_fxon[5] = { 0, 1, 1, 0, 0 };
/* CUE MIX, as at 0x82DFEF2C, 0 to 255: centred to start. CTRL 3 in CUE
   mode, page 9, sets it from the knob's 0 to 127, as FUN_800D1188 scales. */
volatile int16_t sim_cuemix = 128;
/* DJ mode's CH1 and CH2 levels and cross-fader, as at 0x82E00A38,
   0x82E00A3C and 0x82E01018, the knob's 0 to 127; CTRL 1 and 2 on page 11
   set the levels, and CTRL 3 there CUE MIX, as START/END first leaves it. */
volatile int32_t sim_djch1 = 100, sim_djch2 = 100, sim_djfade = 64;
/* And what CTRL 3 sets there, 0 CUE MIX: START/END, key 0x17, switches
   it, and the page builds itself again. */
volatile int32_t sim_djc3fade;
/* Whether DJ mode plays a pattern, as at 0x82E00A1C, and the pattern's
   level, as at 0x82E00A50, the knob's 0 to 127: PATTERN EDIT, key 0x15,
   switches the first on page 11, which builds itself again; while it is
   on, CTRL 1 there sets the pattern's level, and CTRL 3 CUE MIX whatever
   START/END has chosen. */
volatile int32_t sim_djptn, sim_djptnlvl = 100;
const char *const sim_fxnames[49] = {
    "Bypass", "Filter+Drive", "TimeCtrlDly", "Isolator", "Crusher", "Phaser", "Flanger",
    "Overdrive", "Distortion", "Tape Echo", "Reverb", "WrmSaturator", "Resonator",
    "DJFX Looper", "Chorus", "JUNO Chorus", "Tremolo/Pan", "Wah", "Sync Delay",
    "Equalizer", "Lo-fi", "Ring Mod", "Chromatic PS", "Gt Amp Sim", "Stopper", "Downer",
    "Slicer", "Auto Pitch", "Compressor", "COMPRESSOR 2", "Scatter", "404 VinylSim",
    "303 VinylSim", "Zan-Zou", "Super Filter", "Hyper-Reso", "Ko-Da-Ma", "Ha-Dou",
    "To-Gu-Ro", "Cassette Sim", "SBF", "SX Delay", "Vocoder", "Harmony", "SX Reverb",
    "Sub Sonic", "Back Spin", "Cloud Delay", "DJFX Delay"
};
/* The pattern sequencer's store at 0x82DFFC88, and whether COPY is choosing
   the samples to keep, the flag at 0x2A of the store at 0x82E01144. */
volatile uint32_t sim_patstore[0x800 / 4];
static int sim_keep;
/* The sequencer's state, which 0x80591F60 points at, and TR-REC's steps for
   the bar shown as FUN_80034110 reads them: sixteen steps of four fine
   slots, 256 bytes a slot. A pad in TR-REC sets or clears its step a moment
   after it is pressed, as the sequencer takes the note; with SUB PAD held
   it chooses the sample instead, and with PATTERN EDIT held it opens the
   Microscope. */
static int16_t sim_seq[0x60 / 2];
volatile uint32_t sim_seq_state;
volatile int32_t sim_step_count = 16, sim_step_slots = 64, sim_step_last = 64;
volatile uint16_t sim_step_bits[64 * 128];
static int sim_subpad, sim_patedit, step_due_pad = -1;
static uint32_t step_due_ms;
#define PSTORE(off) (*(int32_t *)((char *)sim_patstore + (off)))
static int sim_shift;
static uint32_t page_object[0x1AA0 / 4];
volatile uint32_t sim_rename_page, sim_skipback_page;
static uint32_t editor[0x4C0 / 4], waveform[0x418 / 4];
/* What a scrolling name's drawing code keeps in r5: the import list, with
   the whole name at +0x35C, or the REMAIN page, with how far it has
   scrolled at +0x1A8C. */
static uint32_t scroll_owner[0x1A90 / 4];
volatile uint32_t sim_scroll_owner;
/* INPUT FX Setting, the item that keeps its cursor at +0x1B3C and whether
   an effect is being chosen at +0x1B37. */
static uint32_t efx_object[0x1B40 / 4];
volatile uint32_t sim_efx_owner;
/* The card slot, and a write to the card to be cut short by its coming out. */
enum { CARD_NONE, CARD_RUN, CARD_OTHER };
static int sim_card = CARD_RUN, sim_cut;
static int page_now = 84;
#define PAGE_MODE (*(int32_t *)((char *)page_object + 0x1A90))

void sim_draw_row(void *page, void *ctx, const int16_t *rect, int a, int b, int sel, int c)
{
    (void)page; (void)ctx; (void)rect; (void)a; (void)b; (void)sel; (void)c;
}

/* A tab widget as FUN_80121478 reads one: the current index at +0x320, the
   count at +0x328, the names from +0x29C, the drawing context at +0x84. */
void sim_draw_tabs(void *widget) { (void)widget; }
static uint32_t tab_widget[0x340 / 4], tab_ctx[8];
static char tab_names[16][24];

static unsigned page_saw_keys;

/* Every page, as far as the reader can tell: a page built puts itself
   where the firmware keeps it, and a pad pressed where a screen asks for
   pads changes the choice as FUN_80151688 and FUN_8012E0B8 do. */
static int sim_page_factory(void *request)
{
    const int16_t *m = request;
    uint8_t *store = (uint8_t *)sim_store;
    int pad, index;

    if (m == NULL)
        return 0;
    if (*m >= 5 && *m <= 7)
        page_saw_keys++;
    if ((*m == 5 || *m == 6) && m[1] == 0x2A)
        sim_shift = *m == 5;
    if (*m == 5 && m[1] == 0x17 && page_now == 11)
        sim_djc3fade = !sim_djc3fade;
    if (*m == 5 && m[1] == 0x15 && page_now == 11)
        sim_djptn = !sim_djptn;
    if (*m == 9 && m[1] == 3
        && (page_now == 9 || (page_now == 11 && (!sim_djc3fade || sim_djptn))))
        sim_cuemix = (int16_t)(m[2] * 255 / 127);
    if (*m == 9 && m[1] == 3 && page_now == 11 && sim_djc3fade && !sim_djptn)
        sim_djfade = m[2];
    if (*m == 9 && m[1] == 1 && page_now == 11 && !sim_djptn)
        sim_djch1 = m[2];
    if (*m == 9 && m[1] == 1 && page_now == 11 && sim_djptn)
        sim_djptnlvl = m[2];
    if (*m == 9 && m[1] == 2 && page_now == 11)
        sim_djch2 = m[2];
    if ((*m == 5 || *m == 6) && m[1] == 0x13)
        sim_subpad = *m == 5;
    if ((*m == 5 || *m == 6) && m[1] == 0x15)
        sim_patedit = *m == 5;
    /* EXT SOURCE as FUN_80134A98 sets the input, the word at 0x5C of the
       store: each press flips it. */
    if (*m == 5 && m[1] == 0x12 && !sim_shift && page_now != 49)
        sim_store[0x5C / 4] = !sim_store[0x5C / 4];
    /* With REMAIN held, its page 49 showing: EXT SOURCE flips the input's
       bus between BUS 1 and DRY, and a bank key, A/F to E/J, gives its
       bank's sixteen pads one bus, DRY if any was on a bus, else BUS 1. */
    if (*m == 5 && page_now == 49 && m[1] == 0x12)
        sim_extbus = !sim_extbus;
    /* BUS FX there swaps BUS 1's and BUS 2's effects. */
    if (*m == 5 && page_now == 49 && m[1] == 0x10) {
        int16_t t = sim_fxtype[1];
        sim_fxtype[1] = sim_fxtype[2];
        sim_fxtype[2] = t;
        t = sim_fxon[1];
        sim_fxon[1] = sim_fxon[2];
        sim_fxon[2] = t;
    }
    if (*m == 5 && page_now == 49 && m[1] >= 0x25 && m[1] <= 0x29) {
        int k = m[1] - 0x25, i, any = 0;
        uint32_t *bus;
        for (i = 0; i < 16; i++)
            any |= *(uint32_t *)((uint8_t *)sim_padstore + (k * 16 + i) * 0xAC + 0x120) != 0;
        for (i = 0; i < 16; i++) {
            bus = (uint32_t *)((uint8_t *)sim_padstore + (k * 16 + i) * 0xAC + 0x120);
            *bus = !any;
        }
    }
    /* The playback buttons as FUN_800C9788 and FUN_801339C8 set the
       current pad: BPM SYNC, GATE, REVERSE flip; LOOP turns on, with SHIFT
       the ping pong loop, and off. */
    if (*m == 5 && m[1] >= 0x1D && m[1] <= 0x20) {
        uint8_t *r = (uint8_t *)sim_padstore + (sim_bank * 16 + sim_padnow) * 0xAC;
        uint32_t *gate = (uint32_t *)(r + 0xE0), *loop = (uint32_t *)(r + 0xE4);
        uint32_t *sync = (uint32_t *)(r + 0xF0), *flags = (uint32_t *)(r + 0x10C);
        uint32_t v, mode;
        switch (m[1]) {
        case 0x1D:
            *sync = !*sync;
            break;
        case 0x1E:
            *gate = !*gate;
            break;
        case 0x1F:
            v = (*flags & 0xFF) | (*loop << 2);
            mode = (v & 0xFF) >> 1;
            if (mode == 3)
                v = *flags & 1;
            else if (mode == 2)
                v = (*flags & 1) | (uint32_t)sim_shift << 1 | (uint32_t)sim_shift << 2;
            else if (mode == 0)
                v = (*flags & 1) + (sim_shift ? 6 : 4);
            *loop = v >> 2;
            *flags = v & 3;
            break;
        case 0x20:
            if (!sim_shift)
                *flags ^= 1;
            break;
        }
    }
    /* VALUE on COPY BANK PAD moves its cursor, the word at 0x488 of the
       store, to the destination and back; on the pattern screen's COPY BANK
       the word at 0x2EC of the pattern store. */
    if (*m == 7 && m[1] == 0 && page_now == 67 && PAGE_MODE == 3)
        sim_store[0x488 / 4] = m[2] > 0;
    if (*m == 7 && m[1] == 0 && page_now == 60 && PSTORE(0x34) == 9)
        PSTORE(0x2EC) = m[2] > 0;
    /* The bank keys in pattern mode, as FUN_80084258 and FUN_800C9788 set
       the pattern store: the bank the pads show; once COPY or EXCHANGE has
       a source, the destination's, or the samples' to keep; on COPY BANK
       the bank the cursor is on. A key pressed again gives the other bank
       of its pair. */
    if (*m == 5 && m[1] >= 0x25 && m[1] <= 0x29 && PSTORE(0x34) > 0) {
        int k = m[1] - 0x25, mode = PSTORE(0x34);
        uint32_t off = 0x2BC;
        if (page_now == 60 && mode == 9)
            off = PSTORE(0x2EC) ? 0x2E4 : 0x2E8;
        else if (page_now == 60 && (mode == 8 || mode == 10) && PSTORE(0x2B8) >= 0)
            off = mode == 8 && sim_keep ? 0x2F0 : 0x2DC;
        PSTORE(off) = PSTORE(off) == k ? k + 5 : k;
    }
    if (*m == 1) {
        sim_export_page = page_now == 85 ? (uint32_t)(uintptr_t)page_object : 0;
        sim_padops_page = page_now == 67 ? (uint32_t)(uintptr_t)page_object : 0;
        sim_rename_page = page_now == 74 ? (uint32_t)(uintptr_t)page_object : 0;
        sim_skipback_page = page_now == 91 ? (uint32_t)(uintptr_t)page_object : 0;
        page_object[0x1A80 / 4] = page_object[0x1A6C / 4] = 0;
        PAGE_MODE = 0;
    }
    if (*m != 16 || m[1] < 0 || m[1] > 15)
        return 0;
    pad = m[1];
    /* REMAIN's page: a pad flips its bus, the word at 0x120 of its record,
       between BUS 1, as BUS FX chooses it here, and DRY. */
    if (page_now == 49) {
        uint32_t *bus = (uint32_t *)((uint8_t *)sim_padstore + (sim_bank * 16 + pad) * 0xAC + 0x120);
        *bus = *bus ? 0 : 1;
        return 0;
    }
    if (page_now == 60 && sim_seq[0] == 6) {
        if (sim_subpad)
            sim_seq[0x5A / 2] = (int16_t)(0x2F + PSTORE(0x2BC) * 16 + pad);
        else if (!sim_patedit)
            step_due_pad = pad;
        return 0;
    }
    /* The pattern screen's pads, as FUN_801350B8 takes them: DELETE flips
       the pattern; COPY and EXCHANGE choose the source, then the
       destination, or COPY flips a sample to keep. */
    if (page_now == 60) {
        int mode = PSTORE(0x34), bank = PSTORE(0x2BC);
        if (mode == 6) {
            PSTORE(0x2F8 + 4 * (bank * 16 + pad)) = PSTORE(0x2F8 + 4 * (bank * 16 + pad)) > 0 ? 0 : 1;
        } else if ((mode == 8 || mode == 10) && PSTORE(0x2B8) < 0) {
            PSTORE(0x2B8) = pad;
            PSTORE(0x2DC) = bank;
            PSTORE(0x2F0) = bank;
        } else if (mode == 8 && sim_keep) {
            int i = PSTORE(0x2F0) * 16 + pad;
            PSTORE(0x57C + 4 * i) = PSTORE(0x57C + 4 * i) == 0;
        } else if (mode == 8 || mode == 10) {
            PSTORE(0x2D8) = pad;
        } else {
            PSTORE(0x2B8) = pad;
        }
        return 0;
    }
    index = sim_bank * 16 + pad;
    if (page_now == 85 && PAGE_MODE == 0)
        store[0x134 + index] = store[0x134 + index] == 0;
    else if (page_now == 85 && PAGE_MODE == 1)
        store[0x1D4 + pad] = store[0x1D4 + pad] == 0;
    else if (page_now == 85 && PAGE_MODE == 2)
        *(int32_t *)(store + 0x1E4) = index;
    else if (page_now == 67 && PAGE_MODE == 1)
        *(int32_t *)(store + 0x200 + 4 * index) = *(int32_t *)(store + 0x200 + 4 * index) > 0 ? 0 : 1;
    return 0;
}
static unsigned sim_drawn;

/* The global drawing context icons land on: the surface first, the origin
   at 0x14 and 0x18. */
static uint32_t icon_ctx[8];

void sim_draw_icon(void *page, int x, int y, int sel, const char *pos, const char *neg)
{
    (void)page; (void)x; (void)y; (void)sel; (void)pos; (void)neg;
}

int sim_draw_string(void *surface, int x, int y, const char *text, int len)
{
    (void)surface; (void)x; (void)y; (void)text; (void)len;
    sim_drawn++;
    return 0;
}

void sim_clear(void *surface, int colour) { (void)surface; (void)colour; }
void sim_fill(void *surface, const int32_t *rect) { (void)surface; (void)rect; }
void sim_frame(void *surface, const int32_t *rect) { (void)surface; (void)rect; }

static int32_t colour_now = 0x1000000;

static int32_t sim_mark(void *surface)
{
    (void)surface;
    return colour_now;
}

static int32_t sim_ink(void *surface)
{
    (void)surface;
    return 0xFFFFFF;
}

static uint32_t surface_vtable[0x140 / 4];
static struct { const uint32_t *vtable; } surfaces[4] = {
    { surface_vtable }, { surface_vtable }, { surface_vtable }, { surface_vtable },
};

static char *slurp(const char *name)
{
    int fd = sh_open(name, 0), n;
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

enum { E_TEXT, E_VALUE, E_CLEAR, E_FILL, E_ICON, E_ROW, E_PAGE, E_KEY, E_KNOB, E_CTRL, E_BOX,
       E_TAB, E_PAD, E_MODE, E_BANK, E_PMODE, E_PKEEP, E_TRREC, E_SCROLL, E_CARD, E_SEED,
       E_EFX, E_MSG, E_WAVE, E_RENAME };
#define EVENTS 4096
static struct {
    uint32_t ms;
    int absolute, kind, surf, x, y, x1, y1, done;
    uint32_t site;
    const char *text;
} ev[EVENTS];
static int nev;

static void load_events(void)
{
    char *t = slurp("sim_draws.txt"), *line, *end;

    for (line = t; line && *line; line = end) {
        char *p = line;
        end = strchr(line, '\n');
        if (end)
            *end++ = 0;
        if (*line == 0 || *line == '#' || nev >= EVENTS)
            continue;
        if (*p == '@') {
            ev[nev].absolute = 1;
            p++;
        }
        ev[nev].ms = (uint32_t)strtoul(p, &p, 10);
        while (*p == ' ')
            p++;
        if (p[0] == 's' && p[1] >= '0' && p[1] <= '3' && p[2] == ' ') {
            ev[nev].surf = p[1] - '0';
            p += 3;
        }
        if (strncmp(p, "VALUE", 5) == 0) {
            ev[nev].kind = E_VALUE;
        } else if (strncmp(p, "CLEAR", 5) == 0) {
            ev[nev].kind = E_CLEAR;
        } else if (strncmp(p, "KEY ", 4) == 0) {
            ev[nev].kind = E_KEY;
            ev[nev].x = strncmp(p + 4, "DOWN", 4) == 0 ? 5 : 6;
            ev[nev].y = (int)strtol(p + (ev[nev].x == 5 ? 9 : 7), NULL, 16);
        } else if (strncmp(p, "KNOB", 4) == 0 || strncmp(p, "CTRL", 4) == 0) {
            ev[nev].kind = *p == 'K' ? E_KNOB : E_CTRL;
            ev[nev].x = (int)strtol(p + 4, &p, 10);
            ev[nev].y = (int)strtol(p, &p, 10);
        } else if (strncmp(p, "ROW", 3) == 0) {
            ev[nev].kind = E_ROW;
            p += 3;
            ev[nev].y = (int)strtol(p, &p, 10);
            ev[nev].x1 = (int)strtol(p, &p, 10);
        } else if (strncmp(p, "TAB ", 4) == 0) {
            ev[nev].kind = E_TAB;
            ev[nev].x = (int)strtol(p + 4, &p, 10);
            while (*p == ' ')
                p++;
            ev[nev].text = p;
        } else if (strncmp(p, "SCROLL", 6) == 0) {
            ev[nev].kind = E_SCROLL;
            ev[nev].x1 = (int)strtol(p + 6, &p, 10);
            ev[nev].x = (int)strtol(p, &p, 10);
            ev[nev].y = (int)strtol(p, &p, 10);
            if (*p == ' ')
                p++;
            ev[nev].text = p;
        } else if (strncmp(p, "CARD ", 5) == 0) {
            ev[nev].kind = E_CARD;
            ev[nev].x = strncmp(p + 5, "OUT", 3) == 0 ? CARD_NONE
                      : strncmp(p + 5, "IN", 2) == 0 ? CARD_RUN
                      : strncmp(p + 5, "OTHER", 5) == 0 ? CARD_OTHER : -1;
        } else if (strncmp(p, "EFX ", 4) == 0) {
            ev[nev].kind = E_EFX;
            ev[nev].x = (int)strtol(p + 4, &p, 10);
            ev[nev].y = (int)strtol(p, &p, 10);
        } else if (strncmp(p, "SEED ", 5) == 0) {
            ev[nev].kind = E_SEED;
            ev[nev].text = p + 5;
            for (; *p; p++)
                if (p[0] == '\\' && p[1] == 'n') {
                    p[0] = '\n';
                    memmove(p + 1, p + 2, strlen(p + 2) + 1);
                }
        } else if (strncmp(p, "WAVE ", 5) == 0) {
            ev[nev].kind = E_WAVE;
            ev[nev].x = (int)strtol(p + 5, &p, 10);
            ev[nev].y = (int)strtol(p, &p, 10);
        } else if (strncmp(p, "RENAME ", 7) == 0) {
            ev[nev].kind = E_RENAME;
            ev[nev].x = (int)strtol(p + 7, &p, 10);
            ev[nev].y = (int)strtol(p, &p, 10);
            ev[nev].x1 = (int)strtol(p, &p, 10);
            ev[nev].text = *p == ' ' ? p + 1 : p;
        } else if (strncmp(p, "MSG ", 4) == 0) {
            ev[nev].kind = E_MSG;
            ev[nev].x = (int)strtol(p + 4, &p, 10);
        } else if (strncmp(p, "PAGE", 4) == 0) {
            ev[nev].kind = E_PAGE;
            ev[nev].x = (int)strtol(p + 4, &p, 10);
        } else if (strncmp(p, "TRREC", 5) == 0) {
            ev[nev].kind = E_TRREC;
            ev[nev].x = (int)strtol(p + 5, &p, 10);
        } else if (strncmp(p, "PMODE", 5) == 0 || strncmp(p, "PKEEP", 5) == 0) {
            ev[nev].kind = p[1] == 'M' ? E_PMODE : E_PKEEP;
            ev[nev].x = (int)strtol(p + 5, &p, 10);
        } else if (strncmp(p, "PAD ", 4) == 0 || strncmp(p, "MODE", 4) == 0
                   || strncmp(p, "BANK", 4) == 0) {
            ev[nev].kind = p[1] == 'A' ? (p[2] == 'D' ? E_PAD : E_BANK) : E_MODE;
            ev[nev].x = (int)strtol(p + 4, &p, 10);
        } else if (strncmp(p, "ICON", 4) == 0) {
            ev[nev].kind = E_ICON;
            p += 4;
            ev[nev].x = (int)strtol(p, &p, 10);
            ev[nev].y = (int)strtol(p, &p, 10);
            ev[nev].x1 = (int)strtol(p, &p, 10);
            while (*p == ' ')
                p++;
            ev[nev].text = p;
        } else if (strncmp(p, "FILL", 4) == 0 || strncmp(p, "BOX", 3) == 0) {
            ev[nev].kind = *p == 'F' ? E_FILL : E_BOX;
            p += *p == 'F' ? 4 : 3;
            ev[nev].x = (int)strtol(p, &p, 10);
            ev[nev].y = (int)strtol(p, &p, 10);
            ev[nev].x1 = (int)strtol(p, &p, 10);
            ev[nev].y1 = (int)strtol(p, &p, 10);
            while (*p == ' ')
                p++;
            if (*p == '=')
                ev[nev].site = (uint32_t)strtoul(p + 1, NULL, 16);
        } else {
            ev[nev].kind = E_TEXT;
            ev[nev].x = (int)strtol(p, &p, 10);
            ev[nev].y = (int)strtol(p, &p, 10);
            if (*p == ' ')
                p++;
            ev[nev].text = p;
            for (; *p; p++)
                if (p[0] == '\\' && p[1] == 'n') {
                    p[0] = '\n';
                    memmove(p + 1, p + 2, strlen(p + 2) + 1);
                }
        }
        nev++;
    }
}

static uint32_t now_ms;

/* What the reader said, batch by batch, and what it should have. */
#define BATCHES 256
static char *said[BATCHES];
static int nsaid;

void sim_batch(const char *phrases, int count)
{
    const char *p = phrases;
    char *line;
    size_t n = 0;
    int i;

    if (count == 0 || nsaid >= BATCHES)
        return;
    /* A whole screen can exceed 1024 bytes with labels and separators. */
    for (i = 0; i < count; i++) {
        size_t len = strlen(p);
        n += len + (i ? 3 : 0);
        p += len + 1;
    }
    said[nsaid++] = line = malloc(n + 1);
    if (line == NULL)
        exit(5);
    for (i = 0; i < count; i++) {
        size_t len = strlen(phrases);
        if (i) {
            memcpy(line, " | ", 3);
            line += 3;
        }
        memcpy(line, phrases, len + 1);
        line += len;
        phrases += len + 1;
    }
}

void sim_stop(void)
{
    if (nsaid < BATCHES)
        said[nsaid++] = strdup("(stop)");
}

/* "@has FILE TEXT", "@lacks FILE TEXT", "@once FILE TEXT", "@order FILE
   TEXT >> LATER" or "@absent FILE": whether it fails. */
static int check_file(const char *line)
{
    char name[64], *t, *at;
    const char *text = "", *later;
    int n = 0, want, bad;

    if (sscanf(line, "@%*s %63s %n", name, &n) < 1)
        return 1;
    if (n > 0)
        text = line + n;
    t = slurp(name);
    if (strncmp(line, "@absent ", 8) == 0)
        bad = t != NULL;
    else if (strncmp(line, "@once ", 6) == 0)
        bad = t == NULL || (at = strstr(t, text)) == NULL || strstr(at + 1, text) != NULL;
    else if (strncmp(line, "@order ", 7) == 0 && (later = strstr(text, " >> ")) != NULL) {
        char first[256];
        size_t k = (size_t)(later - text) < sizeof first ? (size_t)(later - text) : sizeof first - 1;
        memcpy(first, text, k);
        first[k] = 0;
        bad = t == NULL || (at = strstr(t, first)) == NULL || strstr(t, later + 4) < at;
    } else {
        want = strncmp(line, "@has ", 5) == 0;
        bad = (t != NULL && strstr(t, text) != NULL) != want;
    }
    if (bad)
        printf("EXPECTED %s\n", line);
    free(t);
    return bad;
}

/* What the engine said of its own, "ready" and the like. */
static char *own[32];
static int nown;

void sim_own(const char *text)
{
    printf("sim %lu ms: said of its own: %s\n", (unsigned long)now_ms, text);
    if (nown < 32)
        own[nown++] = strdup(text);
}

static int check_owns(const char *want)
{
    char all[1024];
    size_t n = 0;
    int i;

    all[0] = 0;
    for (i = 0; i < nown; i++)
        n += (size_t)snprintf(all + n, sizeof all - n, "%s%s", i ? " | " : "", own[i]);
    if (strcmp(all, want) == 0)
        return 0;
    printf("EXPECTED @owns %s\n     said: %s\n", want, all);
    return 1;
}

static int check_own(const char *text)
{
    int i, n = 0;

    for (i = 0; i < nown; i++)
        n += strcmp(own[i], text) == 0;
    if (n != 1)
        printf("EXPECTED @own %s, said %d times\n", text, n);
    return n != 1;
}

static char outputs[256];

void target_output(int word)
{
    size_t n = strlen(outputs);
    snprintf(outputs + n, sizeof outputs - n, "%s%d", n ? " " : "", word);
}

static int check_expected(void)
{
    char *t = slurp("sim_expect.txt"), *line, *end;
    int k = 0, bad = 0;

    if (t == NULL)
        return 0;
    for (line = t; *line; line = end) {
        end = strchr(line, '\n');
        if (end)
            *end++ = 0;
        else
            end = line + strlen(line);
        if (*line == 0 || *line == '#')
            continue;
        if (strncmp(line, "@outputs ", 9) == 0) {
            if (strcmp(line + 9, outputs) != 0) {
                printf("EXPECTED %s\n     outputs: %s\n", line, outputs);
                bad = 1;
            }
            continue;
        }
        if (strncmp(line, "@own ", 5) == 0) {
            bad |= check_own(line + 5);
            continue;
        }
        if (strncmp(line, "@owns ", 6) == 0) {
            bad |= check_owns(line + 6);
            continue;
        }
        if (*line == '@') {
            bad |= check_file(line);
            continue;
        }
        if (k >= nsaid) {
            printf("EXPECTED batch %d: %s\n     said nothing more\n", k + 1, line);
            bad = 1;
            break;
        }
        if (strcmp(line, said[k]) != 0) {
            printf("EXPECTED batch %d: %s\n     said: %s\n", k + 1, line, said[k]);
            bad = 1;
        }
        k++;
    }
    for (; k < nsaid; k++) {
        printf("UNEXPECTED batch %d: %s\n", k + 1, said[k]);
        bad = 1;
    }
    printf("%s\n", bad ? "FAIL" : "PASS: every batch as expected");
    return bad;
}

/* Virtual time. */
static uint32_t now_ms, ticks, tick_acc, live_ms, live;

uint32_t device_ticks(void)
{
    return ticks;
}

#define RING 32768u
static int16_t ring[RING];
static volatile uint32_t ring_wr, ring_rd;
static uint32_t play_acc, flushes;
/* What was played goes to sim.raw through a fixed buffer, off the heap, which
   holds no more than the instrument's. */
static int16_t played[4096];
static size_t nbuffered, nplayed;
static int raw_fd = -1;

static void played_flush(void)
{
    if (raw_fd >= 0 && nbuffered > 0)
        sh_write(raw_fd, played, (int)(nbuffered * sizeof *played));
    nbuffered = 0;
}

size_t audio_space(void) { return RING - 1u - (ring_wr - ring_rd); }
size_t audio_pending(void) { return ring_wr - ring_rd; }
int audio_hooked(void) { return 1; }

void audio_push(const int16_t *s, size_t n)
{
    size_t i;

    for (i = 0; i < n; i++)
        ring[(ring_wr + i) % RING] = s[i];
    ring_wr += (uint32_t)n;
}

void audio_flush(void)
{
    if (ring_rd != ring_wr)
        flushes++;
    ring_rd = ring_wr;
}

static int held;

uint32_t audio_making(int making)
{
    (void)making;
    return 0;
}

void audio_hold(int hold)
{
    held = hold != 0;
}

static void play_one_ms(void)
{
    if (held)
        return;
    play_acc += SPEECH_RATE;
    while (play_acc >= 1000 && ring_rd < ring_wr) {
        if (nbuffered == sizeof played / sizeof played[0])
            played_flush();
        played[nbuffered++] = ring[ring_rd % RING];
        nplayed++;
        ring_rd++;
        play_acc -= 1000;
    }
    if (ring_rd >= ring_wr)
        play_acc = 0;
}

static void seed(const char *line);

static void fire(int i)
{
    void *s = &surfaces[ev[i].surf];
    volatile uint32_t *vt = sim_vtables[i % 7];

    ev[i].done = 1;
    switch (ev[i].kind) {
    case E_VALUE:
        printf("sim %lu ms: VALUE, which ends the run\n", (unsigned long)now_ms);
        request_unload();
        break;
    case E_CLEAR:
        ((void (*)(void *, int))vt[0x08 / 4])(s, 0);
        break;
    case E_ROW: {
        int16_t rect[8] = { 0, 0, (int16_t)(ev[i].y - 1), 0, 127, 0, 0, 0 };
        icon_ctx[0] = (uint32_t)(uintptr_t)s;
        ((void (*)(void *, void *, const int16_t *, int, int, int, int))sim_row_word)(
            s, icon_ctx, rect, 0, 0, ev[i].x1, 0);
        break;
    }
    case E_TAB: {
        const char *t = ev[i].text;
        int n = 0, k;
        while (*t && n < 16) {
            for (k = 0; *t && *t != ',' && k < 23; t++)
                tab_names[n][k++] = *t;
            tab_names[n][k] = 0;
            *(const char **)((char *)tab_widget + 0x29C + 4 * n) = tab_names[n];
            n++;
            if (*t == ',')
                t++;
        }
        tab_ctx[0] = (uint32_t)(uintptr_t)s;
        *(uint32_t *)((char *)tab_widget + 0x84) = (uint32_t)(uintptr_t)tab_ctx;
        *(int32_t *)((char *)tab_widget + 0x320) = ev[i].x;
        *(int32_t *)((char *)tab_widget + 0x328) = n;
        ((void (*)(void *))sim_tab_word)(tab_widget);
        break;
    }
    case E_KEY: {
        int16_t m[3] = { (int16_t)ev[i].x, (int16_t)ev[i].y, 0 };
        ((int (*)(void *))sim_page_table[page_now])(m);
        break;
    }
    case E_WAVE:
        waveform[0x408 / 4] = ev[i].x;
        waveform[0x414 / 4] = ev[i].y;
        page_object[0x1A6C / 4] = (uint32_t)(uintptr_t)waveform;
        break;
    case E_RENAME:
        page_object[0x1A80 / 4] = (uint32_t)(uintptr_t)editor;
        page_object[0x1A88 / 4] = ev[i].x;
        editor[0x4A0 / 4] = ev[i].y;
        editor[0x4A4 / 4] = strlen(ev[i].text);
        ((uint8_t *)editor)[0x4BD] = ev[i].x1;
        snprintf((char *)editor + 0x9C, 33, "%s", ev[i].text);
        break;
    case E_MSG: {
        int16_t m[3] = { (int16_t)ev[i].x, 0, 0 };
        ((int (*)(void *))sim_page_table[page_now])(m);
        break;
    }
    case E_KNOB:
    case E_CTRL: {
        int16_t m[3] = { ev[i].kind == E_KNOB ? 7 : 9, (int16_t)ev[i].x, (int16_t)ev[i].y };
        ((int (*)(void *))sim_page_table[page_now])(m);
        break;
    }
    case E_PAD: {
        /* The key, then the pad, as the unit sends them; the pad becomes
           the current one. */
        int16_t key[3] = { 5, (int16_t)(ev[i].x - 1), 0 };
        int16_t pad[3] = { 16, (int16_t)(ev[i].x - 1), 100 };
        sim_padnow = ev[i].x - 1;
        ((int (*)(void *))sim_page_table[page_now])(key);
        ((int (*)(void *))sim_page_table[page_now])(pad);
        break;
    }
    case E_MODE:
        PAGE_MODE = ev[i].x;
        break;
    case E_BANK:
        sim_bank = ev[i].x;
        break;
    case E_PMODE:
        /* Each operation starts with nothing chosen, as FUN_800E11D0 sets
           the mode. */
        PSTORE(0x34) = ev[i].x;
        PSTORE(0x2B8) = PSTORE(0x2D8) = PSTORE(0x2E4) = PSTORE(0x2E8) = -1;
        PSTORE(0x2EC) = 0;
        memset((char *)sim_patstore + 0x2F8, 0, 160 * 4);
        break;
    case E_PKEEP:
        sim_keep = ev[i].x;
        break;
    case E_CARD:
        if (ev[i].x < 0)
            sim_cut = 1;
        else
            sim_card = ev[i].x;
        printf("sim %lu ms: card %s\n", (unsigned long)now_ms,
               ev[i].x < 0 ? "to come out in the next write" : ev[i].x == CARD_NONE ? "out"
               : ev[i].x == CARD_RUN ? "in, the run's" : "in, another");
        break;
    case E_SEED:
        seed(ev[i].text);
        break;
    case E_EFX:
        *(int32_t *)((char *)efx_object + 0x1B3C) = ev[i].x;
        *((char *)efx_object + 0x1B37) = (char)ev[i].y;
        sim_efx_owner = (uint32_t)(uintptr_t)efx_object;
        break;
    case E_TRREC:
        sim_seq_state = (uint32_t)(uintptr_t)sim_seq;
        sim_seq[0] = ev[i].x ? 6 : 1;
        if (ev[i].x)
            sim_seq[0x5A / 2] = (int16_t)ev[i].x;
        break;
    case E_PAGE: {
        /* Building the page, then the page's steady traffic, which must
           not count. */
        int16_t build = 1, tick = 3;
        page_now = ev[i].x % 94;
        ((int (*)(void *))sim_page_table[ev[i].x % 94])(&build);
        ((int (*)(void *))sim_page_table[ev[i].x % 94])(&tick);
        ((int (*)(void *))sim_page_table[ev[i].x % 94])(&tick);
        break;
    }
    case E_ICON:
        icon_ctx[0] = (uint32_t)(uintptr_t)s;
        ((void (*)(void *, int, int, int, const char *, const char *))sim_icon_slots[i % 2])(
            s, ev[i].x, ev[i].y, ev[i].x1, ev[i].text, ev[i].text);
        break;
    case E_FILL: {
        int32_t r[4] = { ev[i].x, ev[i].y, ev[i].x1, ev[i].y1 };
        ((void (*)(void *, const int32_t *))vt[0xC0 / 4])(s, r);
        break;
    }
    case E_BOX: {
        int32_t r[4] = { ev[i].x, ev[i].y, ev[i].x1, ev[i].y1 };
        sim_site = ev[i].site;
        ((void (*)(void *, const int32_t *))vt[0xBC / 4])(s, r);
        break;
    }
    default: {
        const char *t = ev[i].text;
        colour_now = 0x1000000;
        sim_site = 0;
        for (;; t++) {
            if (*t == '!')
                colour_now = 0xFFFFFF;
            else if (*t == '~')
                colour_now = -1;
            else if (*t == '_')
                colour_now = 0;
            else if (*t == '^')
                sim_site = TITLE_SITE;
            else if (*t == '=' && strlen(t) > 9 && t[9] == ':') {
                sim_site = (uint32_t)strtoul(t + 1, NULL, 16);
                t += 9;
            } else
                break;
        }
        if (ev[i].kind == E_SCROLL) {
            char *whole = (char *)scroll_owner + 0x35C;
            snprintf(whole, 256, "%s", t);
            scroll_owner[0x1A8C / 4] = (uint32_t)ev[i].x1;
            sim_scroll_owner = (uint32_t)(uintptr_t)scroll_owner;
            t = strcmp(whole, "..") == 0 ? "^" : whole + ev[i].x1;
        }
        ((int (*)(void *, int, int, const char *, int))vt[0x12C / 4])(
            s, ev[i].x, ev[i].y, t, (int)strlen(t));
    }
    }
}

void target_sleep(int ms)
{
    int k, i;

    if (ms <= 0)
        ms = 1;
    for (k = 0; k < ms; k++) {
        now_ms++;
        tick_acc += 3;
        ticks += tick_acc / 4;
        tick_acc %= 4;
        play_one_ms();
        if (step_due_pad >= 0 && step_due_ms == 0)
            step_due_ms = now_ms + 60;
        if (step_due_pad >= 0 && now_ms >= step_due_ms) {
            int note = sim_seq[0x5A / 2], high = note > 0x7E;
            volatile uint16_t *w = &sim_step_bits[step_due_pad * 4 * 128 + (high ? note - 0x50 : note)];
            *w ^= (uint16_t)(1u << high);
            step_due_pad = -1;
            step_due_ms = 0;
        }
        if (!live && sim_vtables[0][0x12C / 4] != (uint32_t)(uintptr_t)sim_draw_string) {
            live = 1;
            live_ms = now_ms;
            printf("sim %lu ms: screen hook live\n", (unsigned long)now_ms);
        }
        for (i = 0; i < nev; i++) {
            if (ev[i].done)
                continue;
            if (ev[i].absolute ? now_ms >= ev[i].ms : live && now_ms - live_ms >= ev[i].ms)
                fire(i);
        }
    }
    if (now_ms > 600000u) {
        printf("sim: ten minutes of virtual time, giving up\n");
        exit(5);
    }
}

void target_wake(void) { }
void engine_install(void) { }
void target_checkpoint(void) { }
void target_volume(uint32_t percent) { (void)percent; }
void target_probe_slots(void) { }
void target_probe_rx(void) { }
int engine_task_id(void) { return 1; }
int kernel_task_self(void) { return 1; }

int card_inserted(void)
{
    return sim_card != CARD_NONE;
}

/* Where a file lands beside the run: the internal storage's root as
   sim_NAME and its TALLFREE folder as sim_emmc_*, the run's card's TALLFREE
   folder as sim_* and another card's as sim_other_*, folders below joined
   by _; none with the slot empty. */
static int sim_file(const char *path, char *name, size_t cap)
{
    const char *rest = path + 3, *pre;
    size_t k;

    if (strncmp(path, "B:", 2) == 0)
        pre = strncmp(rest, "TALLFREE", 8) == 0 && (rest[8] == '/' || rest[8] == 0) ? "sim_emmc_"
            : "sim_";
    else if (sim_card == CARD_RUN)
        pre = "sim_";
    else if (sim_card == CARD_OTHER)
        pre = "sim_other_";
    else
        return 0;
    if (strncmp(rest, "TALLFREE/", 9) == 0)
        rest += 9;
    else if (strcmp(rest, "TALLFREE") == 0)
        rest += 8;
    snprintf(name, cap, "%s%s", pre, rest);
    for (k = strlen(pre); name[k]; k++)
        if (name[k] == '/')
            name[k] = '_';
    return 1;
}

/* The folders and files there are, by those names, so that a folder can be
   told to exist and to be empty; each card's TALLFREE folder always is. */
#define PATHS 256
static char *folders[PATHS], *files[PATHS];
static int nfolders, nfiles;

static int listed(char **list, int n, const char *name)
{
    int i;

    for (i = 0; i < n; i++)
        if (strcmp(list[i], name) == 0)
            return i;
    return -1;
}

static void list_add(char **list, int *n, const char *name)
{
    if (listed(list, *n, name) < 0 && *n < PATHS)
        list[(*n)++] = strdup(name);
}

static void list_drop(char **list, int *n, const char *name)
{
    int i = listed(list, *n, name);

    if (i >= 0) {
        free(list[i]);
        list[i] = list[--*n];
    }
}

static int is_folder(const char *path)
{
    char name[64];

    if (strlen(path) == 2)
        return strncmp(path, "B:", 2) == 0 || sim_card != CARD_NONE;
    if (!sim_file(path, name, sizeof name))
        return 0;
    return (strncmp(path, "A:", 2) == 0 && strcmp(path + 2, "/TALLFREE") == 0)
        || listed(folders, nfolders, name) >= 0;
}

/* Whether the folder PATH is in is there. */
static int parent_there(const char *path)
{
    char parent[64];
    const char *slash = strrchr(path, '/');
    size_t n = slash ? (size_t)(slash - path) : 0;

    if (n == 0 || n >= sizeof parent)
        return 0;
    memcpy(parent, path, n);
    parent[n] = 0;
    return is_folder(parent);
}

static int under(const char *folder, const char *name)
{
    size_t n = strlen(folder);

    return strncmp(name, folder, n) == 0 && name[n] != 0 && (folder[n - 1] == '_' || name[n] == '_');
}

/* Written whole, or added to: QEMU's semihosting opens "ab" at the start
   of the file, so what is there is read and put back first. */
static int put_file(const char *path, int add, const void *buf, size_t len)
{
    char name[64], *old;
    int fd;

    if (!sim_file(path, name, sizeof name) || !parent_there(path))
        return 0;
    old = add ? slurp(name) : NULL;
    if ((fd = sh_open(name, 4 | 1)) < 0) {
        free(old);
        return 0;
    }
    if (old != NULL)
        sh_write(fd, old, (int)strlen(old));
    free(old);
    list_add(files, &nfiles, name);
    if (sim_cut && strncmp(path, "A:", 2) == 0) {
        sh_write(fd, buf, (int)len / 2);
        sh_close(fd);
        sim_cut = 0;
        sim_card = CARD_NONE;
        printf("sim %lu ms: card out halfway through %s\n", (unsigned long)now_ms, path);
        return -1;
    }
    sh_write(fd, buf, (int)len);
    sh_close(fd);
    printf("sim %lu ms: %lu bytes %s %s\n", (unsigned long)now_ms, (unsigned long)len,
           add ? "added to" : "written to", path);
    return 1;
}

int write_file(const char *path, const void *buf, size_t len)
{
    return put_file(path, 0, buf, len);
}

int append_file(const char *path, const void *buf, size_t len)
{
    return put_file(path, 1, buf, len);
}

int append_copy(const char *from, const char *to, void *buf, size_t cap)
{
    char name[64];
    int fd, n, r = 1;

    if (!sim_file(from, name, sizeof name) || (fd = sh_open(name, 1)) < 0)
        return 0;
    while ((n = sh_read(fd, buf, (int)cap)) > 0)
        if (put_file(to, 1, buf, (size_t)n) <= 0) {
            r = -1;
            break;
        }
    sh_close(fd);
    return r;
}

int remove_file(const char *path)
{
    char name[64];

    if (!sim_file(path, name, sizeof name) || listed(files, nfiles, name) < 0
        || sh_remove(name) != 0)
        return 0;
    list_drop(files, &nfiles, name);
    return 1;
}

int make_folder(const char *path)
{
    char name[64];

    if (!sim_file(path, name, sizeof name) || is_folder(path) || !parent_there(path))
        return 0;
    list_add(folders, &nfolders, name);
    return 1;
}

int remove_folder(const char *path)
{
    char name[64];
    int i;

    if (!sim_file(path, name, sizeof name) || listed(folders, nfolders, name) < 0)
        return 0;
    for (i = 0; i < nfiles; i++)
        if (under(name, files[i]))
            return 0;
    for (i = 0; i < nfolders; i++)
        if (under(name, folders[i]))
            return 0;
    list_drop(folders, &nfolders, name);
    return 1;
}

int folder_exists(const char *path)
{
    return is_folder(path);
}

int file_exists(const char *path)
{
    char name[64];
    int fd;

    if (!sim_file(path, name, sizeof name) || (fd = sh_open(name, 0)) < 0)
        return 0;
    sh_close(fd);
    return 1;
}

/* "PATH TEXT": the file, and each folder on the way to it. */
static void seed(const char *line)
{
    char path[64];
    const char *sp = strchr(line, ' ');
    size_t n = sp ? (size_t)(sp - line) : strlen(line), k;

    if (n >= sizeof path)
        return;
    memcpy(path, line, n);
    path[n] = 0;
    for (k = 3; k < n; k++)
        if (path[k] == '/') {
            path[k] = 0;
            make_folder(path);
            path[k] = '/';
        }
    put_file(path, 0, sp ? sp + 1 : "", sp ? strlen(sp + 1) : 0);
    printf("sim %lu ms: %s there already\n", (unsigned long)now_ms, path);
}

/* TALLFREE.DEBUG is sim_say.txt, on the run's card only. */
const char *read_text(const char *path)
{
    static char text[4096];
    char *t;

    if (strstr(path, "TALLFREE.CFG") != NULL)
        t = slurp("sim_settings.txt");
    else if (sim_card == CARD_RUN)
        t = slurp("sim_say.txt");
    else
        t = NULL;
    if (t == NULL)
        return NULL;
    snprintf(text, sizeof text, "%s", t);
    free(t);
    return text;
}

void target_done(int rc)
{
    screen_remove();
    printf("engine finished, code %d\n", rc);
    screen_log_write(1);
}

void target_enter(void)
{
    unsigned i;

    for (i = 0; i < 7; i++) {
        sim_vtables[i][0x12C / 4] = (uint32_t)(uintptr_t)sim_draw_string;
        sim_vtables[i][0x08 / 4] = (uint32_t)(uintptr_t)sim_clear;
        sim_vtables[i][0xC0 / 4] = (uint32_t)(uintptr_t)sim_fill;
        sim_vtables[i][0xBC / 4] = (uint32_t)(uintptr_t)sim_frame;
    }
    surface_vtable[0x18 / 4] = (uint32_t)(uintptr_t)sim_mark;
    surface_vtable[0x10 / 4] = (uint32_t)(uintptr_t)sim_ink;
    sim_icon_slots[0] = sim_icon_slots[1] = (uint32_t)(uintptr_t)sim_draw_icon;
    sim_icon_ctx = (uint32_t)(uintptr_t)icon_ctx;
    sim_row_word = (uint32_t)(uintptr_t)sim_draw_row;
    sim_tab_word = (uint32_t)(uintptr_t)sim_draw_tabs;
    for (i = 0; i < 94; i++)
        sim_page_table[i] = (uint32_t)(uintptr_t)sim_page_factory;
    load_events();
    raw_fd = sh_open("sim.raw", 4 | 1);
}

void target_leave(void) { }

int target_launch(int (*body)(void))
{
    int rc = body(), i, restored = 1;

    for (i = 0; i < 7; i++)
        if (sim_vtables[i][0x12C / 4] != (uint32_t)(uintptr_t)sim_draw_string
            || sim_vtables[i][0x08 / 4] != (uint32_t)(uintptr_t)sim_clear
            || sim_vtables[i][0xC0 / 4] != (uint32_t)(uintptr_t)sim_fill
            || sim_vtables[i][0xBC / 4] != (uint32_t)(uintptr_t)sim_frame)
            restored = 0;
    printf("sim %lu ms: done, code %d; tables %s, %u draws reached DrawString, "
           "%u keys reached the page, %lu flushes, %lu samples played\n",
           (unsigned long)now_ms, rc, restored ? "restored" : "NOT RESTORED",
           sim_drawn, page_saw_keys, (unsigned long)flushes, (unsigned long)nplayed);
    for (i = 0; i < nsaid; i++)
        printf("said %d: %s\n", i + 1, said[i]);
    if (check_expected() || !restored)
        rc = 1;
    played_flush();
    if (raw_fd >= 0)
        sh_close(raw_fd);
    return rc;
}
