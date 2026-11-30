/* menu.c — the emulator's menu and pause (menu.h, design.md §14).
 *
 * pico-oric's menu, page for page and row for row, so that the family
 * reads as one: the same items in the same order, the same function
 * keys, and Esc going back a page, or to the guest from the main page or
 * a page a key opened. On the CoCo's 32 cells and in capitals. The Disks
 * page (the CoCo's word, §12.6), on F2, puts the card's images in the
 * four drives, empties one, or makes a new disk for DSKINI (dskio.h).
 * The Snapshots page saves, loads and deletes four slots (§12.5,
 * snapio.h). The Machine page stages BASIC, the RAM and the cartridge,
 * the RS-DOS controller among them (§14).
 * Setup has the Keys row, which goes round the standard map, the
 * keyboard joystick as either stick and the card's layouts (keymapio.h),
 * and Fast tape, off for the tape's signal (cassette.h).
 */

#include "menu.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "pico/stdlib.h"

#include "picocalc_shell.h"

#include "board.h"
#include "card.h"
#include "core0.h"
#include "core1.h"
#include "display.h"
#include "rtc.h"
#include "dskio.h"
#include "handoff.h"
#include "kbd.h"
#include "keymapio.h"
#include "keymatrix.h"
#include "log.h"
#include "pico_coco_version.h"
#include "roms.h"
#include "sd.h"
#include "settingsio.h"
#include "snapio.h"
#include "southbridge.h"
#include "status.h"
#include "storage.h"
#include "tapeio.h"
#include "textpage.h"

/* The keyboard at the live loop's 30 Hz, which also feeds the MCU's 2.5 s
 * bus watchdog (hardware-notes.md §6.1). */
#define POLL_US 33333u
#define BAT_POLL_US 5000000u

/* Backlight register values step by 16 and clamp to 16-240
 * (hardware-notes.md §6). */
#define BKL_STEP   16u
#define BKL_LOWEST 16u

/* The page: a title, the rows from row 2, and at the foot the status
 * row and the keys that work here (§14). */
#define ROW_TOP    2
#define ROW_STATUS (TEXT_ROWS - 2)
#define ROW_KEYS   (TEXT_ROWS - 1)

enum { I_TAPES, I_DISKS, I_SNAPS, I_SETUP, I_MACHINE, I_RESET, I_POWER, I_SAVE, I_SHELL,
       I_ABOUT, I_COUNT };

enum { D_STATUS, D_PERF, D_BACKLIGHT, D_VOLUME, D_KEYS, D_FAST, D_VDG, D_ARTEFACTS, D_PHASE,
       D_BACKGROUND, D_DISK_SOUNDS, D_STEREO, D_COUNT };
_Static_assert(ROW_TOP + I_COUNT + 2 <= ROW_STATUS, "the main page's rows fit");
/* The layout's bindings go below the rows, as many as there is room
 * for: with the background's row, none. */
_Static_assert(ROW_TOP + D_COUNT <= ROW_STATUS, "the Setup page's rows fit");

/* The Tapes page: the card's tapes, a blank row, then a row of three
 * buttons for the deck. Tab moves the focus from the list along the
 * buttons and back (Shift+Tab the other way); Enter acts on what has it. */
enum { T_LIST, T_EJECT, T_REWIND, T_NEW, T_FOCI };
#define TAPE_BUTTONS (ROW_STATUS - 1)
#define TAPE_ROWS    (TAPE_BUTTONS - 1 - (ROW_TOP + 1))

/* The Disks page: one folder of the card, ".." inside a folder, its
 * folders, its images (dirlist.h), then the Tapes page's row of buttons:
 * one empties the drive, one makes a new disk for it. < > choose the
 * drive whatever has the focus; Enter opens a folder or inserts an
 * image, Backspace goes up. */
enum { K_LIST, K_EJECT, K_NEW, K_FOCI };
#define DISK_ROWS TAPE_ROWS

/* The Snapshots page: the four slots, each one's state and the day it
 * was saved, then the Tapes page's row of buttons, which save into the
 * slot chosen and delete it; Enter on a slot loads it. */
enum { N_LIST, N_SAVE, N_DELETE, N_FOCI };
_Static_assert(ROW_TOP + 1 + (int)SNAPIO_SLOTS < TAPE_BUTTONS, "the Snapshots page's rows fit");

/* The Machine page: BASIC, the RAM and the cartridge staged, and the
 * power-on that applies them. */
/* The slots and the switch show only with a Multi-Pak (§12.8). */
enum { M_BASIC, M_RAM, M_CART, M_SLOT1, M_SLOT2, M_SLOT3, M_SLOT4, M_SWITCH, M_APPLY, M_COUNT };
_Static_assert(M_SLOT4 - M_SLOT1 + 1 == COCO_MPI_SLOTS, "a row for each slot");
_Static_assert(ROW_TOP + M_COUNT + 2 <= ROW_STATUS, "the Machine page's rows fit");

static coco_frame_t *s_scr;
static settings_t    s_file;       /* what the file says, for the save */
static bool          s_bkl_set;
static card_job_t    s_job;        /* About's look at the card         */

static tapeio_entry_t s_list[COCO_TAPE_LIST_MAX];
static dirlist_t      s_disks;
static unsigned       s_drive;     /* the Disks page's, kept between openings */
static char           s_disk_dir[COCO_PATH_MAX] = DSKIO_DIR;   /* likewise   */
static char           s_carts[COCO_CART_LIST_MAX][COCO_PATH_MAX];
static uint32_t       s_cart_size[COCO_CART_LIST_MAX];   /* bytes, as listed */

static const unsigned k_rams[4] = { 4u, 16u, 32u, 64u };

/* The Machine page's cartridge and slot rows: none, the RS-DOS
 * controller, a Multi-Pak (the cartridge row's) or the SmartWatch (a
 * slot's), then the card's images by index, and past them, n_carts + s,
 * slot s's running image if the card no longer lists it. */
#define MENU_CART_NONE       (-1)
#define MENU_CART_RSDOS      (-2)
#define MENU_CART_MPI        (-3)
#define MENU_CART_SMARTWATCH (-4)
#define MENU_CART_SSC        (-5)
#define MENU_CART_ORCH90     (-6)
#define MENU_CART_RS232      (-7)
static unsigned       s_slot;      /* the Snapshots page's, kept between openings */

static struct {
    coco_t  *m;
    bool     card;
    bool     alt;
    bool     done;
    bool     direct;          /* opened at a page: closing it resumes */
    int      item;
    enum { P_MAIN, P_TAPES, P_DISKS, P_SNAPS, P_SETUP, P_MACHINE, P_ABOUT, P_HELP } page;
    char     status[TEXT_COLS + 1];
    int      battery;

    int      setup_sel;

    int      snap_focus;           /* N_LIST or a button            */
    bool     used[SNAPIO_SLOTS];
    uint16_t saved[SNAPIO_SLOTS];  /* FAT's date, 0 for none known  */

    unsigned n_tapes;
    int      tape_sel, tape_top;   /* into s_list                  */
    int      tape_focus;           /* T_LIST or a button            */

    unsigned n_disks;          /* s_disks.n, 0 with no card          */
    bool     disk_up;          /* inside a folder: a ".." row         */
    int      disk_sel, disk_top;   /* rows: "..", then s_disks      */
    int      disk_focus;           /* K_LIST or a button            */

    int      machine_sel;
    bool     st_ext;           /* staged: applied only by a power-on */
    unsigned st_ram;           /* index into k_rams                  */
    int      st_cart;          /* MENU_CART_*, else into s_carts      */
    int      run_cart;         /* the running cartridge's             */
    int      st_slot[COCO_MPI_SLOTS], run_slot[COCO_MPI_SLOTS];   /* likewise */
    unsigned st_switch, run_switch;   /* 0 to 3                       */
    unsigned n_carts;

    struct {
        bool     on;
        bool     disk;         /* a new disk's name, not a tape's    */
        char     text[COCO_MEDIA_NAME_MAX + 1];
        unsigned len;
    } name;

    int      sb_ver;
    int      temp_c;
    bool     about_job;
} s;

void menu_init(coco_frame_t *page) {
    s_scr = page;
    s_file = g_boot.settings;
}

static void say(const char *fmt, const char *arg) {
    snprintf(s.status, sizeof s.status, fmt, arg);
}

static const char *on_off(bool v) {
    return v ? "ON" : "OFF";
}

static const char *base(const char *path) {
    const char *b = strrchr(path, '/');
    return b ? b + 1 : path;
}

static unsigned ram_index(unsigned ram_k) {
    for (unsigned i = 0; i < 4; i++)
        if (k_rams[i] == ram_k) return i;
    return 3;
}

/* The machine as a line: "64K EXTENDED COLOR BASIC", "4K COLOR BASIC
 * 1.1", for the BASIC that RAM runs (roms.h). */
static const char *machine_name(bool ext, unsigned ram_k) {
    static char text[TEXT_COLS + 1];
    const char *why;
    rom_id_t b = roms_basic_for(&g_boot.job, ram_k, &ext, &why);
    snprintf(text, sizeof text, "%uK %s%s", ram_k, ext ? "EXTENDED COLOR BASIC" : "COLOR BASIC",
             ext ? "" : b == ROM_COCO_BAS11 ? " 1.1" : b == ROM_COCO_BAS13 ? " 1.3" : "");
    return text;
}

/* ---- drawing ------------------------------------------------------------- */

static void draw_main(void) {
    static const char *const items[I_COUNT] = {
        " TAPES...", " DISKS...", " SNAPSHOTS...", " SETUP...", " MACHINE...", " RESET",
        " POWER OFF/ON", " SAVE SETTINGS", " EXIT TO SHELL", " ABOUT...",
    };
    for (int i = 0; i < I_COUNT; i++)
        textpage_line(s_scr, ROW_TOP + i, items[i], i == s.item);
    /* Under the items, a row apart. The tape is not repeated here: the
     * status line and the Tapes page show it (the owner, 2026-11-22). */
    char line[TEXT_COLS + 1];
    snprintf(line, sizeof line, " %.30s", machine_name(g_machine.extended, g_machine.ram_k));
    textpage_line(s_scr, ROW_TOP + I_COUNT + 1, line, false);
    if (g_machine.rsdos) {
        const char *d = dskio_inserted(0);
        snprintf(line, sizeof line, " DISK 0: %.23s", d[0] ? base(d) : "NONE");
        textpage_line(s_scr, ROW_TOP + I_COUNT + 2, line, false);
    }
}

