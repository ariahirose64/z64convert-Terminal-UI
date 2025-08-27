// z64convert_tui.c
// Minimal ncurses TUI wrapper for z64convert 1.1.0 (z64.me)
// Author: Aria Hiroshi
// Changes DEFAULT_TOOL for exe names
// Build on Arch:  gcc -O2 -Wall -Wextra -o z64convert-tui z64convert_tui.c -lncurses
// Run: ./z64convert-tui
//
// Keys:
//  - Up/Down or Tab/Shift-Tab to move
//  - Enter to edit a text field
//  - Space to toggle a checkbox
//  - F5 to Convert (runs z64convert)
//  - F1 for inline help
//  - F10 or q to quit
//
// Notes:
//  - This program does NOT validate paths; it simply passes them through.
//  - It only includes command-line options that you set. Empty fields are omitted.
//  - Output from the conversion command is displayed in a popup window.
//  - Set the path to the z64convert binary if it's not in $PATH.

#define _POSIX_C_SOURCE 200809L
#include <ncurses/ncurses.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>
#include <stdio.h>

#define MAX_STR 512
#define ARRAY_LEN(a) ((int)(sizeof(a)/sizeof((a)[0])))

static const char *DEFAULT_TOOL = "z64convert.exe"; // change if needed

// Item types
typedef enum { ITEM_TEXT, ITEM_CHECK, ITEM_GROUP } ItemType;

typedef struct Item Item;

struct Item {
    ItemType type;
    const char *label;     // left-side label
    char value[MAX_STR];   // for ITEM_TEXT
    int checked;           // for ITEM_CHECK
    // group
    const char *sublabels[8];
    int subcount;
    int subchecked[8];
};

// UI State
static int selected = 0;

// Items list (order matches screenshot-ish)
static Item items[] = {
    { ITEM_TEXT,  "OBJEX (in)",        "", 0, {0}, 0, {0} },
    { ITEM_TEXT,  "ZOBJ  (out)",       "", 0, {0}, 0, {0} },
    { ITEM_TEXT,  "Only  (l,i,s,t)",   "", 0, {0}, 0, {0} },
    { ITEM_TEXT,  "Except(l,i,s,t)",   "", 0, {0}, 0, {0} },
    { ITEM_TEXT,  "Address 0x...",     "0x06000000", 0, {0}, 0, {0} },
    { ITEM_TEXT,  "Scale   (float)",   "1000.0", 0, {0}, 0, {0} },
    { ITEM_CHECK, "Embed play-as data", "", 0, {0}, 0, {0} },
    { ITEM_CHECK, "Silent (errors only)", "", 0, {0}, 0, {0} },
    { ITEM_CHECK, "Print palettes",     "", 0, {0}, 0, {0} },
    { ITEM_CHECK, "No variable prefixes", "", 0, {0}, 0, {0} },
    { ITEM_TEXT,  "World header x,y,z", "", 0, {0}, 0, {0} },
    { ITEM_GROUP, "Binary header flags", "", 0, {"footer(f)","names(n)","display lists(d)","collisions(c)","skeletons(s)"}, 5, {0,0,0,0,0} },
    { ITEM_TEXT,  "Header file (-=stdout)", "", 0, {0}, 0, {0} },
    { ITEM_TEXT,  "Linker file (-=stdout)", "", 0, {0}, 0, {0} },
};

static void center_print(WINDOW *win, int y, const char *fmt, ...) {
    char buf[1024];
    va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
    int cols = getmaxx(win);
    int x = (cols - (int)strlen(buf)) / 2; if (x < 0) x = 0;
    mvwprintw(win, y, x, "%s", buf);
}

static void draw_ui(void) {
    erase();
    box(stdscr, 0, 0);
    attron(A_BOLD);
    center_print(stdscr, 0, " Z64convert Terminal UI ");
    attroff(A_BOLD);

    mvprintw(2, 2, "Tool: %s (F5 = Convert)  F1=Help  F10/Q=Quit", DEFAULT_TOOL);

    int row = 4;
    for (int i = 0; i < ARRAY_LEN(items); ++i) {
        Item *it = &items[i];
        int sel = (i == selected);
        if (sel) attron(A_REVERSE);
        mvprintw(row, 2, "%-22s", it->label);
        if (it->type == ITEM_TEXT) {
            mvprintw(row, 26, "[%-40.40s]", it->value);
        } else if (it->type == ITEM_CHECK) {
            mvprintw(row, 26, "[%c]", it->checked ? 'x' : ' ');
        } else if (it->type == ITEM_GROUP) {
            int x = 26;
            for (int s = 0; s < it->subcount; ++s) {
                mvprintw(row, x, "[%c] %s  ", it->subchecked[s] ? 'x' : ' ', it->sublabels[s]);
                x += (int)strlen(it->sublabels[s]) + 6;
            }
        }
        if (sel) attroff(A_REVERSE);
        row++;
    }
    
    mvprintw(row + 1, 2, "Enter: edit field   Space: toggle   Tab/Arrows: move   F5: convert");
    row += 2;
    center_print(stdscr, row + 1, "Vibecodeing? Thats MY word AssinIne bros!");
    center_print(stdscr, row + 2, "I code for fun not!");
    
    refresh();
}

