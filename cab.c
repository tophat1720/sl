/*
 * Interactive cab and special runs for sl.
 * Original locomotive art: Copyright 1993,1998,2014 Toyoda Masashi
 * (mtoyoda@acm.org). See LICENSE. The classic run stays in sl.c.
 */
#include <curses.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "cab.h"
#include "sl.h"

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
enum { FULL, LITTLE, POCKET };
enum { JUMP = 32, CRASH = 45, DOUBLE_TAKE = 37 };
enum { PAPER, STEEL, GOLD, TEAL, RED, GREEN, VIOLET, ICE, PINE, HILL };
static const int paint[][3] = {
    { ICE, GOLD, TEAL }, { RED, GOLD, GREEN }, { TEAL, PAPER, ICE },
    { VIOLET, TEAL, GOLD }, { GREEN, GOLD, RED }, { PAPER, PAPER, PAPER }
};
static const int gears[] = { 1, 2, 3, 4, 6, 8, 12 };
static const char *const signs[] = {
    "l", "ll", "lll", "llll", "lllll", "STILL TYPING?", "LET GO", "OF THE L", "LAST ONE."
};
static const char *const wrecks[] = {
    "Segmentation freight", "Train of thought lost", "Core dumped. Coal too.",
    "Permission derailed", "No such file or railway"
};

struct ride {
    struct options opt;
    int size, preferred, gear, direction, paint, paused, help;
    int x, part, distance, scroll, tick;
    int jump, crash, crashes, whistle, brakes, pending;
};
static struct ride r;
static volatile sig_atomic_t stopped;
static int colors;

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static int wrap(int v, int span)
{
    return (v % span + span) % span;
}

static void stop(int sig)
{
    stopped = sig;
}

static void palette(void)
{
    static const short rich[] = { 255, 103, 221, 44, 203, 119, 177, 117, 36, 60 };
    static const short basic[] = {
        COLOR_WHITE, COLOR_BLUE, COLOR_YELLOW, COLOR_CYAN, COLOR_RED,
        COLOR_GREEN, COLOR_MAGENTA, COLOR_CYAN, COLOR_GREEN, COLOR_BLUE
    };
    if (getenv("NO_COLOR") || !has_colors() || start_color() == ERR ||
        COLORS < 8 || COLOR_PAIRS <= COUNT(basic)) return;
    int bg = use_default_colors() == OK ? -1 : COLOR_BLACK;
    for (int i = 0; i < COUNT(basic); i++)
        init_pair(i + 1, COLORS >= 256 ? rich[i] : basic[i], bg);
    colors = 1;
}

static void put(int y, int x, const char *s, int ink)
{
    if (y < 0 || y >= LINES || x >= COLS) return;
    while (x < 0 && *s) { ++s; ++x; }
    if (!*s) return;
    int attr = colors ? COLOR_PAIR(ink + 1) : A_NORMAL;
    if (ink == GOLD || ink == RED || ink == GREEN) attr |= A_BOLD;
    if (!colors && (ink == HILL || ink == STEEL)) attr |= A_DIM;
    attrset(attr);
    mvaddnstr(y, x, s, COLS - x);
}

static void center(int y, const char *s, int ink)
{
    put(y, (COLS - (int)strlen(s)) / 2, s, ink);
}

static int rail(void)
{
    return LINES - (LINES >= 18 ? 5 : 3);
}

static int height(void)
{
    if (r.size == POCKET) return 4;
    if (r.size == LITTLE) return 6;
    return r.opt.c51 ? C51HEIGHT : D51HEIGHT;
}

static int engine(void)
{
    if (r.size == POCKET) return 13;
    if (r.size == LITTLE) return 21;
    return r.opt.c51 ? 55 : 53;
}

static int tender_width(void)
{
    if (r.size == FULL) return COLS < 87 ? 20 : 30;
    if (r.size == LITTLE && COLS >= 42) return 21;
    return 13;
}

static int length(void)
{
    /* One screen of clearance and a half-second beat before the straggler. */
    int extra = 21 * COUNT(signs) + COLS + 24 + 11;
    return engine() + tender_width() + (r.opt.extra_long ? extra : 0);
}

static int home(void)
{
    return (COLS - (r.opt.extra_long ? engine() : length())) / 2;
}