/* A page's row of buttons, from `first` to `end`, two spaces apart; the
 * one with the focus inverse. */
static void draw_buttons(const char *const label[], int first, int end, int focus) {
    textpage_line(s_scr, TAPE_BUTTONS, "", false);
    for (int b = first, col = 1; b < end; col += (int)strlen(label[b]) + 2, b++)
        textpage_put(s_scr, TAPE_BUTTONS, col, label[b], b == focus);
}

/* The focus after `f` (Tab) or before it (Shift+Tab), among the list,
 * focus 0, and the buttons to `end`; the list only when it has a row. */
static int focus_step(int f, int end, bool list, int dir) {
    do f = (f + end + dir) % end;
    while (f == 0 && !list);
    return f;
}

static void draw_tapes(void) {
    char line[TEXT_COLS + 1];
    textpage_line(s_scr, ROW_TOP, !s.card ? " NO CARD"
                                : s.n_tapes ? " FILE                  FIRST"
                                : " NO TAPES IN /COCO/TAPES/", true);
    for (int r = 0; r < TAPE_ROWS; r++) {
        int i = s.tape_top + r;
        line[0] = 0;
        if (i < (int)s.n_tapes) {
            const tapeio_entry_t *e = &s_list[i];
            bool here = strcmp(e->path, tapeio_inserted()) == 0;
            snprintf(line, sizeof line, "%c%-21.21s %-8.8s", here ? '*' : ' ', base(e->path),
                     e->name[0] ? e->name : "(EMPTY)");
        }
        textpage_line(s_scr, ROW_TOP + 1 + r, line,
                      s.tape_focus == T_LIST && i == s.tape_sel);
    }
    static const char *const button[] = {
        [T_EJECT] = "[EJECT]", [T_REWIND] = "[REWIND]", [T_NEW] = "[NEW TAPE]",
    };
    draw_buttons(button, T_EJECT, T_FOCI, s.tape_focus);
}

/* Which drive an image is in: 0 to 3, or a space. */
static char drive_of(const char *path) {
    for (unsigned d = 0; d < COCO_DISK_DRIVES; d++)
        if (strcasecmp(path, dskio_inserted(d)) == 0) return (char)('0' + d);
    return ' ';
}

/* The row of the folder's first entry, after ".." if there is one. */
static int disk_first(void) {
    return s.disk_up ? 1 : 0;
}

/* The list's rows: ".." and the folder's entries. */
static int disk_rows(void) {
    return disk_first() + (int)s.n_disks;
}

/* The entry a row shows, or NULL for the rows before them. */
static const dirlist_entry_t *disk_entry(int row) {
    int i = row - disk_first();
    return i >= 0 && i < (int)s.n_disks ? &s_disks.e[i] : NULL;
}

static void draw_disks(void) {
    char line[TEXT_COLS + 1];
    snprintf(line, sizeof line, " DRIVE < %c >  %.18s", '0' + s_drive,
             !s.card ? "NO CARD" : s.n_disks ? "IMAGE      IN RO"
             : s.disk_up ? "AN EMPTY FOLDER" : "NONE ON THE CARD");
    textpage_line(s_scr, ROW_TOP, line, true);
    for (int r = 0; r < DISK_ROWS; r++) {
        int i = s.disk_top + r;
        const dirlist_entry_t *e = disk_entry(i);
        line[0] = 0;
        if (i == 0 && s.disk_up) {
            /* Up, beside the folder this is: its end, if it is long. */
            const char *below = dirlist_below(s_disk_dir, DSKIO_DIR);
            size_t n = strlen(below), room = TEXT_COLS - 5u;
            snprintf(line, sizeof line, " .. /%s", n > room ? below + (n - room) : below);
        } else if (e && (e->flags & DIRLIST_FOLDER)) {
            snprintf(line, sizeof line, " %.29s/", e->name);
        } else if (e) {
            char full[COCO_PATH_MAX];
            dirlist_join(full, sizeof full, s_disk_dir, e->name);
            snprintf(line, sizeof line, " %-24.24s %c  %c", e->name, drive_of(full),
                     (e->flags & DIRLIST_RDONLY) ? '*' : ' ');
        }
        textpage_line(s_scr, ROW_TOP + 1 + r, line,
                      s.disk_focus == K_LIST && i == s.disk_sel);
    }
    if (!g_machine.rsdos)
        textpage_line(s_scr, TAPE_BUTTONS - 1, " FIT A DISK CONTROLLER: MACHINE", false);
    static const char *const button[] = { [K_EJECT] = "[EJECT]", [K_NEW] = "[NEW DISK]" };
    draw_buttons(button, K_EJECT, K_FOCI, s.disk_focus);
}

static void draw_setup(void) {
    char line[TEXT_COLS + 1];
    for (int i = 0; i < D_COUNT; i++) {
        switch (i) {
        case D_STATUS:
            snprintf(line, sizeof line, " STATUS LINE     < %s >", on_off(g_ui.status));
            break;
        case D_PERF:
            snprintf(line, sizeof line, " PERF LINE       < %s >", on_off(g_ui.perf_line));
            break;
        case D_BACKLIGHT:
            snprintf(line, sizeof line, " BACKLIGHT       < %u >", g_ui.backlight);
            break;
        case D_VOLUME:
            snprintf(line, sizeof line, " VOLUME          < %u >", g_ui.volume);
            break;
        case D_KEYS:
            /* In the column the others use; a card layout's name is cut
             * to the 11 characters that leave room for " >". */
            snprintf(line, sizeof line, " KEYS            < %.11s >",
                     g_ui.layout ? g_ui.layout->name : "STANDARD");
            break;
        case D_FAST:
            snprintf(line, sizeof line, " FAST TAPE       < %s >", on_off(g_ui.fast_tape));
            break;
        case D_VDG:
            /* The CoCo 2B's VDG, with lower case (display.h). */
            snprintf(line, sizeof line, " VDG             < %s >",
                     g_ui.vdg_t1 ? "6847T1" : "6847");
            break;
        case D_ARTEFACTS: {
            /* §9.5: XRoar's 2-bit renderer's, or its 5-bit one's. */
            static const char *const how[3] = { "OFF", "SIMPLE", "FULL" };
            snprintf(line, sizeof line, " ARTIFACTS       < %s >", how[g_ui.artefacts % 3u]);
            break;
        }
        case D_PHASE: {
            /* The phase drawn now; "random" chooses at each reset. */
            const char *now = g_ui.artefact_red ? "RED" : "BLUE";
            if (g_ui.artefact_phase == SETTINGS_PHASE_RANDOM)
                snprintf(line, sizeof line, " PHASE   < RANDOM, NOW %s >", now);
            else
                snprintf(line, sizeof line, " PHASE           < %s >", now);
            break;
        }
        case D_BACKGROUND:
            /* pico-atom's: the datasheet's dark green or orange, or black (§9.5). */
            snprintf(line, sizeof line, " BACKGROUND      < %s >", g_ui.dark_bg ? "DARK" : "BLACK");
            break;
        case D_DISK_SOUNDS:
            /* The drives' steps and motor (drivesnd.h). */
            snprintf(line, sizeof line, " DISK SOUNDS     < %s >", on_off(g_ui.disk_sounds));
            break;
        case D_STEREO:
            /* An Orchestra-90's two DACs, each to its own ear or both to
             * both, and through its jacks' network or raw (§12.10): the
             * page has no row to spare, so the two settings share one. */
            snprintf(line, sizeof line, " ORCH-90  < %s, %s >", g_ui.stereo ? "STEREO" : "MONO",
                     g_ui.orch90_filter ? "FILTERED" : "RAW");
            break;
        }
        textpage_line(s_scr, ROW_TOP + i, line, i == s.setup_sel);
    }
    /* The layout in force, two bindings a row as a .map file writes them
     * (keymatrix.h). */
    const keylayout_t *l = g_ui.layout;
    int row = ROW_TOP + D_COUNT;
    for (unsigned i = 0; l && i < l->n && row < ROW_STATUS; i += 2, row++) {
        char a[16] = "", b[16] = "";
        keymap_binding_str(&l->bind[i], a, sizeof a);
        if (i + 1u < l->n) keymap_binding_str(&l->bind[i + 1u], b, sizeof b);
        for (char *c = a; *c; c++) *c = (char)toupper((unsigned char)*c);
        for (char *c = b; *c; c++) *c = (char)toupper((unsigned char)*c);
        snprintf(line, sizeof line, " %-15s%s", a, b);
        textpage_line(s_scr, row, line, false);
    }
}

static void draw_snaps(void) {
    char line[TEXT_COLS + 1];
    textpage_line(s_scr, ROW_TOP, " SLOT                      DATE", true);
    for (unsigned i = 0; i < SNAPIO_SLOTS; i++) {
        /* YY/MM/DD, as FAT packs the date (snapio.h). */
        char date[12] = "--/--/--";
        uint16_t d = s.saved[i];
        if (s.used[i] && d)
            snprintf(date, sizeof date, "%02u/%02u/%02u", (1980u + (d >> 9)) % 100u,
                     (d >> 5) & 15u, d & 31u);
        snprintf(line, sizeof line, " SLOT %u: %-7s       %s", i + 1u,
                 !s.card ? "NO CARD" : s.used[i] ? "SAVED" : "EMPTY", date);
        textpage_line(s_scr, ROW_TOP + 1 + (int)i, line,
                      s.snap_focus == N_LIST && i == s_slot);
    }
    static const char *const button[] = { [N_SAVE] = "[SAVE]", [N_DELETE] = "[DELETE]" };
    draw_buttons(button, N_SAVE, N_FOCI, s.snap_focus);
}

static bool mpi_staged(void) { return s.st_cart == MENU_CART_MPI; }

static bool machine_row_shown(int r) {
    return (r < M_SLOT1 || r > M_SWITCH) || mpi_staged();
}

