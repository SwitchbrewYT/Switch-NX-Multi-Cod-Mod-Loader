#include <switch.h>
#include <SDL.h>
#include <SDL_ttf.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#define GAME "sdmc:/atmosphere/contents/01F2D6C0A9E40000"
#define MODS GAME "/mods"
#define CFG GAME "/mw2mp.toml"
#define MAX 128
#define ROWS 9

static char names[MAX][256] = {"No mod"}, active[256] = "No mod";
static char status[128] = "Close MW2 before changing mods.";
static int count = 1, prog = -1;
static char pmsg[64];

/* Whole file into memory, NUL terminated. Missing file gives an empty buffer. */
static char *slurp(const char *p, long *len) {
    FILE *f = fopen(p, "rb");
    char *b;
    long n = 0;
    if (f) {
        fseek(f, 0, SEEK_END);
        n = ftell(f);
        rewind(f);
    }
    if (n < 0 || n > (1 << 20) || !(b = malloc(n + 1))) { if (f) fclose(f); return NULL; }
    if (f) { if (fread(b, 1, n, f) != (size_t)n) { fclose(f); free(b); return NULL; } fclose(f); }
    b[n] = 0;
    *len = n;
    return b;
}

static int isKey(const char *l) {
    while (*l == ' ' || *l == '\t') l++;
    if (strncmp(l, "mw2mp_mod", 9)) return 0;
    return l[9] == ' ' || l[9] == '\t' || l[9] == '=';
}

static void readActive(void) {
    long n;
    char *b = slurp(CFG, &n), *l, *q;
    strcpy(active, "No mod");
    if (!b) return;
    for (l = b; l && *l; l = strchr(l, '\n') ? strchr(l, '\n') + 1 : NULL) {
        if (!isKey(l)) continue;
        q = strchr(l, '"');
        if (q) {
            char *e = strchr(q + 1, '"');
            if (e && e > q + 1 && e - q - 1 < 255) { snprintf(active, 256, "%.*s", (int)(e - q - 1), q + 1); break; }
        }
    }
    free(b);
}

/* Rewrites mw2mp_mod, keeping every other line. The key goes first so it stays out of any [table]. */
static int setMod(const char *name) {
    long n;
    char *b = slurp(CFG, &n), *l, *nx;
    FILE *f;
    int ok;
    if (!b) return 0;
    f = fopen(CFG ".tmp", "wb");
    if (!f) { free(b); return 0; }
    ok = fprintf(f, "mw2mp_mod = \"%s\"\n", name) > 0;
    for (l = b; ok && *l; l = nx) {
        nx = strchr(l, '\n');
        nx = nx ? nx + 1 : l + strlen(l);
        if (!isKey(l)) ok = fwrite(l, 1, nx - l, f) == (size_t)(nx - l);
    }
    if (fclose(f)) ok = 0;
    free(b);
    if (ok) { remove(CFG); ok = rename(CFG ".tmp", CFG) == 0; }
    else remove(CFG ".tmp");
    return ok;
}

static int cmp(const void *a, const void *b) { return strcasecmp(a, b); }

static void scan(void) {
    DIR *d = opendir(MODS);
    struct dirent *e;
    struct stat s;
    char p[600];
    if (!d) { strcpy(status, "No mods folder found. Check the game folder."); return; }
    while (count < MAX && (e = readdir(d))) {
        if (e->d_name[0] == '.' || strpbrk(e->d_name, "\"\\")) continue;
        snprintf(p, sizeof p, MODS "/%s", e->d_name);
        if (stat(p, &s) == 0 && S_ISDIR(s.st_mode)) snprintf(names[count++], 256, "%s", e->d_name);
    }
    closedir(d);
    qsort(names[1], count - 1, 256, cmp);
}

static SDL_Renderer *ren;
static TTF_Font *big, *med, *small;

static void box(int x, int y, int w, int h, Uint8 r, Uint8 g, Uint8 b) {
    SDL_Rect q = {x, y, w, h};
    SDL_SetRenderDrawColor(ren, r, g, b, 255);
    SDL_RenderFillRect(ren, &q);
}

static void text(TTF_Font *f, const char *s, int x, int y, int maxw, SDL_Color c) {
    SDL_Surface *sf = TTF_RenderUTF8_Blended(f, s, c);
    if (!sf) return;
    SDL_Texture *t = SDL_CreateTextureFromSurface(ren, sf);
    int w = sf->w > maxw ? maxw : sf->w;
    SDL_Rect from = {0, 0, w, sf->h}, to = {x, y, w, sf->h};
    SDL_RenderCopy(ren, t, &from, &to);
    SDL_DestroyTexture(t);
    SDL_FreeSurface(sf);
}