static int lift(void)
{
    int room = clamp(rail() - height() - (r.opt.winter ? 4 : 2), 1, 9);
    if (r.jump)
        return (room * 4 * r.jump * (JUMP - r.jump) + JUMP * JUMP / 2) / (JUMP * JUMP);
    return r.opt.fly ? room / 2 + ((r.tick / 12) & 1) : 0;
}

static void pine(int y, int x, int tall)
{
    for (int i = 0; i < tall; i++) {
        char row[14];
        snprintf(row, sizeof row, "/%.*s\\", 2*i, "__________");
        put(y - tall + i, x - i, row, r.opt.winter && i == 0 ? PAPER : PINE);
    }
    put(y, x, "||", STEEL);
}

/* Stable positions even when the terminal width divides a sprite spacing. */
static unsigned scatter(unsigned seed)
{
    seed = (seed ^ (seed >> 16)) * 0x7feb352du;
    seed = (seed ^ (seed >> 15)) * 0x846ca68bu;
    return seed ^ (seed >> 16);
}

static void landscape(void)
{
    int ground = rail();
    /* The camera travels with the locomotive when it reaches the margin. */
    int near = r.scroll, far = near / 3;
    const char *ridge[] = {
        "           /\\                       /\\     ",
        "    /\\  /\\/  \\         /\\          /  \\ /\\ ",
        "___/  \\/      \\__/\\___/  \\_/\\_____/    V  \\"
    };
    int span = (int)strlen(ridge[0]);
    for (int x = wrap(far, span) - span; x < COLS; x += span)
        for (int i = 0; i < 3; i++)
            put(ground - 6 + i, x, ridge[i], HILL);
    for (int x = wrap(near, 79) - 79; x < COLS; x += 79) {
        pine(ground - 1, x + 5, 3);
        pine(ground - 1, x + 12, 5);
        pine(ground - 1, x + 23, 2);
        pine(ground - 1, x + 57, 4);
        pine(ground - 1, x + 63, 2);
    }
    if (LINES >= 18 && COLS >= 55) {
        int x = COLS - 15;
        put(2, x, "  _..", GOLD);
        put(3, x, " (   ", GOLD);
        put(4, x, "  '._", GOLD);
    }
    int sky = clamp(ground - 6, 1, LINES);
    for (int i = 0; i < COLS / 4; ++i) {
        unsigned point = scatter(i + 1);
        int x = wrap((int)(point & 65535) + far / 2, COLS);
        int y = 1 + wrap(point >> 16, sky);
        if (x < COLS - 17 || y > 4)
            put(y, x, (r.tick / 14 + i) % 9 ? "." : "+", STEEL);
    }
    if (r.opt.winter) {
        for (int i = 0; i < COLS * 2/3; ++i) {
            int f = r.tick / (2 + i % 3);
            unsigned point = scatter(i + 7919);
            int x = wrap((int)(point & 65535) + far + f / 3, COLS);
            int y = 1 + wrap((int)(point >> 16) + f, ground - 1);
            put(y, x, i % 4 ? "." : "*", i % 3 ? PAPER : ICE);
        }
    }
    for (int x = wrap(near, 6) - 6; x < COLS; x += 6) {
        put(ground, x, "======", STEEL);
        if (LINES >= 18) put(ground + 1, x, "  []  ", HILL);
    }
}