static bool machine_changed(int r) {
    if (!machine_row_shown(r)) return false;
    bool was_mpi = s.run_cart == MENU_CART_MPI;
    switch (r) {
    case M_BASIC: return s.st_ext != g_machine.extended;
    case M_RAM:   return k_rams[s.st_ram] != g_machine.ram_k;
    case M_CART:  return s.st_cart != s.run_cart;
    case M_SWITCH: return !was_mpi || s.st_switch != s.run_switch;
    case M_SLOT1: case M_SLOT2: case M_SLOT3: case M_SLOT4:
        return !was_mpi || s.st_slot[r - M_SLOT1] != s.run_slot[r - M_SLOT1];
    }
    return false;
}

/* What a choice names, as the settings file and carts.h write it. */
static const char *choice_name(int c, unsigned slot) {
    switch (c) {
    case MENU_CART_NONE:       return "";
    case MENU_CART_RSDOS:      return CARD_RSDOS;
    case MENU_CART_MPI:        return CARTS_MPI;
    case MENU_CART_SMARTWATCH: return CARTS_SMARTWATCH;
    case MENU_CART_SSC:        return CARTS_SSC;
    case MENU_CART_ORCH90:     return CARTS_ORCH90;
    case MENU_CART_RS232:      return CARTS_RS232;
    }
    if (c >= (int)s.n_carts) return g_boot.port.slot[slot].name;
    return s_carts[c];
}

/* As the row shows it. */
static const char *choice_label(int c, unsigned slot) {
    switch (c) {
    case MENU_CART_NONE:       return "NONE";
    case MENU_CART_RSDOS:      return "DISK CONTROLLER";
    case MENU_CART_MPI:        return "MULTI-PAK";
    case MENU_CART_SMARTWATCH: return "XT-RTC CLOCK";
    case MENU_CART_SSC:        return "SPEECH/SOUND";
    case MENU_CART_ORCH90:     return "ORCHESTRA-90";
    case MENU_CART_RS232:      return "RS-232 PAK";
    }
    return base(choice_name(c, slot));
}

/* The choice a running name is: among the card's, or n_carts + slot. */
static int choice_of(const char *name, unsigned slot) {
    switch (carts_kind(name)) {
    case CART_NONE:       return MENU_CART_NONE;
    case CART_RSDOS:      return MENU_CART_RSDOS;
    case CART_SMARTWATCH: return MENU_CART_SMARTWATCH;
    case CART_SSC:        return MENU_CART_SSC;
    case CART_ORCH90:     return MENU_CART_ORCH90;
    case CART_RS232:      return MENU_CART_RS232;
    case CART_MPI:        return MENU_CART_MPI;
    default:              break;
    }
    for (unsigned i = 0; i < s.n_carts; i++)
        if (strcmp(base(s_carts[i]), base(name)) == 0) return (int)i;
    return (int)s.n_carts + (int)slot;
}

static bool machine_staged(void) {
    for (int r = 0; r < M_APPLY; r++)
        if (machine_changed(r)) return true;
    return false;
}

/* A choice's ROM in bytes: Disk BASIC's 8 KB, an image's file as listed,
 * or the running one's; 0 for none. */
static uint32_t choice_size(int c, unsigned slot) {
    if (c == MENU_CART_RSDOS) return romset_images[ROM_COCO_DISK11].size;
    if (c == MENU_CART_SSC) return CARTS_SSC_BYTES;
    if (c == MENU_CART_ORCH90) return romset_images[ROM_ORCH90].size;
    if (c == MENU_CART_RS232) return romset_images[ROM_RS232].size;
    if (c < 0) return 0;
    if (c >= (int)s.n_carts) return g_boot.port.slot[slot].len;
    return s_cart_size[c];
}

/* What a choice is, in two lines of up to TEXT_COLS - 1. */
static void choice_info(int c, unsigned slot, bool in_mpi, char a[TEXT_COLS], char b[TEXT_COLS]) {
    a[0] = b[0] = 0;
    uint32_t n = choice_size(c, slot), k = (n + 1023u) / 1024u;
    switch (c) {
    case MENU_CART_NONE:
        snprintf(a, TEXT_COLS, "%s", in_mpi ? "EMPTY" : "NO CARTRIDGE");
        return;
    case MENU_CART_RSDOS:
        snprintf(a, TEXT_COLS, "DISK BASIC 1.1, 8K ROM");
        snprintf(b, TEXT_COLS, "NEEDS 16K OR MORE AND EXTENDED");
        return;
    case MENU_CART_SSC:
        snprintf(a, TEXT_COLS, "SPEECH/SOUND CARTRIDGE, 6K");
        snprintf(b, TEXT_COLS, "NEEDS PIC-7040-510 AND THE AL2");
        return;
    case MENU_CART_ORCH90:
        snprintf(a, TEXT_COLS, "ORCHESTRA-90 CC, 8K ROM");
        snprintf(b, TEXT_COLS, "NEEDS ORCH90.ROM IN /COCO/ROMS");
        return;
    case MENU_CART_RS232:
        snprintf(a, TEXT_COLS, "DELUXE RS-232 PAK, 4K ROM");
        snprintf(b, TEXT_COLS, "SERIAL ON THE USB-C PORT");
        return;
    case MENU_CART_SMARTWATCH:
        snprintf(a, TEXT_COLS, "A CLOCK, NO ROM");
        snprintf(b, TEXT_COLS, "OS-9'S CLOCK_BB LOOKS IN SLOT 4");
        return;
    case MENU_CART_MPI:
        snprintf(a, TEXT_COLS, "MULTI-PAK: FOUR SLOTS");
        snprintf(b, TEXT_COLS, "%uK AVAILABLE FOR ROMS", (unsigned)(COCO_CART_POOL / 1024u));
        return;
    }
    snprintf(a, TEXT_COLS, "%.30s", base(choice_name(c, slot)));
    if (n > COCO_CART_SIZE) snprintf(b, TEXT_COLS, "OVER 16K: WILL NOT LOAD");
    else if (cart_room(n) > n && n >= COCO_PAGE_SIZE)
        snprintf(b, TEXT_COLS, "%uK ROM, TAKES %uK", (unsigned)k, (unsigned)(cart_room(n) / 1024u));
    else snprintf(b, TEXT_COLS, "%uK ROM, STARTS ITSELF", (unsigned)k);
}

/* The Machine page's lines below its rows, from `row`: the choice on the
 * selected row, or the cartridge's, or with a Multi-Pak the switch's
 * slot's; and with a Multi-Pak, the room its ROMs take of the pool. */
static void machine_info(int row) {
    char a[TEXT_COLS], b[TEXT_COLS], line[TEXT_COLS + 1];
    bool mpi = mpi_staged();
    /* A cartridge only for the rows about one: on BASIC, RAM and Apply,
     * the machine alone. */
    bool about_cart = s.machine_sel == M_CART || s.machine_sel == M_SWITCH ||
                      (s.machine_sel >= M_SLOT1 && s.machine_sel <= M_SLOT4);
    if (!about_cart) {
        snprintf(line, sizeof line, " = %.28s", machine_name(s.st_ext, k_rams[s.st_ram]));
        textpage_line(s_scr, row, line, false);
        if (!s.card && !mpi) textpage_line(s_scr, row + 5, " NO CARD: NO CARTRIDGES", false);
        return;
    }
    int c = s.st_cart;
    unsigned k = 0;
    if (s.machine_sel >= M_SLOT1 && s.machine_sel <= M_SLOT4) k = (unsigned)(s.machine_sel - M_SLOT1);
    else if (mpi && s.machine_sel != M_CART) k = s.st_switch;
    if (mpi && s.machine_sel != M_CART) c = s.st_slot[k];
    choice_info(c, k, mpi && s.machine_sel != M_CART, a, b);
    if (mpi && s.machine_sel != M_CART) snprintf(line, sizeof line, " %u: %.28s", k + 1u, a);
    else snprintf(line, sizeof line, " %.30s", a);
    if (!mpi) {
        /* Room for the machine, the choice, and a word on the card. */
        char m[TEXT_COLS + 1];
        snprintf(m, sizeof m, " = %.28s", machine_name(s.st_ext, k_rams[s.st_ram]));
        textpage_line(s_scr, row, m, false);
        textpage_line(s_scr, row + 2, line, false);
        if (b[0]) {
            snprintf(line, sizeof line, " %.30s", b);
            textpage_line(s_scr, row + 3, line, false);
        }
        if (!s.card) textpage_line(s_scr, row + 5, " NO CARD: NO CARTRIDGES", false);
        return;
    }
    textpage_line(s_scr, row, line, false);
    uint32_t used = 0;
    for (unsigned j = 0; j < COCO_MPI_SLOTS; j++) {
        int c = s.st_slot[j];
        /* The Speech/Sound Cartridge's ROMs take their bytes, not a window. */
        used += c == MENU_CART_SSC ? CARTS_SSC_BYTES : cart_room(choice_size(c, j));
    }
    if (s.machine_sel == M_CART) {
        snprintf(line, sizeof line, " %.30s", b);
    } else {
        unsigned u = (unsigned)(used / 1024u), all = (unsigned)(COCO_CART_POOL / 1024u);
        snprintf(line, sizeof line, used > COCO_CART_POOL ? " ROMS %uK OF %uK: TOO MANY" : " ROMS %uK OF %uK",
                 u, all);
    }
    textpage_line(s_scr, row + 1, line, false);
}

static void draw_machine(void) {
    char line[TEXT_COLS + 1];
    int row = ROW_TOP;
    for (int i = 0; i < M_COUNT; i++) {
        if (!machine_row_shown(i)) continue;
        char mark = machine_changed(i) ? '*' : ' ';
        switch (i) {
        case M_BASIC:
            snprintf(line, sizeof line, "%cBASIC   < %s >", mark,
                     s.st_ext ? "EXTENDED" : k_rams[s.st_ram] <= 4u ? "COLOR 1.1" : "COLOR");
            break;
        case M_RAM:
            snprintf(line, sizeof line, "%cRAM     < %uK >", mark, k_rams[s.st_ram]);
            break;
        case M_CART:
            snprintf(line, sizeof line, "%cCART    < %.16s >", mark, choice_label(s.st_cart, 0));
            break;
        case M_SLOT1: case M_SLOT2: case M_SLOT3: case M_SLOT4: {
            unsigned k = (unsigned)(i - M_SLOT1);
            snprintf(line, sizeof line, "%c SLOT %u < %.16s >", mark, k + 1u,
                     choice_label(s.st_slot[k], k));
            break;
        }
        case M_SWITCH:
            snprintf(line, sizeof line, "%c SWITCH < %u >", mark, s.st_switch + 1u);
            break;
        case M_APPLY:
            snprintf(line, sizeof line, " (APPLY AND RESTART)");
            break;
        }
        textpage_line(s_scr, row++, line, i == s.machine_sel);
    }
    machine_info(row + 1);
}