static void draw(int sel, int top) {
    SDL_Color white = {232, 238, 248, 255}, grey = {132, 148, 168, 255}, green = {90, 190, 235, 255};
    char s[64];
    box(0, 0, 1280, 720, 18, 26, 40);
    box(60, 36, 5, 46, 90, 190, 235);
    text(big, "Switch NX MW2 Loader", 78, 34, 600, white);
    text(small, "By SwitchBrew", 530, 56, 300, grey);
    text(small, "Script mods", 64, 112, 300, grey);
    snprintf(s, sizeof s, "%d/%d", sel + 1, count);
    text(small, s, 710, 112, 100, grey);
    for (int i = top; i < count && i < top + ROWS; i++) {
        int y = 144 + (i - top) * 54;
        if (i == sel) { box(60, y, 710, 48, 40, 66, 100); box(60, y, 4, 48, 90, 190, 235); }
        text(med, names[i], 80, y + 8, 580, white);
        if (!strcmp(names[i], active)) text(small, "Active", 690, y + 13, 70, green);
    }
    box(810, 112, 410, 2, 90, 190, 235);
    box(810, 114, 410, 220, 26, 38, 58);
    text(small, "Currently active", 830, 134, 370, grey);
    text(med, active, 830, 164, 370, white);
    text(small, "Selected", 830, 230, 370, grey);
    text(med, names[sel], 830, 260, 370, green);
    text(small, status, 64, 650, 800, grey);
    text(small, sel ? "A  Enable     + / B  Exit" : "A  Disable     + / B  Exit", 960, 650, 300, white);
    if (prog >= 0) {
        char pc[16];
        box(330, 250, 620, 200, 90, 190, 235);
        box(332, 252, 616, 196, 26, 38, 58);
        text(med, pmsg, 370, 280, 540, white);
        box(370, 350, 540, 24, 18, 26, 40);
        box(370, 350, 540 * prog / 100, 24, 90, 190, 235);
        snprintf(pc, sizeof pc, "%d%%", prog);
        text(med, pc, 370, 390, 200, green);
    }
    SDL_RenderPresent(ren);
}

static void apply(int i, int top) {
    int ok = 1;
    for (prog = 0; prog < 100 && ok; prog += 2) {
        snprintf(pmsg, sizeof pmsg, prog < 30 ? "Preparing %s..." : prog < 70 ? "Writing mw2mp.toml..." : "Verifying...", names[i]);
        if (prog == 30) ok = setMod(i ? names[i] : "");
        if (prog == 70) { readActive(); ok = !strcmp(active, names[i]); }
        draw(i, top);
        SDL_Delay(25);
    }
    if (ok) {
        prog = 100;
        strcpy(active, names[i]);
        strcpy(pmsg, i ? "Mod loaded" : "Mods disabled");
        strcpy(status, i ? "Mod set. Start Multiplayer." : "Mods disabled.");
        draw(i, top);
        SDL_Delay(900);
    } else {
        strcpy(pmsg, "Failed. Check mw2mp.toml.");
        strcpy(status, "Could not set the mod. Check the SD card.");
        draw(i, top);
        SDL_Delay(1500);
        readActive();
    }
    prog = -1;
}

int main(void) {
    PlFontData font;
    PadState pad;
    int sel = 0, top = 0;
    readActive();
    scan();
    if (R_FAILED(plInitialize(PlServiceType_User))) return 1;
    plGetSharedFontByType(&font, PlSharedFontType_Standard);
    SDL_Init(SDL_INIT_VIDEO);
    TTF_Init();
    SDL_Window *win = SDL_CreateWindow("", 0, 0, 1280, 720, 0);
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    big = TTF_OpenFontRW(SDL_RWFromMem(font.address, font.size), 1, 34);
    med = TTF_OpenFontRW(SDL_RWFromMem(font.address, font.size), 1, 24);
    small = TTF_OpenFontRW(SDL_RWFromMem(font.address, font.size), 1, 18);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 k = padGetButtonsDown(&pad);
        if (k & (HidNpadButton_Plus | HidNpadButton_B)) break;
        if (k & HidNpadButton_AnyDown) sel = (sel + 1) % count;
        if (k & HidNpadButton_AnyUp) sel = (sel + count - 1) % count;
        if (k & HidNpadButton_A) { if (sel < top) top = sel; if (sel >= top + ROWS) top = sel - ROWS + 1; apply(sel, top); }
        if (sel < top) top = sel;
        if (sel >= top + ROWS) top = sel - ROWS + 1;
        draw(sel, top);
    }
    TTF_Quit();
    SDL_Quit();
    plExit();
    return 0;
}