/* The six original connecting-rod positions are driven by distance, not time. */
static void locomotive(int y, int x, int body, int trim, int rim)
{
    static const char *const d51[] = {
        D51STR1, D51STR2, D51STR3, D51STR4, D51STR5, D51STR6, D51STR7
    };
    static const char *const c51[] = {
        C51STR1, C51STR2, C51STR3, C51STR4, C51STR5, C51STR6, C51STR7
    };
    static const char *const dw[][3] = {
        {D51WHL11, D51WHL12, D51WHL13}, {D51WHL21, D51WHL22, D51WHL23},
        {D51WHL31, D51WHL32, D51WHL33}, {D51WHL41, D51WHL42, D51WHL43},
        {D51WHL51, D51WHL52, D51WHL53}, {D51WHL61, D51WHL62, D51WHL63}
    };
    static const char *const cw[][4] = {
        {C51WH11, C51WH12, C51WH13, C51WH14}, {C51WH21, C51WH22, C51WH23, C51WH24},
        {C51WH31, C51WH32, C51WH33, C51WH34}, {C51WH41, C51WH42, C51WH43, C51WH44},
        {C51WH51, C51WH52, C51WH53, C51WH54}, {C51WH61, C51WH62, C51WH63, C51WH64}
    };
    static const char *const little[] = { LOGO1, LOGO2, LOGO3, LOGO4 };
    static const char *const lw[][2] = {
        {LWHL11,LWHL12}, {LWHL21,LWHL22}, {LWHL31,LWHL32},
        {LWHL41,LWHL42}, {LWHL51,LWHL52}, {LWHL61,LWHL62}
    };
    int p = wrap(r.distance, 6);
    if (r.size == FULL) {
        for (int i = 0; i < 7; ++i)
            put(y+i, x, r.opt.c51 ? c51[i] : d51[i], i == 1 || i == 6 ? trim : body);
        for (int i = 0; i < height() - 7; ++i)
            put(y+7+i, x, r.opt.c51 ? cw[p][i] : dw[p][i], rim);
        put(y+1+r.opt.c51, x+3+r.opt.c51, "O", GOLD);
        if (r.opt.winter) {
            for (int i = 0; i < 10; ++i)
                put(y+4+r.opt.c51, x+12+i*3, (i + r.tick/6) % 2 ? "o" : "*",
                    (int[]){RED,GREEN,GOLD}[i%3]);
            put(y+3+r.opt.c51, x+4, "(@)", GREEN);
            put(y+4+r.opt.c51, x+4, ">o<", RED);
        }
    } else if (r.size == LITTLE) {
        int phase = wrap(r.distance, 18) / 3;
        for (int i = 0; i < 4; ++i) put(y+i, x, little[i], i == 3 ? trim : body);
        for (int i = 0; i < 2; ++i) put(y+4+i, x, lw[phase][i], rim);
    } else {
        put(y,   x, "   _    ___ ", body);
        put(y+1, x, " _| |___|o| ", body);
        put(y+2, x, "/=======|_|-", trim);
        put(y+3, x, p < 3 ? "  O====O    " : "  o====o    ", rim);
    }
    if (r.opt.accident) {
        int cab = x + engine() - (r.size == FULL ? 10 : r.size == LITTLE ? 7 : 5);
        int head = y + (r.size == FULL ? 3+r.opt.c51 : 1);
        put(head, cab, r.tick % 18 < 9 ? "\\O/" : "(O)", GOLD);
        if (r.tick % 18 < 9) put(head-2, cab, "Help!", RED);
    }
}

static void tender(int y, int x, int body, int trim, int rim)
{
    static const char *const big[] = {
        COAL01, COAL02, COAL03, COAL04, COAL05,
        COAL06, COAL07, COAL08, COAL09, COAL10
    };
    static const char *const small[] = {
        LCOAL1, LCOAL2, LCOAL3, LCOAL4, LCOAL5, LCOAL6
    };
    static const char *const compact[] = {
        "   _____________", "  _|            \\__ ",
        " =|                |", " -|                |",
        "__|________________|", "|__________________|",
        "  |_D_D_|  |_D_D_|  ", "   \\_/      \\_/    "
    };
    int width = tender_width();
    y += height() - (r.size == FULL ? 10 : width == 21 ? 6 : 4);
    if (width == 30) {
        for (int i = 0; i < 10; i++) put(y+i, x, big[i], i < 7 ? body : rim);
        put(y+4, x+5, r.opt.winter ? " NORTH POLE EXPRESS" : "  NEW HOPE RAILROAD", trim);
        put(y+5, x+5, r.opt.winter ? "   *  NEW HOPE  *" : "     - S L -", body);
    } else if (width == 20) {
        for (int i = 0; i < 8; i++) put(y+2+i, x, compact[i], i < 5 ? body : rim);
        put(y+4, x+4, r.opt.winter ? " NORTH POLE" : "  NEW HOPE", trim);
        put(y+5, x+4, r.opt.winter ? "   EXPRESS" : "  RAILROAD", body);
    } else if (width == 21) {
        for (int i = 0; i < 6; i++) put(y+i, x, small[i], i < 4 ? body : rim);
        put(y+3, x+2, r.opt.winter ? "   NORTH POLE" : "    NEW HOPE", trim);
    } else {
        put(y+1, x, " __________", body);
        put(y+2, x, "| NEW HOPE |", trim);
        put(y+3, x, "  o     o", rim);
    }
    if (r.opt.winter) {
        int top = y + (width == 13 ? 1 : 2);
        int tree = x + (width == 30 ? 17 : width == 20 ? 13 : 7);
        pine(top - 1, tree, 3);
        put(top - 5, tree, "*", GOLD);
        put(top - 3, tree, r.tick % 12 < 6 ? "o" : "*", RED);
        if (r.size == FULL) {
            put(top-2, x+4, " >o<", RED);
            put(top-1, x+4, "[=|=]", GOLD);
        }
    }
}