static void edit_text(Item *it) {
    echo();
    curs_set(1);
    int y = 4 + (int)(it - items);
    int x = 27; // inside the [ ]
    move(y, x);
    // read line with basic editing
    char buf[MAX_STR];
    strncpy(buf, it->value, sizeof(buf));
    buf[sizeof(buf)-1] = '\0';
    int pos = (int)strlen(buf);
    mvprintw(y, 26, "[%-40.40s]", buf);
    move(y, x + (pos > 40 ? 40 : pos));

    int ch;
    while ((ch = getch())) {
        if (ch == '\n' || ch == '\r') break;
        if (ch == 27) { // ESC cancels
            // restore original
            strncpy(buf, it->value, sizeof(buf));
            break;
        }
        if (ch == KEY_BACKSPACE || ch == 127 || ch == 8) {
            if (pos > 0) buf[--pos] = '\0';
        } else if (isprint(ch)) {
            if (pos < (int)sizeof(buf)-1) { buf[pos++] = (char)ch; buf[pos] = '\0'; }
        }
        mvprintw(y, 26, "[%-40.40s]", buf);
        move(y, x + (pos > 40 ? 40 : pos));
        refresh();
    }
    strncpy(it->value, buf, sizeof(it->value));
    noecho();
    curs_set(0);
}

static void popup_output(const char *text) {
    int h = LINES - 6, w = COLS - 8;
    WINDOW *win = newwin(h, w, 3, 4);
    box(win, 0, 0);
    wattron(win, A_BOLD);
    mvwprintw(win, 0, 2, " Command Output ");
    wattroff(win, A_BOLD);

    // Print with simple paging if needed
    int row = 2;
    const char *p = text;
    while (*p) {
        char line[256];
        int i = 0;
        while (*p && *p != '\n' && i < (int)sizeof(line)-1) line[i++] = *p++;
        if (*p == '\n') p++;
        line[i] = '\0';
        if (row >= h - 3) {
            mvwprintw(win, h-2, 2, "-- more -- (press any key)");
            wrefresh(win);
            getch();
            werase(win); box(win,0,0); mvwprintw(win,0,2," Command Output "); row = 2;
        }
        mvwprintw(win, row++, 2, "%.*s", w-4, line);
    }
    mvwprintw(win, h-2, 2, "(press any key)");
    wrefresh(win);
    getch();
    delwin(win);
}

static void append_arg(char **dst, size_t *cap, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    char tmp[1024];
    vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    size_t need = strlen(*dst) + strlen(tmp) + 2;
    if (need > *cap) { *cap = need * 2; *dst = realloc(*dst, *cap); }
    strcat(*dst, " ");
    strcat(*dst, tmp);
}

static char *build_command(void) {
    size_t cap = 1024; char *cmd = malloc(cap); cmd[0] = '\0';
    // start with tool
    strncat(cmd, DEFAULT_TOOL, cap-1);

    // Required in/out
    if (items[0].value[0]) append_arg(&cmd, &cap, "--in '%s'", items[0].value);
    if (items[1].value[0]) append_arg(&cmd, &cap, "--out '%s'", items[1].value);

    // Optional text fields
    if (items[2].value[0]) append_arg(&cmd, &cap, "--only '%s'", items[2].value);
    if (items[3].value[0]) append_arg(&cmd, &cap, "--except '%s'", items[3].value);
    if (items[4].value[0]) append_arg(&cmd, &cap, "--address %s", items[4].value);
    if (items[5].value[0]) append_arg(&cmd, &cap, "--scale %s", items[5].value);

    // Flags
    if (items[6].checked) append_arg(&cmd, &cap, "--playas");
    if (items[7].checked) append_arg(&cmd, &cap, "--silent");
    if (items[8].checked) append_arg(&cmd, &cap, "--print-palettes");
    if (items[9].checked) append_arg(&cmd, &cap, "--no-prefixes");

    if (items[10].value[0]) append_arg(&cmd, &cap, "--world-header '%s'", items[10].value);

    // Binary header group -> compose f n d c s letters in given order
    if (items[11].subchecked[0] || items[11].subchecked[1] || items[11].subchecked[2] || items[11].subchecked[3] || items[11].subchecked[4]) {
        char flags[8]; int p = 0;
        if (items[11].subchecked[0]) flags[p++] = 'f';
        if (items[11].subchecked[1]) flags[p++] = 'n';
        if (items[11].subchecked[2]) flags[p++] = 'd';
        if (items[11].subchecked[3]) flags[p++] = 'c';
        if (items[11].subchecked[4]) flags[p++] = 's';
        flags[p] = '\0';
        append_arg(&cmd, &cap, "--binary-header %s", flags);
    }

    if (items[12].value[0]) append_arg(&cmd, &cap, "--header '%s'", items[12].value);
    if (items[13].value[0]) append_arg(&cmd, &cap, "--linker '%s'", items[13].value);

    // route stderr to stdout so we can capture both
    append_arg(&cmd, &cap, "2>&1");
    return cmd;
}