static void about_rom(int row, rom_id_t id) {
    char line[TEXT_COLS + 1];
    const char *word = !s.about_job ? "" : s_job.found[id] ? "FOUND" : "--";
    bool running = (id == ROM_COCO_EXTBAS11 && g_machine.extended) || id == g_machine.basic;
    snprintf(line, sizeof line, "%c%-13s %s", running ? '*' : ' ', romset_images[id].file, word);
    textpage_line(s_scr, row, line, false);
}

static void draw_about(void) {
    char line[TEXT_COLS + 1];
    const board_info_t *b = &g_board;
    snprintf(line, sizeof line, " PICO-COCO %.21s", PICO_COCO_VERSION);
    textpage_line(s_scr, 2, line, false);
    snprintf(line, sizeof line, " BOARD %.25s", b->sdk_board);
    textpage_line(s_scr, 3, line, false);
    char sb[4] = "??";
    if (s.sb_ver >= 0) snprintf(sb, sizeof sb, "%02X", (unsigned)(s.sb_ver & 0xFF));
    int t = s.temp_c < -99 ? -99 : s.temp_c > 999 ? 999 : s.temp_c;
    snprintf(line, sizeof line, " %s %u MHZ SB %s %dC", b->chip ? b->chip : "?",
             (unsigned)((b->clk_sys_hz / 1000000u) % 1000u), sb, t);
    textpage_line(s_scr, 4, line, false);
    snprintf(line, sizeof line, " %.30s", machine_name(g_machine.extended, g_machine.ram_k));
    textpage_line(s_scr, 5, line, false);
    textpage_line(s_scr, 7, s.about_job ? " " COCO_ROM_DIR "/:" : " NO CARD: ROMS NOT READ", false);
    /* Five rows: BASIC's four ROMs, then the cartridges' (§12.9, §12.10). */
    _Static_assert(9 + ROM_COCO_BAS11 < ROW_STATUS - 1, "the About page's ROM rows fit");
    for (int id = 0; id <= ROM_COCO_BAS11; id++) about_rom(8 + id, (rom_id_t)id);
    const char *ssc = !s.about_job                                                 ? ""
                      : s_job.found[ROM_SSC_PIC7040] && s_job.found[ROM_SSC_AL2] ? "OK"
                                                                                  : "--";
    snprintf(line, sizeof line, " SSC %-2s  ORCH90 %-2s  RS232 %s", ssc,
             !s.about_job ? "" : s_job.found[ROM_ORCH90] ? "OK" : "--",
             !s.about_job ? "" : s_job.found[ROM_RS232] ? "OK" : "--");
    textpage_line(s_scr, 9 + ROM_COCO_BAS11, line, false);
    const char *err = settingsio_error();
    snprintf(line, sizeof line, " SETTINGS %.22s",
             err[0] ? err : settingsio_state_str(settingsio_state()));
    textpage_line(s_scr, ROW_STATUS - 1, line, false);
}

static void draw_help(void) {
    /* Twelve rows between the title and the status row. */
    static const char *const keys[][2] = {
        { "F1/2/3", "TAPES DISKS SNAPSHOTS" },
        { "F4/5/10", "SETUP MACHINE ABOUT" },
        { "ALT+M",  "MENU" },
        { "ALT+H",  "THESE KEYS" },
        { "ALT+P",  "PAUSE" },
        { "ALT+K",  "RESET BUTTON" },
        { "ALT+O",  "POWER OFF AND ON" },
        { "F4 KEYS", "JOYSTICK: ARROWS, ]" },
        { "ESC",    "BREAK" },
        { "CTRL",   "CLEAR, OS-9'S CONTROL" },
        { "TAB",    "CLEAR" },
        { "BKSP",   "LEFT ARROW" },
    };
    _Static_assert(sizeof keys / sizeof keys[0] <= ROW_STATUS - ROW_TOP,
                   "the keys fit above the status row");
    char line[TEXT_COLS + 1];
    int row = ROW_TOP;
    for (unsigned i = 0; i < sizeof keys / sizeof keys[0]; i++) {
        snprintf(line, sizeof line, " %-8s%s", keys[i][0], keys[i][1]);
        textpage_line(s_scr, row++, line, false);
    }
}

static void draw_battery(void) {
    if (s.battery < 0) return;
    unsigned pct = (unsigned)s.battery & 0x7Fu;
    char text[12];
    snprintf(text, sizeof text, "%s %u%% ", s.battery & 0x80 ? "CHG" : "BAT",
             pct > 100u ? 100u : pct);
    textpage_put(s_scr, 0, TEXT_COLS - (int)strlen(text), text, true);
}

static bool read_battery(void) {
    uint8_t r[2];
    int was = s.battery;
    s.battery = sb_read(SB_REG_BAT, r) == SB_OK ? r[1] : -1;
    return s.battery != was;
}

static void draw(void) {
    static const char *const title[] = {
        [P_MAIN] = " PICO-COCO",          [P_TAPES] = " PICO-COCO: TAPES",
        [P_DISKS] = " PICO-COCO: DISKS",
        [P_SNAPS] = " PICO-COCO: SNAPSHOTS",
        [P_SETUP] = " PICO-COCO: SETUP",  [P_MACHINE] = " PICO-COCO: MACHINE",
        [P_ABOUT] = " PICO-COCO: ABOUT",  [P_HELP] = " PICO-COCO: KEYS",
    };
    static const char *const keys[] = {
        [P_MAIN] = " ARROWS ENTER  ESC RESUMES",  [P_TAPES] = " ENTER INSERTS  TAB  ESC BACK",
        [P_DISKS] = " < > DRIVE  ENTER  TAB  ESC BACK",
        [P_SNAPS] = " ENTER LOADS  ESC BACK",
        [P_SETUP] = " < > CHANGES  ESC BACK",     [P_MACHINE] = " < > STAGES  ENTER  ESC BACK",
        [P_ABOUT] = " ESC BACK",                  [P_HELP] = " ESC RESUMES",
    };
    textpage_clear(s_scr);
    textpage_line(s_scr, 0, title[s.page], true);
    draw_battery();
    switch (s.page) {
    case P_TAPES:   draw_tapes(); break;
    case P_DISKS:   draw_disks(); break;
    case P_SNAPS:   draw_snaps(); break;
    case P_SETUP:   draw_setup(); break;
    case P_MACHINE: draw_machine(); break;
    case P_ABOUT:   draw_about(); break;
    case P_HELP:    draw_help(); break;
    default:        draw_main(); break;
    }
    if (s.name.on) {
        char line[TEXT_COLS + 1];
        int at = snprintf(line, sizeof line, " %s NAME: %s", s.name.disk ? "DISK" : "TAPE",
                          s.name.text);
        textpage_line(s_scr, ROW_STATUS, line, false);
        if (at < TEXT_COLS) textpage_put(s_scr, ROW_STATUS, at, " ", true);
        textpage_line(s_scr, ROW_KEYS, " ENTER MAKES IT  ESC CANCELS", true);
    } else {
        textpage_line(s_scr, ROW_STATUS, s.status, false);
        const char *k = keys[s.page];
        if (s.page == P_TAPES && s.tape_focus != T_LIST) k = " ENTER  TAB  ESC BACK";
        if (s.page == P_SNAPS && s.snap_focus != N_LIST) k = " ENTER  ESC BACK";
        textpage_line(s_scr, ROW_KEYS, k, true);
    }
    display_present(s_scr, NULL);
    display_settle();   /* the border now, not at the next key */
}

/* ---- opening the pages ------------------------------------------------------ */

static void open_tapes(void) {
    s.n_tapes = s.card ? tapeio_list(s_list, COCO_TAPE_LIST_MAX) : 0;
    s.page = P_TAPES;
    s.tape_sel = 0;
    s.tape_focus = s.n_tapes ? T_LIST : T_EJECT;
    for (unsigned i = 0; i < s.n_tapes; i++)
        if (strcmp(s_list[i].path, tapeio_inserted()) == 0) s.tape_sel = (int)i;
    s.tape_top = s.tape_sel >= TAPE_ROWS ? s.tape_sel - TAPE_ROWS + 1 : 0;
    /* The list in the log too, for a check driven over the UART. */
    for (unsigned i = 0; i < s.n_tapes; i++)
        log_core1("  tapes        : %2u %s, %lu bytes, first \"%s\"%s\n", i + 1u, s_list[i].path,
                  (unsigned long)s_list[i].size, s_list[i].name,
                  s_list[i].type == 2 ? ", code" : "");
}

/* The folder s_disk_dir listed, and `select` chosen if it is there (a
 * name in the folder), else the first entry. A folder gone from the card
 * is left for DSKIO_DIR. */
static void disks_load(const char *select) {
    uint32_t t0 = time_us_32();
    dirlist_clear(&s_disks);
    if (s.card && !dskio_list(s_disk_dir, &s_disks) && strcmp(s_disk_dir, DSKIO_DIR) != 0) {
        snprintf(s_disk_dir, sizeof s_disk_dir, "%s", DSKIO_DIR);
        select = NULL;
        (void)dskio_list(s_disk_dir, &s_disks);
    }
    s.n_disks = s_disks.n;
    s.disk_up = dirlist_below(s_disk_dir, DSKIO_DIR)[0] != 0;
    s.disk_sel = s.n_disks ? disk_first() : 0;
    s.disk_focus = disk_rows() ? K_LIST : K_EJECT;
    for (unsigned i = 0; select && i < s.n_disks; i++)
        if (strcasecmp(s_disks.e[i].name, select) == 0) s.disk_sel = disk_first() + (int)i;
    s.disk_top = s.disk_sel >= DISK_ROWS ? s.disk_sel - DISK_ROWS + 1 : 0;
    if (s_disks.total > s.n_disks)
        snprintf(s.status, sizeof s.status, " FIRST %u OF %u SHOWN", s.n_disks % 1000u,
                 s_disks.total % 100000u);
    log_core1("  disks        : %s, %u entries%s%s, listed in %lu us\n", s_disk_dir,
              s_disks.total, s_disks.total > s.n_disks ? ", not all held" : "",
              s.card ? "" : " (no card)", (unsigned long)(time_us_32() - t0));
    /* The first 16, so a big folder does not flood the log. */
    for (unsigned i = 0; i < 16u && i < s.n_disks; i++) {
        const dirlist_entry_t *e = &s_disks.e[i];
        log_core1("  disks        : %2u %s%s, %lu bytes%s\n", i + 1u, e->name,
                  (e->flags & DIRLIST_FOLDER) ? "/" : "", (unsigned long)e->size,
                  (e->flags & DIRLIST_RDONLY) ? ", read-only" : "");
    }
}