static void coaches(int y, int x, int body, int trim, int rim)
{
    static const char *const car[] = { LCAR1, LCAR2, LCAR3, LCAR4, LCAR5, LCAR6 };
    for (int n = 0; n < COUNT(signs); ++n, x += 21) {
        if (x >= COLS || x < -21) continue;
        for (int i = 0; i < 6; i++)
            put(y+i, x, car[i], i == 5 ? rim : n % 2 ? body : trim);
        put(y+3, x+1, "                  ", body);
        put(y+3, x+10-(int)strlen(signs[n])/2, signs[n], GOLD);
        if (r.opt.winter)
            for (int j = 0; j < 6; j++)
                put(y, x+1+j*3, (j + r.tick/7)%2 ? "*" : "o", j%2 ? GREEN : RED);
    }
    x += COLS + 24;
    put(y+1, x, r.tick%12 < 6 ? "  \\o/  " : "   o   ", GOLD);
    put(y+2, x, r.tick%12 < 6 ? "   |  ___ " : "  /|\\ ___ ", body);
    put(y+3, x, "  / \\ |l| ", trim);
    put(y+4, x, " [=======]", body);
    put(y+5, x, "  O     O ", rim);
}

static void steam(int y, int x)
{
    static const char *const cloud[] = { "(@)", "( @ )", "(   )", "( )", "o", "." };
    for (int i = 0; i < COUNT(cloud); i++) {
        int age = i*5 + r.tick%5;
        int drift = age * (r.direction < 0 ? 1 : -1) * (r.gear+2) / 10;
        int row = y-1-i-(r.tick%5 > 2);
        if (row > 0) put(row, x+drift, cloud[i], i < 2 ? PAPER : STEEL);
    }
}

/* The impact, ballistic debris and a short recovery all stay in the terminal. */
static void crash(int y, int x)
{
    int t = CRASH - r.crash;
    int hit = clamp(x + engine()/2, 5, COLS-6);
    if (t < 10) {
        put(y-3, hit-9, "   \\  |  /   ", GOLD);
        put(y-2, hit-9, "-- KRAK! --", RED);
        put(y-1, hit-9, "   /  |  \\   ", GOLD);
    }
    for (int i = 0; i < 36; ++i) {
        int v = 5 + (i*13)%9;
        int dx = ((i*7)%17-8)*t/6;
        int dy = v*t/8 - t*t/23;
        if (dy >= 0)
            put(y-1-dy, hit+dx, (const char *[]){"O","_","*","~","|","/","o","@"}[i%8],
                i%2 ? RED : GOLD);
    }
    if (t >= 9) {
        put(y-2, hit-11, "  ___   /\\__  _  __ ", STEEL);
        put(y-1, hit-11, "_/o_\\_O=\\__/_/X\\/o\\_", ICE);
        put(y-1, hit+10+(t-9)/2, t%4 < 2 ? "(o)" : "(O)", GOLD);
        center(y > 8 ? y-8 : 1, wrecks[(r.crashes-1) % COUNT(wrecks)], GOLD);
    }
}