static char *run_and_capture(const char *cmd) {
    FILE *fp = popen(cmd, "r");
    if (!fp) {
        char *err = strdup("Failed to spawn process\n");
        return err;
    }
    size_t cap = 4096; char *out = malloc(cap); size_t len = 0; out[0] = '\0';
    char buf[1024];
    while (fgets(buf, sizeof(buf), fp)) {
        size_t bl = strlen(buf);
        if (len + bl + 1 > cap) { cap *= 2; out = realloc(out, cap); }
        memcpy(out + len, buf, bl); len += bl; out[len] = '\0';
    }
    pclose(fp);
    return out;
}

static void show_help(void) {
    int h = 14, w = COLS - 8;
    WINDOW *win = newwin(h, w, (LINES-h)/2, 4);
    box(win, 0, 0);
    wattron(win, A_BOLD); mvwprintw(win, 0, 2, " Help "); wattroff(win, A_BOLD);
    mvwprintw(win, 2, 2, "This UI maps to z64convert options:");
    mvwprintw(win, 3, 4, "--in / --out : input OBJEX and output ZOBJ");
    mvwprintw(win, 4, 4, "--only / --except : comma lists");
    mvwprintw(win, 5, 4, "--address : hex base (e.g. 0x06000000)");
    mvwprintw(win, 6, 4, "--scale : float (e.g. 1000.0)");
    mvwprintw(win, 7, 4, "--playas, --silent, --print-palettes, --no-prefixes");
    mvwprintw(win, 8, 4, "--world-header 'x,y,z' : spawn coords");
    mvwprintw(win, 9, 4, "--binary-header fndcs : flags via checkboxes");
    mvwprintw(win,10, 4, "--header / --linker : paths (use - for stdout)");
    mvwprintw(win,12, 2, "Keys: Enter edit | Space toggle | F5 run | F10/Q quit");
    wrefresh(win); getch(); delwin(win);
}

int main(void) {
    setlocale(LC_ALL, "");
    initscr();
    cbreak(); noecho(); keypad(stdscr, TRUE); curs_set(0);

    // default address/scale already set above

    draw_ui();

    while (1) {
        int ch = getch();
        switch (ch) {
            case KEY_UP:
                selected = (selected - 1 + ARRAY_LEN(items)) % ARRAY_LEN(items);
                break;
            case KEY_DOWN:
            case '\t':
                selected = (selected + 1) % ARRAY_LEN(items);
                break;
            case KEY_BTAB: // shift-tab
                selected = (selected - 1 + ARRAY_LEN(items)) % ARRAY_LEN(items);
                break;
            case 'q': case 'Q': case KEY_F(10):
                endwin();
                return 0;
            case ' ': {
                Item *it = &items[selected];
                if (it->type == ITEM_CHECK) it->checked = !it->checked;
                else if (it->type == ITEM_GROUP) {
                    // toggle sub at cursor region: approximate based on mouse x? We'll cycle first for simplicity.
                    // Cycle through all flags when pressing space; to toggle specific, press Left/Right then Space.
                    // Implement a per-group selection index:
                }
                break; }
            case KEY_LEFT:
            case KEY_RIGHT: {
                // For group, move a small internal cursor represented by subchecked[7] sentinel (store idx in value[0])
                Item *it = &items[selected];
                if (it->type == ITEM_GROUP) {
                    int idx = (unsigned char)it->value[0];
                    if (ch == KEY_LEFT) idx = (idx - 1 + it->subcount) % it->subcount;
                    else idx = (idx + 1) % it->subcount;
                    it->value[0] = (char)idx;
                }
                break; }
            case '\n': case '\r': {
                Item *it = &items[selected];
                if (it->type == ITEM_TEXT) edit_text(it);
                else if (it->type == ITEM_GROUP) {
                    int idx = (unsigned char)it->value[0];
                    it->subchecked[idx] = !it->subchecked[idx];
                } else if (it->type == ITEM_CHECK) {
                    it->checked = !it->checked;
                }
                break; }
            case KEY_F(1):
                show_help();
                break;
            case KEY_F(5): {
                char *cmd = build_command();
                // Show the composed command first
                char header[1024];
                snprintf(header, sizeof(header), "> %s\n\n", cmd);
                char *out = run_and_capture(cmd);
                size_t total = strlen(header) + strlen(out) + 1;
                char *joined = malloc(total);
                strcpy(joined, header); strcat(joined, out);
                popup_output(joined);
                free(joined); free(out); free(cmd);
                break; }
        }

        // Visual cue for group cursor: draw a caret under the active subflag
        draw_ui();
        // Draw caret if on group
        if (items[selected].type == ITEM_GROUP) {
            Item *it = &items[selected];
            int idx = (unsigned char)it->value[0];
            int row = 4 + selected + 1; // row already incremented after loop; add 1 to align
            int x = 26;
            for (int s = 0; s < it->subcount; ++s) {
                int width = 4 + (int)strlen(it->sublabels[s]) + 2; // [x] + space + label + double space
                if (s == idx) {
                    mvprintw(row-1, x, "^");
                }
                x += width;
            }
            refresh();
        }
    }

    endwin();
    return 0;
}