/* Opened in the folder of the disk in the drive, if there is one; else
 * where the page was last. */
static void open_disks(void) {
    s.page = P_DISKS;
    const char *in = dskio_inserted(s_drive);
    if (in[0] && dirlist_within(in, DSKIO_DIR)) {
        dirlist_folder_of(s_disk_dir, sizeof s_disk_dir, in);
        disks_load(base(in));
    } else {
        disks_load(NULL);
    }
    log_core1("  disks        : page open, drive %u\n", s_drive);
}

static void refresh_slots(void) {
    for (unsigned i = 0; i < SNAPIO_SLOTS; i++)
        s.used[i] = s.card && snapio_exists(i, &s.saved[i]);
}

static void open_snaps(void) {
    refresh_slots();
    s.page = P_SNAPS;
    s.snap_focus = N_LIST;
    unsigned used = 0;
    char which[2 * SNAPIO_SLOTS + 1] = "";
    for (unsigned i = 0; i < SNAPIO_SLOTS; i++) {
        if (!s.used[i]) continue;
        which[2 * used] = ' ';
        which[2 * used + 1] = (char)('1' + i);
        which[2 * ++used] = 0;
    }
    log_core1("  snapshot     : page open, slot %u, %u of %u slots in use%s%s\n", s_slot + 1u, used,
              SNAPIO_SLOTS, used ? ":" : "", which);
}

static void open_machine(void) {
    s.page = P_MACHINE;
    s.machine_sel = M_BASIC;
    s.st_ext = g_machine.extended;
    s.st_ram = ram_index(g_machine.ram_k);
    s.n_carts = s.card ? card_cart_list(s_carts, s_cart_size, COCO_CART_LIST_MAX) : 0;
    /* The running port among the card's; an image the card no longer
     * lists is offered as itself, after them (choice_of). */
    const port_media_t *pm = &g_boot.port;
    s.run_cart = pm->mpi ? MENU_CART_MPI : choice_of(pm->slot[0].name, 0);
    for (unsigned k = 0; k < COCO_MPI_SLOTS; k++)
        s.run_slot[k] = pm->mpi ? choice_of(pm->slot[k].name, k) : MENU_CART_NONE;
    s.run_switch = pm->mpi ? pm->mpi_switch : COCO_MPI_SLOTS - 1u;
    s.st_cart = s.run_cart;
    memcpy(s.st_slot, s.run_slot, sizeof s.st_slot);
    s.st_switch = s.run_switch;
    for (unsigned i = 0; i < s.n_carts; i++)
        log_core1("  carts        : %2u %s\n", i + 1u, s_carts[i]);
}

static void open_about(void) {
    uint8_t r[2];
    s.page = P_ABOUT;
    s.sb_ver = sb_read(SB_REG_VER, r) == SB_OK ? r[1] : -1;
    s.temp_c = board_temp_c();
    s.about_job = s.card;
    if (s.card) card_roms_mounted(&s_job, NULL, NULL, NULL);
    log_core1("  about        : %s, %s, id %s, %lu MHz, southbridge %d, die %d C, %s, settings %s\n",
              PICO_COCO_VERSION, g_board.chip, g_board.unique_id,
              (unsigned long)(g_board.clk_sys_hz / 1000000u), s.sb_ver, s.temp_c,
              machine_name(g_machine.extended, g_machine.ram_k),
              settingsio_error()[0] ? settingsio_error() : settingsio_state_str(settingsio_state()));
}

/* ---- actions --------------------------------------------------------------- */

static void save_settings(void) {
    if (!s.card) { say(" NO CARD: NOT SAVED", ""); return; }
    /* Static: four disks' paths make it too big for core 1's stack. */
    static settings_t out;
    out = s_file;
    /* The machine as it runs, not as the Machine page has it staged
     * (EL §10). */
    out.extended = g_machine.extended;
    out.ram_k = g_machine.ram_k;
    carts_to_settings(&g_boot.port, &out);
    out.volume = g_ui.volume;
    out.perf = g_ui.perf_line;
    out.status = g_ui.status;
    if (s_bkl_set) out.backlight = g_ui.backlight;
    out.fast_tape = g_ui.fast_tape;
    out.vdg_t1 = g_ui.vdg_t1;
    out.artefacts = g_ui.artefacts;
    out.artefact_phase = g_ui.artefact_phase;
    out.dark_bg = g_ui.dark_bg;
    out.disk_sounds = g_ui.disk_sounds;
    out.stereo = g_ui.stereo;
    out.orch90_filter = g_ui.orch90_filter;
    /* A layout a loaded file chose is not the user's choice, so the file
     * keeps the one it had (§11.3). */
    if (!keymapio_chosen_by()[0])
        snprintf(out.layout, sizeof out.layout, "%s", g_ui.layout ? g_ui.layout->name : "");
    settings_card_name(SETTINGS_TAPE_DIR, tapeio_chosen() ? tapeio_inserted() : "", out.boot_tape);
    for (unsigned d = 0; d < COCO_DISK_DRIVES; d++)
        settings_card_name(SETTINGS_DISK_DIR, dskio_inserted(d), out.boot_disk[d]);
    const char *err = settingsio_save(&out);
    if (!err) s_file = out;
    say(err ? " NOT SAVED: %.20s" : " SETTINGS SAVED", err);
}

/* Apply and restart (§14): a power-on of the staged machine, or the
 * running one left as it is, and the status row says why. */
static void apply_machine(void) {
    /* Refused while a recording is not on the card yet (EL §10): the
     * power-on would drop it. */
    if (tapeio_unsaved(s.m)) { say(" A RECORDING IS NOT SAVED", ""); return; }
    bool ext = s.st_ext;
    const char *why;
    rom_id_t basic = roms_basic_for(&g_boot.job, k_rams[s.st_ram], &ext, &why);
    if (basic == ROM_UNKNOWN || ext != s.st_ext) { say(" %.30s", why ? why : "NO BASIC"); return; }
    machine_t mc = { .ram_k = k_rams[s.st_ram], .basic = basic, .extended = ext };
    /* The port as staged (carts.h). */
    static port_media_t want;
    if (mpi_staged()) {
        memset(&want, 0, sizeof want);
        want.mpi = true;
        want.mpi_switch = (uint8_t)s.st_switch;
        for (unsigned k = 0; k < COCO_MPI_SLOTS; k++)
            snprintf(want.slot[k].name, sizeof want.slot[k].name, "%s", choice_name(s.st_slot[k], k));
    } else {
        carts_single(&want, choice_name(s.st_cart, 0));
    }
    if (carts_has(&want, CART_RSDOS)) {
        const char *no = roms_rsdos_why(mc.ram_k, mc.extended);
        if (no) { say(" %.30s", no); return; }
    }
    bool port_changed = want.mpi != g_boot.port.mpi || want.mpi_switch != g_boot.port.mpi_switch;
    for (unsigned k = 0; k < COCO_MPI_SLOTS; k++)
        port_changed |= strcmp(want.slot[k].name, g_boot.port.slot[k].name) != 0;
    if (port_changed) {
        /* Straight into the machine's pool (carts.h): a slot that will
         * not load stops the restart, and the running port's ROMs are
         * read in again, as they were. */
        say(" READING THE CARTRIDGES...", "");
        draw();
        const char *err = carts_load(&want, &g_boot.job);
        if (err) {
            (void)carts_load(&g_boot.port, &g_boot.job);
            say(" %.30s", err);
            return;
        }
        g_boot.port = want;
        for (unsigned k = 0; k < COCO_MPI_SLOTS; k++)   /* a layout may name one (§11.3) */
            if (carts_kind(want.slot[k].name) == CART_ROM) keymapio_file_loaded(want.slot[k].name);
    }
    log_core1("  machine      : restarting as %s%s%s\n", machine_name(mc.extended, mc.ram_k),
              g_boot.port.mpi ? ", Multi-Pak at " : carts_label(&g_boot.port)[0] ? ", " : "",
              carts_label(&g_boot.port));
    g_ui.restart_cfg = mc;
    g_ui.restart = true;
    s.done = true;
}

static void exit_to_shell(void) {
    if (tapeio_unsaved(s.m)) { say(" A RECORDING IS NOT SAVED", ""); return; }
    if (!picocalc_shell_loader_present()) { say(" NOT STARTED BY UF2 LOADER", ""); return; }
    if (!picocalc_shell_card_present()) { say(" NO CARD TO LOAD THE SHELL", ""); return; }
    log_core1("  menu         : exit to the shell\n");
    say(" EXITING TO THE SHELL...", "");
    draw();
    if (s.card) storage_unmount();
    busy_wait_ms(100);   /* the UART's last line */
    picocalc_shell_exit();
    s.card = storage_mount() == 0;
    say(" CANNOT RETURN TO THE SHELL", "");
}

static void open_item(void) {
    s.status[0] = 0;
    switch (s.item) {
    case I_TAPES:   open_tapes(); break;
    case I_DISKS:   open_disks(); break;
    case I_SNAPS:   open_snaps(); break;
    case I_SETUP:   s.page = P_SETUP; s.setup_sel = D_STATUS; break;
    case I_MACHINE: open_machine(); break;
    case I_RESET:   g_ui.reset = true; s.done = true; break;
    case I_POWER:
        /* Off and on (§13.3): RAM cleared, BASIC started cold, the
         * media left in. Refused as Apply is, for a recording. */
        if (tapeio_unsaved(s.m)) { say(" A RECORDING IS NOT SAVED", ""); break; }
        g_ui.power = true;
        s.done = true;
        break;
    case I_SAVE:    save_settings(); break;
    case I_SHELL:   exit_to_shell(); break;
    case I_ABOUT:   open_about(); break;
    }
}