static void help_screen(void)
{
    const char *const keys[] = {
        "ENGINEER'S HANDBOOK",
        "Space / j    Jump",
        "r            Reverse",
        "Left/Right   Direction",
        "Up/Down +/-  Speed",
        "x            Crash",
        "s            Change size",
        "c            Repaint",
        "n            Toggle snow",
        "w            Whistle",
        "b            Wrong way!",
        "p            Pause",
        "? / h        Close help",
        "q            Quit"
    };
    if (LINES < COUNT(keys) + 2 || COLS < 32) {
        center(LINES/2-2, "j jump  x crash  r turn", GOLD);
        center(LINES/2-1, "c paint  s size  n snow", ICE);
        center(LINES/2, "+/- speed  w toot b gag", PAPER);
        center(LINES/2+1, "p pause  ? close  q quit", PAPER);
        return;
    }
    int y = (LINES - COUNT(keys)) / 2;
    int x = COLS / 2 - 14;
    for (int i = 0; i < COUNT(keys); i++)
        put(y+i, x, keys[i], !i ? GOLD : i%2 ? ICE : PAPER);
}

static void hud(void)
{
    char line[100];
    const char *scene = r.opt.extra_long ? "LONG LONG LOCOMOTIVE" :
        r.opt.winter ? "NORTH POLE EXPRESS" : "NEW HOPE";
    const char *status = r.paused ? "PAUSED" : r.crash ? "DERAILED" :
        r.brakes ? "BRAKING" : r.jump ? "AIRBORNE" :
        r.direction < 0 ? "<< FWD" : "REV >>";
    snprintf(line, sizeof line, " %s  /  %s  %d ", scene, status, r.gear+1);
    put(0, 0, COLS >= (int)strlen(line)+16 ? line : status, GOLD);
    put(0, COLS - 15, "? help   q quit", ICE);
    const char *keys = COLS >= 77 ?
        "SPACE jump   r reverse   x crash   s size   c paint   n snow   +/- speed" :
        COLS >= 46 ? "SPACE jump  r turn  x crash  s size  c paint" :
        COLS >= 29 ? "SPACE jump  r turn  x crash" : "j jump  r turn";
    center(LINES-1, keys, PAPER);
    if (LINES >= 18 && COLS >= 34)
        center(LINES-2, "w whistle   b wrong way   p pause", TEAL);
}

static void draw(void)
{
    erase();
    if (LINES < 9 || COLS < 24) {
        center(LINES/2-1, "Enlarge window", PAPER);
        center(LINES/2, "q quit", GOLD);
    } else if (r.help) {
        help_screen();
    } else {
        int floor = rail() - lift(), y = floor - height();
        int x = r.x;
        const int *p = paint[r.paint];
        landscape();
        if (r.crash) {
            crash(rail(), x);
        } else {
            locomotive(y, x, p[0], p[1], p[2]);
            tender(y, x+engine(), p[0], p[1], p[2]);
            if (r.opt.extra_long)
                coaches(floor-6, x+engine()+tender_width(), p[0], p[1], p[2]);
            steam(y, x+(r.size == FULL ? 7 : 3));
            if (r.whistle || r.brakes) {
                const char *msg = r.brakes ?
                    (r.brakes > 22 ? " !! " : " Wait... ls?! ") :
                    (r.whistle > 13 ? " TOOT! " : " TOOOOT! ");
                int left = clamp(x+engine()-12, 0, COLS-(int)strlen(msg));
                put(clamp(y-2, 1, rail()-2), left, msg, GOLD);
            }
        }
        hud();
    }
    attrset(A_NORMAL);
    refresh();
}

static int fit(void)
{
    if (COLS < 34 || LINES < 12) return POCKET;
    if (COLS < 75 || LINES < 19) return LITTLE;
    return FULL;
}

static int following(void)
{
    return r.opt.interactive && !r.opt.extra_long;
}

/* When changing trains keep the middle of the engine in roughly the same place. */
static void resize_train(int size)
{
    int old = engine();
    int mid = r.x + old/2;
    r.preferred = size;
    r.size = size < fit() ? fit() : size;
    if (following()) {
        r.x = clamp(mid - engine()/2, 0, COLS > length() ? COLS-length() : 0);
    } else if (r.x + old < 0) {
        /* The engine has passed. Keep the remaining coaches on screen. */
        r.x += old - engine();
    } else {
        r.x = clamp(mid - engine()/2, -engine()/2, COLS - engine()/2);
    }
}

