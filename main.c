#include <switch.h>
#include <SDL.h>
#include <SDL_ttf.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#define ROOT "sdmc:/switch/mw2loader"
#define MODS ROOT "/mods"
#define BACKUP ROOT "/original.bak"
#define STATE ROOT "/active.txt"
#define CONFIG ROOT "/target.txt"
#define MAX 128
#define ROWS 9

static char names[MAX][256] = {"No mod"}, active[256] = "No mod";
static char target[512] = "sdmc:/switch/mw2/patch_mp.ff"; /* change in target.txt */
static char status[128] = "Close MW2 before injecting.";
static int count = 1;

static int exists(const char *p) { struct stat s; return stat(p, &s) == 0; }

static int readLine(const char *p, char *out, int n) {
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    int ok = fgets(out, n, f) != NULL;
    fclose(f);
    if (ok) out[strcspn(out, "\r\n")] = 0;
    return ok;
}

static int writeLine(const char *p, const char *s) {
    FILE *f = fopen(p, "w");
    if (!f) return 0;
    int ok = fputs(s, f) >= 0;
    return (fclose(f) == 0) && ok;
}

/* Copy to a temp file first, so a failed copy never leaves a half patch */
static int copyFile(const char *src, const char *dst) {
    static char buf[1 << 16];
    char tmp[600];
    snprintf(tmp, sizeof tmp, "%s.tmp", dst);
    FILE *in = fopen(src, "rb");
    if (!in) return 0;
    FILE *out = fopen(tmp, "wb");
    if (!out) { fclose(in); return 0; }
    size_t n;
    int ok = 1;
    while (ok && (n = fread(buf, 1, sizeof buf, in)) > 0) ok = fwrite(buf, 1, n, out) == n;
    if (ferror(in)) ok = 0;
    fclose(in);
    if (fclose(out)) ok = 0;
    if (ok) { remove(dst); ok = rename(tmp, dst) == 0; }
    else remove(tmp);
    return ok;
}

static int cmp(const void *a, const void *b) { return strcasecmp(a, b); }

static void scan(void) {
    DIR *d = opendir(MODS);
    struct dirent *e;
    if (!d) return;
    while (count < MAX && (e = readdir(d))) {
        char *dot = strrchr(e->d_name, '.');
        if (e->d_name[0] == '.' || !dot || strcasecmp(dot, ".ff")) continue;
        snprintf(names[count++], 256, "%.*s", (int)(dot - e->d_name), e->d_name);
    }
    closedir(d);
    qsort(names[1], count - 1, 256, cmp);
}

static void apply(int i) {
    char src[600], prev[256];
    int hasState = readLine(STATE, prev, sizeof prev);
    int ok;
    /* Save the clean file only while no mod is installed */
    if ((hasState && !strcmp(active, "No mod")) || (!hasState && !exists(BACKUP))) {
        if (exists(target)) {
            if (!copyFile(target, BACKUP)) { strcpy(status, "Backup failed. Nothing changed."); return; }
        } else remove(BACKUP);
    }
    if (!writeLine(STATE, names[i])) { strcpy(status, "SD write failed. Nothing changed."); return; }
    if (i == 0) {
        if (exists(BACKUP)) ok = copyFile(BACKUP, target);
        else ok = !exists(target) || remove(target) == 0;
    } else {
        snprintf(src, sizeof src, MODS "/%s.ff", names[i]);
        ok = copyFile(src, target);
    }
    if (ok) {
        strcpy(active, names[i]);
        strcpy(status, i ? "Injected. Start the game." : "Mods disabled.");
    } else {
        writeLine(STATE, active);
        strcpy(status, "Failed. Check the path in target.txt.");
    }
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
    SDL_Color white = {235, 240, 230, 255}, grey = {140, 155, 135, 255}, green = {185, 225, 90, 255};
    char s[64];
    box(0, 0, 1280, 720, 24, 34, 22);
    box(60, 36, 5, 46, 185, 225, 90);
    text(big, "MW2 Patch Loader", 78, 34, 600, white);
    text(small, "By SwitchBrew", 470, 56, 300, grey);
    text(small, "Patch library", 64, 112, 300, grey);
    snprintf(s, sizeof s, "%d/%d", sel + 1, count);
    text(small, s, 710, 112, 100, grey);
    for (int i = top; i < count && i < top + ROWS; i++) {
        int y = 144 + (i - top) * 54;
        if (i == sel) { box(60, y, 710, 48, 60, 84, 44); box(60, y, 4, 48, 185, 225, 90); }
        text(med, names[i], 80, y + 8, 580, white);
        if (!strcmp(names[i], active)) text(small, "Active", 690, y + 13, 70, green);
    }
    box(810, 112, 410, 2, 185, 225, 90);
    box(810, 114, 410, 220, 32, 45, 29);
    text(small, "Currently active", 830, 134, 370, grey);
    text(med, active, 830, 164, 370, white);
    text(small, "Selected", 830, 230, 370, grey);
    text(med, names[sel], 830, 260, 370, green);
    text(small, status, 64, 650, 800, grey);
    text(small, sel ? "A  Inject     + / B  Exit" : "A  Disable     + / B  Exit", 960, 650, 300, white);
    SDL_RenderPresent(ren);
}

int main(void) {
    mkdir("sdmc:/switch", 0777);
    mkdir(ROOT, 0777);
    mkdir(MODS, 0777);
    if (!readLine(CONFIG, target, sizeof target)) writeLine(CONFIG, target);
    readLine(STATE, active, sizeof active);
    scan();

    PlFontData font;
    if (R_FAILED(plInitialize(PlServiceType_User))) return 1;
    plGetSharedFontByType(&font, PlSharedFontType_Standard);
    SDL_Init(SDL_INIT_VIDEO);
    TTF_Init();
    SDL_Window *win = SDL_CreateWindow("", 0, 0, 1280, 720, 0);
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    big = TTF_OpenFontRW(SDL_RWFromMem(font.address, font.size), 1, 34);
    med = TTF_OpenFontRW(SDL_RWFromMem(font.address, font.size), 1, 24);
    small = TTF_OpenFontRW(SDL_RWFromMem(font.address, font.size), 1, 18);

    PadState pad;
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    int sel = 0, top = 0;
    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 k = padGetButtonsDown(&pad);
        if (k & (HidNpadButton_Plus | HidNpadButton_B)) break;
        if (k & HidNpadButton_AnyDown) sel = (sel + 1) % count;
        if (k & HidNpadButton_AnyUp) sel = (sel + count - 1) % count;
        if (k & HidNpadButton_A) apply(sel);
        if (sel < top) top = sel;
        if (sel >= top + ROWS) top = sel - ROWS + 1;
        draw(sel, top);
    }
    TTF_Quit();
    SDL_Quit();
    plExit();
    return 0;
}