/* ---- naming a new tape ------------------------------------------------------ */

static void name_start(bool disk) {
    s.name.on = true;
    s.name.disk = disk;
    if (disk) dskio_next_name(s_disk_dir, s.name.text);
    else tapeio_next_name(s.name.text);
    s.name.len = (unsigned)strlen(s.name.text);
    s.status[0] = 0;
}

/* Letters, digits and -: a name any card takes and the VDG shows. */
static bool name_char(uint8_t c) {
    return c < 0x80u && (isalnum(c) || c == '-');
}

static void name_make(void) {
    if (!s.name.len) return;
    s.name.on = false;
    if (s.name.disk) {
        const char *err = dskio_new(s.m, s_drive, s_disk_dir, s.name.text);
        if (err) { say(" NO NEW DISK: %.18s", err); return; }
        disks_load(base(dskio_inserted(s_drive)));
        say(" IN DRIVE %c: DSKINI IT", (char[]){ (char)('0' + s_drive), 0 });
        return;
    }
    const char *err = tapeio_new(s.m, s.name.text);
    if (err) { say(" NO NEW TAPE: %.18s", err); return; }
    say(" IN: %.12s, CSAVE ONTO IT", base(tapeio_inserted()));
    s.n_tapes = tapeio_list(s_list, COCO_TAPE_LIST_MAX);
    for (unsigned i = 0; i < s.n_tapes; i++)
        if (strcmp(s_list[i].path, tapeio_inserted()) == 0) s.tape_sel = (int)i;
    if (s.n_tapes) s.tape_focus = T_LIST;
    if (s.tape_sel >= s.tape_top + TAPE_ROWS) s.tape_top = s.tape_sel - TAPE_ROWS + 1;
}

static void key_name(uint8_t c) {
    switch (c) {
    case PICOCALC_KEY_ENTER: name_make(); return;
    case PICOCALC_KEY_ESC:   s.name.on = false; return;
    case PICOCALC_KEY_BACKSPACE:
    case PICOCALC_KEY_DEL:
        if (s.name.len) s.name.text[--s.name.len] = 0;
        return;
    }
    if (name_char(c) && s.name.len < COCO_MEDIA_NAME_MAX) {
        s.name.text[s.name.len++] = (char)toupper(c);
        s.name.text[s.name.len] = 0;
    }
}

/* ---- keys ------------------------------------------------------------------- */

static void key_tapes(uint8_t c) {
    int last = (int)s.n_tapes - 1;
    bool list = s.tape_focus == T_LIST;
    switch (c) {
    case PICOCALC_KEY_TAB:  s.tape_focus = focus_step(s.tape_focus, T_FOCI, s.n_tapes, +1); break;
    case PICOCALC_KEY_HOME: s.tape_focus = focus_step(s.tape_focus, T_FOCI, s.n_tapes, -1); break;
    case PICOCALC_KEY_UP:   if (list && s.tape_sel > 0) s.tape_sel--; break;
    case PICOCALC_KEY_DOWN: if (list && s.tape_sel < last) s.tape_sel++; break;
    case PICOCALC_KEY_ENTER:
        if (s.tape_focus == T_EJECT) {
            const char *err = tapeio_insert(s.m, NULL);
            say(err ? " NOT EJECTED: %.18s" : " TAPE EJECTED", err);
        } else if (s.tape_focus == T_REWIND) {
            if (!s.m->tape.inserted) { say(" THE DECK IS EMPTY", ""); return; }
            tapeio_rewind(s.m);
            say(" REWOUND", "");
            return;
        } else if (s.tape_focus == T_NEW) {
            if (!s.card) { say(" NO CARD", ""); return; }
            name_start(false);
            return;
        } else {
            if (!s.n_tapes) return;
            const tapeio_entry_t *e = &s_list[s.tape_sel];
            const char *err = tapeio_insert(s.m, e->path);
            if (err) { say(" NOT IN: %.22s", err); return; }
            if (e->name[0]) say(e->type == 2 ? " IN: CLOADM\"%.8s\"" : " IN: CLOAD\"%.8s\"", e->name);
            else say(" IN THE DECK: %.18s", base(e->path));
        }
        s.page = P_MAIN;
        return;
    case PICOCALC_KEY_ESC:
        s.page = P_MAIN;
        return;
    }
    if (s.tape_sel < s.tape_top) s.tape_top = s.tape_sel;
    if (s.tape_sel >= s.tape_top + TAPE_ROWS) s.tape_top = s.tape_sel - TAPE_ROWS + 1;
}

/* Up a folder, the one left selected. */
static void disks_up(void) {
    char left[COCO_PATH_MAX];
    if (!dirlist_up(s_disk_dir, DSKIO_DIR, left, sizeof left)) return;
    s.status[0] = 0;
    disks_load(left);
}

static void key_disks(uint8_t c) {
    int last = disk_rows() - 1;
    bool list = s.disk_focus == K_LIST;
    switch (c) {
    case PICOCALC_KEY_BACKSPACE:
        disks_up();
        return;
    case PICOCALC_KEY_TAB:  s.disk_focus = focus_step(s.disk_focus, K_FOCI, last >= 0, +1); break;
    case PICOCALC_KEY_HOME: s.disk_focus = focus_step(s.disk_focus, K_FOCI, last >= 0, -1); break;
    case PICOCALC_KEY_UP:   if (list && s.disk_sel > 0) s.disk_sel--; break;
    case PICOCALC_KEY_DOWN: if (list && s.disk_sel < last) s.disk_sel++; break;
    /* A screen at a time, the selection keeping its row (Shift+Up and
     * Shift+Down, HW §6.3; the owner, 2026-11-24). */
    case PICOCALC_KEY_PAGE_UP:
        if (!list) break;
        s.disk_sel = s.disk_sel > DISK_ROWS ? s.disk_sel - DISK_ROWS : 0;
        s.disk_top = s.disk_top > DISK_ROWS ? s.disk_top - DISK_ROWS : 0;
        break;
    case PICOCALC_KEY_PAGE_DOWN: {
        if (!list || last < 0) break;
        int top_max = last >= DISK_ROWS ? last - DISK_ROWS + 1 : 0;
        s.disk_sel = s.disk_sel + DISK_ROWS < last ? s.disk_sel + DISK_ROWS : last;
        s.disk_top = s.disk_top + DISK_ROWS < top_max ? s.disk_top + DISK_ROWS : top_max;
        break;
    }
    case PICOCALC_KEY_LEFT:
    case PICOCALC_KEY_RIGHT:
        s_drive = (s_drive + (c == PICOCALC_KEY_RIGHT ? 1u : COCO_DISK_DRIVES - 1u)) % COCO_DISK_DRIVES;
        s.status[0] = 0;
        break;
    case PICOCALC_KEY_ENTER: {
        char d[2] = { (char)('0' + s_drive), 0 };
        if (s.disk_focus == K_EJECT) {
            const char *err = dskio_insert(s.m, s_drive, NULL);
            if (err) say(" NOT EMPTIED: %.18s", err);
            else say(" DRIVE %s EMPTIED", d);
        } else if (s.disk_focus == K_NEW) {
            if (!s.card) { say(" NO CARD", ""); return; }
            name_start(true);
        } else if (s.disk_sel == 0 && s.disk_up) {
            disks_up();
        } else if (disk_entry(s.disk_sel)) {
            const dirlist_entry_t *e = disk_entry(s.disk_sel);
            char full[COCO_PATH_MAX];
            if (!dirlist_join(full, sizeof full, s_disk_dir, e->name)) {
                say(" THE PATH IS TOO LONG", "");
                return;
            }
            if (e->flags & DIRLIST_FOLDER) {
                s.status[0] = 0;
                snprintf(s_disk_dir, sizeof s_disk_dir, "%s", full);
                disks_load(NULL);
                return;
            }
            const char *err = dskio_insert(s.m, s_drive, full);
            if (err) { say(" NOT IN: %.22s", err); return; }
            char line[TEXT_COLS + 1];
            snprintf(line, sizeof line, " IN DRIVE %c: %.18s", d[0], e->name);
            say("%s", line);
        }
        return;
    }
    case PICOCALC_KEY_ESC:
        s.page = P_MAIN;
        return;
    }
    if (s.disk_sel < s.disk_top) s.disk_top = s.disk_sel;
    if (s.disk_sel >= s.disk_top + DISK_ROWS) s.disk_top = s.disk_sel - DISK_ROWS + 1;
}

/* ---- snapshots ---------------------------------------------------------------- */

/* The machine as a state needs it (§12.5, EL §8.5): powered on here, on
 * core 1 with the guest parked, as the load that follows changes it,
 * with core 0's own power-on. For a state for another machine, and for
 * one for this machine while it waits on the tape, which a load cannot
 * take over. False, with the status row saying why and the machine as
 * it was, when the card cannot give the machine. */
static bool snap_switch(const snap_info_t *in) {
    machine_t mc;
    snap_status_t st;
    const char *why = snapio_machine(s.m, in, &mc, &st);
    if (why) {
        log_core1("  snapshot     : slot %u: %s; not loaded\n", s_slot + 1u, why);
        say(" %.30s", why);
        return false;
    }
    log_core1("  snapshot     : slot %u is the %s%s%s's; powering on as it\n", s_slot + 1u,
              machine_name(mc.extended, mc.ram_k),
              mc.mpi ? " with a Multi-Pak" : mc.rsdos ? " with the disk controller" : mc.cart ? " with " : "",
              mc.mpi || mc.rsdos ? "" : mc.cart ? carts_label(&g_boot.port) : "");
    core0_power_on(s.m, &mc);
    return true;
}

/* The state in the slot: on success the menu closes, and the guest
 * resumes from it. A state for another machine powers on as that
 * machine first (snap_switch). A load whose second pass failed has left
 * a machine part old and part new: it is not resumed, but powered on
 * again as it is configured (snapio.h). Refused, before anything, while
 * a recording is not on the card, as the Machine page's Apply is. */