static int key(int k)
{
    if (k == 'q' || k == 'Q' || k == 3) return 0;
    if (k == KEY_RESIZE) {
        resize_train(r.preferred);
        return 1;
    }
    if (k == '?' || k == 'h') r.help = !r.help;
    if (r.help) return 1;
    switch (k) {
    case 'i':
        if (!r.opt.extra_long) r.opt.interactive = 1;
        break;
    case 'p': r.paused = !r.paused; break;
    case 'r': case KEY_LEFT: case KEY_RIGHT:
        r.direction = k == 'r' ? -r.direction : (k == KEY_LEFT ? -1 : 1);
        r.brakes = r.pending = 0;
        break;
    case '+': case '=': case KEY_UP:    r.gear = clamp(r.gear+1, 0, COUNT(gears)-1); break;
    case '-': case KEY_DOWN: r.gear = clamp(r.gear-1, 0, COUNT(gears)-1); break;
    case ' ': case 'j': if (!r.jump && !r.crash) r.jump = JUMP; break;
    case 's': resize_train(r.size == POCKET ? fit() : r.size+1); break;
    case 'c': r.paint = (r.paint+1)%COUNT(paint); break;
    case 'n': r.opt.winter = !r.opt.winter; break;
    case 'w': r.whistle = 24; break;
    case 'b':
        if (!r.crash) {
            r.pending = 0;
            r.brakes = DOUBLE_TAKE;
        }
        break;
    case 'x':
        if (!r.crash) {
            ++r.crashes;
            r.jump = r.brakes = r.whistle = r.pending = 0;
            r.crash = CRASH;
        }
        break;
    }
    return 1;
}

static int advance(void)
{
    if (r.paused || r.help) return 1;
    ++r.tick;
    if (r.crash) {
        if (!--r.crash)
            r.x = following() ? home() : r.direction < 0 ? COLS-1 : 1-length();
        return 1;
    }
    if (r.jump) --r.jump;
    if (r.whistle) --r.whistle;
    if (r.pending && r.x <= home()) {
        r.pending = 0;
        r.brakes = DOUBLE_TAKE;
    }
    if (r.brakes) {
        if (!--r.brakes) r.direction *= -1;
        return 1;
    }
    r.part += gears[r.gear];
    int dx = r.direction * (r.part/4);
    r.part %= 4;
    r.distance += dx;
    int next = r.x + dx;
    if (following() && !r.pending) {
        int margin = clamp((COLS - length())/5, 0, 12);
        int limit = COLS - length() - margin;
        /* Ease into camera follow if the train is partly off screen. */
        int target = clamp(next, margin, limit > margin ? limit : margin);
        r.x += clamp(target - r.x, -3, 3);
        r.scroll += r.x - next;
    } else {
        r.x = next;
        if ((r.direction < 0 && r.x + length() <= 0) ||
            (r.direction > 0 && r.x >= COLS)) {
            if (!r.opt.interactive) return 0;
            r.x = r.direction < 0 ? COLS-1 : 1-length();
        }
    }
    return 1;
}

int drive(struct options options, const int *classic_x)
{
    struct sigaction sa = {0};
    sa.sa_handler = stop;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);
    keypad(stdscr, TRUE);
    nodelay(stdscr, TRUE);
    palette();

    r.opt = options;
    r.paint = options.winter;
    r.preferred = options.little ? LITTLE : FULL;
    r.size = r.preferred < fit() ? fit() : r.preferred;
    r.gear = options.extra_long ? 4 : 3;
    r.direction = -1;
    r.pending = options.wrong_way;
    r.x = following() && !r.pending ? home() : COLS-1;
    if (classic_x) {
        /* Carry over position and wheel phase, even late in a pass. */
        r.x = clamp(*classic_x, 1-engine(), COLS-1);
        r.distance = *classic_x + (options.little ? LOGOLENGTH :
                                   options.c51 ? C51LENGTH : D51LENGTH);
    }
    do {
        int k;
        while (!stopped && (k = getch()) != ERR)
            if (!key(k)) goto done;
        draw();
        napms(40);
    } while (!stopped && advance());

done:
    endwin();
    return stopped ? 128 + stopped : 0;
}