static void snap_load(void) {
    if (tapeio_unsaved(s.m)) { say(" A RECORDING IS NOT SAVED", ""); return; }
    snap_info_t in;
    memset(&in, 0, sizeof in);
    bool recovered, changed = false;
    uint32_t t0 = time_us_32();
    snap_status_t st = snapio_check(s.m, s_slot, &in, &recovered);
    bool busy = coco_tape_pending(s.m) != TAPE_NONE || coco_disk_busy(s.m);
    if (snapshot_other_machine(st) || (st == SNAP_OK && busy)) {
        if (!snap_switch(&in)) return;
        st = SNAP_OK;
        /* A load that fails now leaves a machine just powered on, not
         * the one the user had: it is powered on again, as below. */
        changed = true;
    }
    if (st == SNAP_OK) {
        bool torn;
        st = snapio_load(s.m, &torn);
        changed = st != SNAP_OK && (changed || torn);
    }
    log_core1("  snapshot     : load slot %u: %s%s, %lu us\n", s_slot + 1u, snapshot_status_str(st),
              recovered ? " (from the unpublished .NEW)" : "", (unsigned long)(time_us_32() - t0));
    if (st == SNAP_OK) {
        /* A tape the state had in the deck and the card no longer has:
         * said on the status line, since the menu closes (snapio.h). */
        if (snapio_said()[0]) core1_note(snapio_said() + 1);
        s.done = true;
        return;
    }
    if (changed) {
        log_core1("  snapshot     : failed after the machine had changed; powering on again\n");
        core1_note("NOT LOADED: POWERED ON AGAIN");
        g_ui.restart_cfg = g_machine;
        g_ui.restart = true;
        s.done = true;
        return;
    }
    if (st == SNAP_IO && !s.used[s_slot]) {
        char line[TEXT_COLS + 1];
        snprintf(line, sizeof line, " SLOT %u IS EMPTY", s_slot + 1u);
        say("%s", line);
    } else {
        say(" NOT LOADED: %.19s", snapshot_status_str(st));
    }
}

static void key_snaps(uint8_t c) {
    switch (c) {
    case PICOCALC_KEY_TAB:  s.snap_focus = focus_step(s.snap_focus, N_FOCI, true, +1); break;
    case PICOCALC_KEY_HOME: s.snap_focus = focus_step(s.snap_focus, N_FOCI, true, -1); break;
    case PICOCALC_KEY_UP:
        if (s.snap_focus == N_LIST && s_slot > 0) { s_slot--; s.status[0] = 0; }
        break;
    case PICOCALC_KEY_DOWN:
        if (s.snap_focus == N_LIST && s_slot < SNAPIO_SLOTS - 1u) { s_slot++; s.status[0] = 0; }
        break;
    case PICOCALC_KEY_ENTER:
        if (!s.card) { say(" NO CARD", ""); break; }
        s.status[0] = 0;
        if (s.snap_focus == N_SAVE) {
            say(" SAVING...", "");
            draw();
            uint32_t us;
            snap_status_t st = snapio_save(s.m, s_slot, &us);
            log_core1("  snapshot     : save slot %u: %s, %lu us\n", s_slot + 1u,
                      snapshot_status_str(st), (unsigned long)us);
            if (st == SNAP_OK) {
                char line[TEXT_COLS + 1];
                snprintf(line, sizeof line, " SAVED IN SLOT %u", s_slot + 1u);
                say("%s", line);
            } else {
                say(" NOT SAVED: %.20s", snapshot_status_str(st));
            }
            refresh_slots();
        } else if (s.snap_focus == N_LIST) {
            say(" LOADING...", "");
            draw();
            s.status[0] = 0;
            snap_load();
        } else if (s.snap_focus == N_DELETE) {
            /* Destructive, so logged (EL §8.5). */
            bool gone = snapio_delete(s_slot);
            log_core1("  snapshot     : delete slot %u: %s\n", s_slot + 1u,
                      gone ? "deleted" : "nothing there");
            say(gone ? " DELETED" : " NOTHING TO DELETE", "");
            refresh_slots();
        }
        break;
    case PICOCALC_KEY_ESC:
        s.page = P_MAIN;
        break;
    }
}

static void key_main(uint8_t c) {
    switch (c) {
    case PICOCALC_KEY_UP:    s.item = (s.item + I_COUNT - 1) % I_COUNT; break;
    case PICOCALC_KEY_DOWN:  s.item = (s.item + 1) % I_COUNT; break;
    case PICOCALC_KEY_ENTER: open_item(); break;
    case PICOCALC_KEY_ESC:   s.done = true; break;
    }
}

static void set_backlight(int dir) {
    int v = (int)g_ui.backlight + dir;
    v = v < 1 ? 1 : v > 15 ? 15 : v;
    g_ui.backlight = (unsigned)v;
    s_bkl_set = true;
    (void)sb_write(SB_REG_BKL, (uint8_t)(v * (int)BKL_STEP), NULL);
}

/* Standard, then keymapio's list, round and round, as the siblings' Keys
 * row. */
/* The layouts in a row: the left stick's, analog then digital, the
 * standard map, the right stick's, digital then analog, then the card's
 * (keymatrix.h), so Left and Right from the standard map choose a stick
 * and a second press its analog way. Left and Right stop at the ends;
 * Enter (0) steps right and comes round. */
static void step_layout(int dir) {
    int n = (int)keymapio_count() + 1, at = KEYLAYOUT_STANDARD_AT;
    for (unsigned i = 0; i < keymapio_count(); i++)
        if (keymapio_get(i) == g_ui.layout) at = (int)i + (i >= KEYLAYOUT_STANDARD_AT);
    if (dir) {
        at += dir;
        if (at < 0 || at >= n) return;
    } else {
        at = (at + 1) % n;
    }
    keymapio_choose(at == KEYLAYOUT_STANDARD_AT
                        ? NULL
                        : keymapio_get((unsigned)(at - (at > KEYLAYOUT_STANDARD_AT))));
}

static void key_setup(uint8_t c) {
    int dir = 0;
    switch (c) {
    case PICOCALC_KEY_UP:    s.setup_sel = (s.setup_sel + D_COUNT - 1) % D_COUNT; return;
    case PICOCALC_KEY_DOWN:  s.setup_sel = (s.setup_sel + 1) % D_COUNT; return;
    case PICOCALC_KEY_LEFT:  dir = -1; break;
    case PICOCALC_KEY_RIGHT: dir = 1; break;
    case PICOCALC_KEY_ENTER: dir = 0; break;
    case PICOCALC_KEY_ESC:   s.page = P_MAIN; return;
    default: return;
    }
    s.status[0] = 0;
    switch (s.setup_sel) {
    case D_STATUS: g_ui.status = !g_ui.status; break;
    case D_PERF:   g_ui.perf_line = !g_ui.perf_line; break;
    case D_BACKLIGHT:
        if (dir) set_backlight(dir);
        break;
    case D_VOLUME:
        if (dir) {
            int v = (int)g_ui.volume + dir;
            g_ui.volume = (unsigned)(v < 0 ? 0 : v > 8 ? 8 : v);
        }
        break;
    case D_KEYS:
        step_layout(dir);
        break;
    case D_FAST:
        g_ui.fast_tape = !g_ui.fast_tape;
        say(g_ui.fast_tape ? "" : " THE TAPE PLAYS AT ITS OWN PACE", "");
        break;
    case D_VDG:
        g_ui.vdg_t1 = !g_ui.vdg_t1;
        display_set_t1(g_ui.vdg_t1);
        break;
    case D_ARTEFACTS:
        g_ui.artefacts = (uint8_t)((g_ui.artefacts + 3u + (dir < 0 ? -1 : 1)) % 3u);
        display_set_artefacts(g_ui.artefacts, g_ui.artefact_red);
        log_core1("  setup        : artifacts %s\n", settings_artefacts_str(g_ui.artefacts));
        break;
    case D_PHASE:
        /* Blue, red, random: blue and red take effect at once, without a
         * reset, as no real CoCo 1 or 2 could (§9.5); random keeps the
         * phase drawn until the next reset. */
        g_ui.artefact_phase = (uint8_t)((g_ui.artefact_phase + 3u + (dir < 0 ? -1 : 1)) % 3u);
        if (g_ui.artefact_phase == SETTINGS_PHASE_RANDOM) {
            say(" A NEW PHASE AT EACH RESET", "");
        } else {
            g_ui.artefact_red = g_ui.artefact_phase == SETTINGS_PHASE_RED;
            display_set_artefacts(g_ui.artefacts, g_ui.artefact_red);
        }
        log_core1("  setup        : artifact phase %s\n",
                  settings_phase_str(g_ui.artefact_phase));
        break;
    case D_BACKGROUND:
        g_ui.dark_bg = !g_ui.dark_bg;
        display_set_dark_bg(g_ui.dark_bg);
        log_core1("  setup        : background %s\n", g_ui.dark_bg ? "dark" : "black");
        break;
    case D_DISK_SOUNDS:
        g_ui.disk_sounds = !g_ui.disk_sounds;
        log_core1("  setup        : disk sounds %s\n", g_ui.disk_sounds ? "on" : "off");
        break;
    case D_STEREO: {
        /* Stereo filtered, stereo raw, mono filtered, mono raw: right and
         * Enter step on through them, left back. */
        int at = (g_ui.stereo ? 0 : 2) + (g_ui.orch90_filter ? 0 : 1);
        at = (at + (dir < 0 ? 3 : 1)) % 4;
        g_ui.stereo = at < 2;
        g_ui.orch90_filter = (at & 1) == 0;
        say(" ORCH-90: %s", g_ui.stereo ? (g_ui.orch90_filter ? "STEREO, FILTERED" : "STEREO, RAW")
                                        : (g_ui.orch90_filter ? "MONO, FILTERED" : "MONO, RAW"));
        log_core1("  setup        : stereo %s, orch90 filter %s\n", g_ui.stereo ? "on" : "off",
                  g_ui.orch90_filter ? "on" : "off");
        break;
    }
    }
}

/* The next choice for the cartridge row (slot < 0) or slot `slot`'s:
 * none, RS-DOS, the Speech/Sound Cartridge, the Orchestra-90, the RS-232
 * pak, a Multi-Pak or the SmartWatch, the card's images, and the running
 * image if the card no longer lists it. */
static int next_choice(int now, int slot, int dir) {
    static int list[7 + COCO_CART_LIST_MAX];
    unsigned n = 0, k = slot < 0 ? 0u : (unsigned)slot;
    list[n++] = MENU_CART_NONE;
    list[n++] = MENU_CART_RSDOS;
    list[n++] = MENU_CART_SSC;
    list[n++] = MENU_CART_ORCH90;
    list[n++] = MENU_CART_RS232;
    list[n++] = slot < 0 ? MENU_CART_MPI : MENU_CART_SMARTWATCH;
    for (unsigned i = 0; i < s.n_carts; i++) list[n++] = (int)i;
    int run = slot < 0 ? s.run_cart : s.run_slot[k];
    if (run >= (int)s.n_carts) list[n++] = run;
    unsigned at = 0;
    for (unsigned i = 0; i < n; i++)
        if (list[i] == now) at = i;
    return list[(at + n + (unsigned)(dir < 0 ? -1 : 1)) % n];
}

/* The Machine page's next shown row, up or down. */
static int next_row(int r, int dir) {
    do r = (r + M_COUNT + dir) % M_COUNT;
    while (!machine_row_shown(r));
    return r;
}

/* Where a slot's SmartWatch is chosen, a word on it (§12.7). */
static void smartwatch_note(unsigned k) {
    if (k != COCO_MPI_SLOTS - 1u) { say(" OS-9'S CLOCK_BB LOOKS IN SLOT 4", ""); return; }
    char t[24];
    int off = g_clock.offset_min, a = off < 0 ? -off : off;
    snprintf(t, sizeof t, "THE SHELL'S, UTC%c%02d:%02d", off < 0 ? '-' : '+', a / 60, a % 60);
    say(" TIME: %.24s", g_clock.source == RTC_SHELL    ? t
                        : g_clock.source == RTC_DS3231 ? "THE DS3231'S, AS UTC"
                                                       : "NONE, FROM 2000");
}

static void key_machine(uint8_t c) {
    int dir = c == PICOCALC_KEY_RIGHT ? 1 : -1;
    switch (c) {
    case PICOCALC_KEY_UP:   s.machine_sel = next_row(s.machine_sel, -1); break;
    case PICOCALC_KEY_DOWN: s.machine_sel = next_row(s.machine_sel, 1); break;
    case PICOCALC_KEY_LEFT:
    case PICOCALC_KEY_RIGHT:
        switch (s.machine_sel) {
        case M_BASIC:
            /* A 4 KB CoCo runs Color BASIC 1.1 alone (roms.h). */
            if (k_rams[s.st_ram] <= 4u) { say(" EXTENDED NEEDS 16K", ""); return; }
            s.st_ext = !s.st_ext;
            break;
        case M_RAM:
            s.st_ram = (s.st_ram + 4u + (unsigned)dir) % 4u;
            if (k_rams[s.st_ram] <= 4u) s.st_ext = false;
            break;
        case M_CART:
            s.st_cart = next_choice(s.st_cart, -1, dir);
            break;
        case M_SLOT1: case M_SLOT2: case M_SLOT3: case M_SLOT4: {
            unsigned k = (unsigned)(s.machine_sel - M_SLOT1);
            s.st_slot[k] = next_choice(s.st_slot[k], (int)k, dir);
            if (s.st_slot[k] == MENU_CART_SMARTWATCH) { smartwatch_note(k); return; }
            break;
        }
        case M_SWITCH:
            s.st_switch = (s.st_switch + COCO_MPI_SLOTS + (unsigned)dir) % COCO_MPI_SLOTS;
            break;
        case M_APPLY: return;
        }
        say(machine_staged() ? " APPLY RESTARTS: PROGRAM LOST" : "", "");
        break;
    case PICOCALC_KEY_ENTER:
        if (s.machine_sel == M_APPLY) {
            if (machine_staged()) apply_machine();
            else say(" NOTHING TO APPLY", "");
        }
        break;
    case PICOCALC_KEY_ESC:
        say(machine_staged() ? " NOT APPLIED" : "", "");
        s.page = P_MAIN;
        break;
    }
}

/* Presses only: releases and the MCU's held reports move nothing. Alt is
 * tracked so that Alt+M closes the menu as it opened it. */
static void keys(void) {
    uint8_t st, c;
    while (!s.done && (kbd_pop(&st, &c) || kbd_pop_uart(&st, &c))) {
        if (c == PICOCALC_KEY_ALT) { s.alt = st != KEY_EV_RELEASED; continue; }
        if (st != KEY_EV_PRESSED) continue;
        if (s.alt && (c == 'm' || c == 'M')) { s.done = true; break; }
        if (s.name.on) {
            key_name(c);
            draw();
            continue;
        }
        switch (s.page) {
        case P_SETUP:   key_setup(c); break;
        case P_MACHINE: key_machine(c); break;
        case P_TAPES:   key_tapes(c); break;
        case P_DISKS:   key_disks(c); break;
        case P_SNAPS:   key_snaps(c); break;
        case P_ABOUT:
        case P_HELP:
            if (c == PICOCALC_KEY_ESC || c == PICOCALC_KEY_ENTER) s.page = P_MAIN;
            break;
        default:        key_main(c); break;
        }
        /* A page a key opened goes back to the guest, not the main page. */
        if (s.direct && s.page == P_MAIN) s.done = true;
        if (!s.done) draw();
    }
}

void menu_run(coco_t *m, unsigned page, bool alt) {
    memset(&s, 0, sizeof s);
    s.m = m;
    s.alt = alt;

    s.card = sd_present() && storage_mount() == 0;
    if (!s.card) say(" NO CARD", "");
    /* A written track the disk controller has in hand goes back now:
     * whatever the menu does next, a state saved, a power-on, a disk
     * changed or the shell, it is on the card first (dskio.h). */
    if (s.card) dskio_flush(m);
    /* The card's layouts afresh: a file may have been added or edited
     * on a computer since (keymapio.h). A layout a file chose says so
     * (§11.3), then the tape's last word. */
    if (s.card) keymapio_scan();
    if (g_ui.layout && keymapio_chosen_by()[0]) say(" KEYS CHOSEN BY %.15s", keymapio_chosen_by());
    const char *t = tapeio_said();
    if (!s.status[0] && t[0]) say(" %.30s", t);
    if (!s.status[0] && settingsio_error()[0]) say(" %.30s", settingsio_error());
    if (!s.status[0] && keymapio_error()[0]) say(" %.30s", keymapio_error());

    s.direct = page != KM_PAGE_MAIN;
    char said[sizeof s.status];
    memcpy(said, s.status, sizeof said);
    switch (page) {
    case KM_PAGE_TAPE:     s.item = I_TAPES; open_item(); break;
    case KM_PAGE_DISC:     s.item = I_DISKS; open_item(); break;
    case KM_PAGE_SNAPSHOT: s.item = I_SNAPS; open_item(); break;
    case KM_PAGE_SETUP:    s.item = I_SETUP; open_item(); break;
    case KM_PAGE_MACHINE:  s.item = I_MACHINE; open_item(); break;
    case KM_PAGE_ABOUT:    s.item = I_ABOUT; open_item(); break;
    case KM_PAGE_HELP:     s.page = P_HELP; break;
    default: break;
    }
    if (!s.status[0]) memcpy(s.status, said, sizeof said);

    s.battery = -1;
    (void)read_battery();

    /* The lines describe the running machine, and are hidden while the
     * menu is open; the first present after it closes draws them. */
    display_perf("");
    display_status("");

    log_core1("  menu         : open at page %u%s\n", page, s.card ? "" : " (no card)");
    draw();

    uint32_t last_poll = time_us_32(), last_bat = last_poll;
    while (!s.done) {
        if (time_us_32() - last_poll >= POLL_US) {
            last_poll = time_us_32();
            g_c1.key_events += kbd_poll();
            g_c1.polls++;
            keys();
            if (!s.done && last_poll - last_bat >= BAT_POLL_US) {
                last_bat = last_poll;
                if (read_battery()) draw();
            }
        }
        log_pump();
        /* Never sleep_us on core 1 (hardware-notes.md §9.7). */
        busy_wait_us_32(500);
    }

    if (s.card) storage_unmount();
    display_invalidate();
    log_core1("  menu         : closed\n");
}

/* ---- pause ------------------------------------------------------------------ */

/* The menu's page for a key, or -1: Alt+M, Alt+H and the function keys
 * (§14), from the same table the guest's keys come from. */
static int menu_key(bool alt, uint8_t c) {
    for (size_t i = 0; i < keymap_picocalc_len; i++) {
        const keymap_t *e = &keymap_picocalc[i];
        if (!(e->flags & KM_MENU)) continue;
        bool layer = (e->flags & KM_ALT) != 0;
        if (layer && alt && (c == e->code || c == e->code + ('a' - 'A'))) return e->row;
        if (!layer && c == e->code) return e->row;
    }
    return -1;
}

int pause_run(bool alt_held, bool *alt_out) {
    char line[COCO_TEXT_COLS + 1];
    status_paused_format(line);
    display_status(line);

    uint8_t r[2] = { 0, 0 };
    bool read = sb_read(SB_REG_BKL, r) == SB_OK;
    uint8_t level = read ? r[1] : BKL_LOWEST;
    bool dimmed = read && level != BKL_LOWEST && sb_write(SB_REG_BKL, BKL_LOWEST, NULL) == SB_OK;
    log_core1("  pause        : paused, backlight %s\n",
              !read ? "unread, left" : dimmed ? "dimmed" : "already lowest");

    bool alt = alt_held, done = false;
    int page = -1;
    uint32_t last_poll = time_us_32();
    while (!done) {
        if (time_us_32() - last_poll >= POLL_US) {
            last_poll = time_us_32();
            g_c1.key_events += kbd_poll();
            g_c1.polls++;
            uint8_t st, c;
            while (!done && (kbd_pop(&st, &c) || kbd_pop_uart(&st, &c))) {
                if (c == PICOCALC_KEY_ALT) { alt = st != KEY_EV_RELEASED; continue; }
                if (st != KEY_EV_PRESSED) continue;
                if (c == PICOCALC_KEY_CTRL || c == PICOCALC_KEY_SHIFT_L ||
                    c == PICOCALC_KEY_SHIFT_R) continue;
                if (alt && (c == 'P' || c == 'p')) continue;
                page = menu_key(alt, c);
                done = true;
            }
        }
        log_pump();
        busy_wait_us_32(500);
    }

    if (dimmed) (void)sb_write(SB_REG_BKL, level, NULL);
    display_status("");
    log_core1("  pause        : resumed%s\n", page >= 0 ? " into the menu" : "");
    *alt_out = alt;
    return page;
}
