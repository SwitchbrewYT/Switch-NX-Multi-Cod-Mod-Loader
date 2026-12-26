#include <switch.h>
#include <SDL.h>
#include <SDL_ttf.h>
#include <SDL_image.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <strings.h>
#include <sys/stat.h>

#define GAME "sdmc:/atmosphere/contents/01F2D6C0A9E40000"
#define MODS GAME "/mods"
#define CFG GAME "/mw2mp.toml"
#define DIRNAME "Switch NX Multi Cod Mod Loader"
#define ROOT "sdmc:/switch/" DIRNAME
#define OLDROOT "sdmc:/switch/mw2loader"
#define MAXBG 64
#define SETFILE ROOT "/settings.txt"
#define MAX 128
#define ROWS 9

static char names[MAX][256] = {"No mod"}, active[256] = "No mod";
static char status[128] = "Close MW2 before changing mods.";
typedef struct { const char *name; Uint8 acc[3], row[3], panel[3], bg[3]; } Theme;
static const Theme themes[] = {
    {"Blue",   {90, 190, 235},  {40, 66, 100}, {26, 38, 58}, {18, 26, 40}},
    {"Green",  {185, 225, 90},  {60, 84, 44},  {32, 45, 29}, {24, 34, 22}},
    {"Purple", {170, 120, 235}, {70, 50, 105}, {42, 32, 62}, {28, 22, 42}},
    {"Orange", {240, 160, 70},  {105, 68, 36}, {60, 42, 28}, {36, 28, 20}},
    {"Red",    {235, 90, 90},   {105, 44, 44}, {58, 28, 28}, {40, 18, 18}},
    {"Teal",   {70, 210, 200},  {32, 90, 88},  {24, 56, 56}, {16, 36, 38}},
    {"Yellow", {240, 210, 70},  {100, 88, 34}, {58, 52, 26}, {38, 34, 18}},
    {"Pink",   {240, 120, 180}, {105, 50, 80}, {60, 32, 50}, {40, 20, 34}},
    {"Rainbow", {235, 90, 90},  {105, 44, 44}, {58, 28, 28}, {40, 18, 18}},   /* colours are filled in live */
};
#define NTHEMES ((int)(sizeof themes / sizeof themes[0]))
#define RAINBOW (NTHEMES - 1)
static Theme rainbowTheme;
static int themeIdx = 0, dim = 60, anim = 1;
static const Theme *th = &themes[0];

static void setTheme(int i) {
    themeIdx = i;
    if (i == RAINBOW) { rainbowTheme = themes[RAINBOW]; th = &rainbowTheme; }
    else th = &themes[i];
}

static void hsv(float h, float s, float v, Uint8 *o) {
    float c = v * s, x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f)), m = v - c, r = 0, g = 0, b = 0;
    if (h < 60) { r = c; g = x; }
    else if (h < 120) { r = x; g = c; }
    else if (h < 180) { g = c; b = x; }
    else if (h < 240) { g = x; b = c; }
    else if (h < 300) { r = x; b = c; }
    else { r = c; b = x; }
    o[0] = (Uint8)((r + m) * 255); o[1] = (Uint8)((g + m) * 255); o[2] = (Uint8)((b + m) * 255);
}

/* Rainbow: one full trip round the colour wheel every 12 seconds */
static void updateRainbow(void) {
    float h;
    if (themeIdx != RAINBOW) return;
    h = (float)(SDL_GetTicks() % 12000) * 360.0f / 12000.0f;
    hsv(h, 0.62f, 0.95f, rainbowTheme.acc);
    hsv(h, 0.60f, 0.42f, rainbowTheme.row);
    hsv(h, 0.55f, 0.25f, rainbowTheme.panel);
    hsv(h, 0.50f, 0.15f, rainbowTheme.bg);
}
static int count = 1, prog = -1;
static char bgNames[MAXBG][256] = {"None"}, curBg[256] = "background.png";
static int bgCount = 1, bgIdx = 0, bgFail = 0;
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

static void readActiveMw2(void) {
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
static int setModMw2(const char *name) {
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

#define T6SCRIPTS "sdmc:/switch/t6game/scripts"
#define BO1SCRIPTS "sdmc:/switch/OpenBLOPS-NX/scripts"
#define ISNONE(i) ((i) == 0)
static int kind = 1;            /* 1 = MW2 (mw2mp.toml), 3 = BO2 (.gsc files copied into scripts/<mode>) */
static int emptyList = 0;
static char curTitle[96] = "Modern Warfare 2";
static char libDir[300], tgtDir[300], ef[64][256];
static int isDir[MAX], actv[MAX], enabledCount = 0;

static void scanDir(const char *dir, int start) {
    DIR *d = opendir(dir);
    struct dirent *e;
    struct stat s;
    char p[600];
    if (!d) { strcpy(status, "Mods folder not found. Check the game folder."); return; }
    while (count < MAX && (e = readdir(d))) {
        if (e->d_name[0] == '.' || strpbrk(e->d_name, "\"\\")) continue;
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        if (stat(p, &s) == 0 && S_ISDIR(s.st_mode)) snprintf(names[count++], 256, "%s", e->d_name);
    }
    closedir(d);
    if (count > start) qsort(names[start], count - start, 256, cmp);
}

static long fileSize(const char *p) {
    struct stat s;
    return (stat(p, &s) == 0 && S_ISREG(s.st_mode)) ? (long)s.st_size : -1;
}

/* Copy via a temp file so a failed copy never leaves a half-written script */
static int copyFile(const char *src, const char *dst) {
    static char buf[1 << 16];
    char tmp[620];
    size_t n;
    int ok = 1;
    FILE *in = fopen(src, "rb"), *out;
    snprintf(tmp, sizeof tmp, "%s.tmp", dst);
    if (!in) return 0;
    out = fopen(tmp, "wb");
    if (!out) { fclose(in); return 0; }
    while (ok && (n = fread(buf, 1, sizeof buf, in)) > 0) ok = fwrite(buf, 1, n, out) == n;
    if (ferror(in)) ok = 0;
    fclose(in);
    if (fclose(out)) ok = 0;
    if (ok) { remove(dst); ok = rename(tmp, dst) == 0; }
    else remove(tmp);
    return ok;
}

/* A library entry is one .gsc file, or a folder of .gsc files. Fills ef[] and returns the count. */
static int entryFiles(int i) {
    int n = 0;
    if (i == 0) return 0;
    if (!isDir[i]) { snprintf(ef[0], 256, "%s", names[i]); return 1; }
    char p[600];
    snprintf(p, sizeof p, "%s/%s", libDir, names[i]);
    DIR *d = opendir(p);
    struct dirent *e;
    if (!d) return 0;
    while (n < 64 && (e = readdir(d))) {
        char *dot = strrchr(e->d_name, '.');
        if (e->d_name[0] != '.' && dot && !strcasecmp(dot, ".gsc")) snprintf(ef[n++], 256, "%s", e->d_name);
    }
    closedir(d);
    return n;
}

static void srcPath(int i, const char *f, char *out) {
    if (isDir[i]) snprintf(out, 600, "%s/%s/%s", libDir, names[i], f);
    else snprintf(out, 600, "%s/%s", libDir, f);
}

static int isActive(int i) {
    int n = entryFiles(i);
    char sp[600], tp[600];
    if (n == 0) return 0;
    for (int k = 0; k < n; k++) {
        srcPath(i, ef[k], sp);
        snprintf(tp, sizeof tp, "%s/%s", tgtDir, ef[k]);
        long a = fileSize(sp), b = fileSize(tp);
        if (a < 0 || a != b) return 0;
    }
    return 1;
}

static void refreshActive(void) {
    int first = 0;
    enabledCount = 0;
    actv[0] = 0;
    for (int i = 1; i < count; i++) {
        actv[i] = isActive(i);
        if (actv[i] && !first) first = i;
        enabledCount += actv[i];
    }
    actv[0] = enabledCount == 0;
    if (enabledCount == 0) strcpy(active, "No mod");
    else if (enabledCount == 1) snprintf(active, sizeof active, "%s", names[first]);
    else snprintf(active, sizeof active, "%d mods", enabledCount);
}

/* 1 ok, 0 failed, -1 a different file with that name is already in the scripts folder */
static int toggle3(int i, int enable) {
    int n = entryFiles(i), ok = 1;
    char sp[600], tp[600];
    if (n == 0) return 0;
    if (enable) {
        for (int k = 0; k < n; k++) {
            srcPath(i, ef[k], sp);
            snprintf(tp, sizeof tp, "%s/%s", tgtDir, ef[k]);
            if (fileSize(tp) >= 0 && fileSize(tp) != fileSize(sp)) return -1;
        }
        for (int k = 0; k < n && ok; k++) {
            srcPath(i, ef[k], sp);
            snprintf(tp, sizeof tp, "%s/%s", tgtDir, ef[k]);
            if (fileSize(tp) != fileSize(sp)) ok = copyFile(sp, tp);
        }
    } else {
        for (int k = 0; k < n; k++) {
            srcPath(i, ef[k], sp);
            snprintf(tp, sizeof tp, "%s/%s", tgtDir, ef[k]);
            /* only delete files that match the library copy, never anything else */
            if (fileSize(tp) >= 0 && fileSize(tp) == fileSize(sp)) ok &= remove(tp) == 0;
        }
    }
    return ok;
}

static void scanLib(void) {
    DIR *d = opendir(libDir);
    struct dirent *e;
    struct stat st;
    char p[600];
    if (!d) return;
    while (count < MAX && (e = readdir(d))) {
        char *dot = strrchr(e->d_name, '.');
        if (e->d_name[0] == '.' || strpbrk(e->d_name, "\"\\")) continue;
        snprintf(p, sizeof p, "%s/%s", libDir, e->d_name);
        if (stat(p, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) isDir[count] = 1;
        else if (S_ISREG(st.st_mode) && dot && !strcasecmp(dot, ".gsc")) isDir[count] = 0;
        else continue;
        snprintf(names[count++], 256, "%s", e->d_name);
    }
    closedir(d);
    for (int i = 1; i < count; i++)            /* sort by name, keeping isDir in step */
        for (int j = i + 1; j < count; j++)
            if (strcasecmp(names[j], names[i]) < 0) {
                char t[256];
                int td = isDir[i];
                memcpy(t, names[i], 256); memcpy(names[i], names[j], 256); memcpy(names[j], t, 256);
                isDir[i] = isDir[j]; isDir[j] = td;
            }
}

static void readActive(void) { if (kind == 1) readActiveMw2(); else refreshActive(); }
static int setMod(const char *name) { return setModMw2(name); }
static const char *modValue(int i) { return ISNONE(i) ? "" : names[i]; }

static void loadList(int k, const char *title, const char *mdir, const char *scriptsBase, const char *libName) {
    kind = k;
    emptyList = 0;
    snprintf(curTitle, sizeof curTitle, "%s", title);
    strcpy(status, "Close the game before changing mods.");
    count = 0;
    if (k == 1) { strcpy(names[0], "No mod"); count = 1; scanDir(GAME "/mods", 1); }
    else {
        char lroot[300];
        snprintf(lroot, sizeof lroot, "%s/%s", ROOT, libName);
        mkdir(lroot, 0777);
        snprintf(libDir, sizeof libDir, "%s/%s", lroot, mdir);
        mkdir(scriptsBase, 0777);
        snprintf(tgtDir, sizeof tgtDir, "%s/%s", scriptsBase, mdir);
        mkdir(libDir, 0777);
        mkdir(tgtDir, 0777);
        strcpy(names[0], "No mod");
        isDir[0] = 0;
        count = 1;
        scanLib();
        if (count == 1) snprintf(status, sizeof status, "No .gsc files. Add some to the app folder: %s/%s/", libName, mdir);
    }
    readActive();
}

static void saveSettings(void) {
    FILE *f = fopen(SETFILE, "w");
    if (!f) return;
    fprintf(f, "%d %d %d\n%s\n", themeIdx, dim, anim, curBg);
    fclose(f);
}

static void loadSettings(void) {
    int t = 0, d = 60, a = 1;
    FILE *f = fopen(SETFILE, "r");
    if (f) { if (fscanf(f, "%d %d %d", &t, &d, &a) == 3) {
            char line[256];
            themeIdx = t; dim = d; anim = a;
            if (fgets(line, sizeof line, f) && fgets(line, sizeof line, f)) {
                line[strcspn(line, "\r\n")] = 0;
                if (line[0]) snprintf(curBg, sizeof curBg, "%s", line);
            }
        }
        fclose(f);
    }
    if (themeIdx < 0 || themeIdx >= NTHEMES) themeIdx = 0;
    if (dim < 0 || dim > 80) dim = 60;
    anim = anim != 0;
    setTheme(themeIdx);
}

static SDL_Renderer *ren;
static TTF_Font *huge, *big, *med, *small;
static SDL_Texture *bg;

static void rescanBg(void) {
    DIR *d = opendir(ROOT);
    struct dirent *e;
    bgCount = 1;
    if (d) {
        while (bgCount < MAXBG && (e = readdir(d))) {
            char *dot = strrchr(e->d_name, '.');
            if (e->d_name[0] == '.' || !dot) continue;
            if (strcasecmp(dot, ".png") && strcasecmp(dot, ".jpg") && strcasecmp(dot, ".jpeg")) continue;
            snprintf(bgNames[bgCount++], 256, "%s", e->d_name);
        }
        closedir(d);
    }
    qsort(bgNames[1], bgCount - 1, 256, cmp);
    bgIdx = 0;
    for (int i = 1; i < bgCount; i++) if (!strcmp(bgNames[i], curBg)) bgIdx = i;
    snprintf(curBg, sizeof curBg, "%s", bgNames[bgIdx]);
}

static void loadBg(void) {
    char p[600];
    SDL_Surface *sf;
    if (bg) { SDL_DestroyTexture(bg); bg = NULL; }
    bgFail = 0;
    if (!bgIdx) return;
    snprintf(p, sizeof p, ROOT "/%s", bgNames[bgIdx]);
    sf = IMG_Load(p);
    if (!sf) { bgFail = 1; return; }
    bg = SDL_CreateTextureFromSurface(ren, sf);
    SDL_FreeSurface(sf);
    if (!bg) bgFail = 1;
}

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

static void boxc(int x, int y, int w, int h, const Uint8 *c) { box(x, y, w, h, c[0], c[1], c[2]); }

static void drawBg(void) {
    updateRainbow();
    if (bg) {
        SDL_RenderCopy(ren, bg, NULL, NULL);
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(ren, 10, 16, 28, dim * 255 / 100);
        SDL_RenderFillRect(ren, NULL);
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);
    } else boxc(0, 0, 1280, 720, th->bg);
}

static void drawHeader(const char *title, SDL_Color white) {
    boxc(60, 36, 5, 46, th->acc);
    text(big, title, 78, 34, 900, white);
}

/* Button in the bottom right corner of the main screen */
static const SDL_Rect setBtn = {1070, 636, 150, 48};
static const SDL_Rect credBtn = {900, 636, 150, 48}; /* left of Settings */

static const SDL_Rect pwrBtn = {60, 636, 190, 48}, rstBtn = {270, 636, 190, 48};
static char homeMsg[96];
static int hrow = 0, hbtn = 0; /* home focus: row 0 tiles, row 1 buttons (0 power, 1 restart, 2 credits, 3 settings) */
static int confirmDlg = 0; /* 0 none, 1 power off, 2 restart */
static int warnDlg = 0;    /* BO2 porting notice */

static void drawBtn(const SDL_Rect *b, const char *label, SDL_Color white, int focus) {
    boxc(b->x, b->y, b->w, b->h, th->acc);
    boxc(b->x + 2, b->y + 2, b->w - 4, b->h - 4, focus ? th->row : th->panel);
    int tw = 0, th2 = 0;
    TTF_SizeUTF8(med, label, &tw, &th2);
    int tx = b->x + (b->w - tw) / 2, ty = b->y + (b->h - th2) / 2;
    if (tx < b->x + 6) tx = b->x + 6;
    text(med, label, tx, ty, b->w - 12, white);
}

static void doPower(void) {
    int reboot = confirmDlg == 2;
    Result rc = spsmInitialize();
    if (!R_FAILED(rc)) rc = spsmShutdown(reboot);
    confirmDlg = 0;
    snprintf(homeMsg, sizeof homeMsg, "Could not %s from here.", reboot ? "restart" : "power off");
}

static void draw(int sel, int top) {
    SDL_Color white = {232, 238, 248, 255}, grey = {132, 148, 168, 255};
    SDL_Color green = {th->acc[0], th->acc[1], th->acc[2], 255};
    char s[64];
    drawBg();
    drawHeader(curTitle, white);
    text(small, "By SwitchBrew", 1110, 56, 300, grey);
    text(small, kind == 1 ? "Script mods" : "Script mods (.gsc)", 64, 112, 300, grey);
    snprintf(s, sizeof s, "%d/%d", sel + 1, count);
    text(small, s, 710, 112, 100, grey);
    for (int i = top; i < count && i < top + ROWS; i++) {
        int y = 144 + (i - top) * 54;
        if (i == sel) { boxc(60, y, 710, 48, th->row); boxc(60, y, 4, 48, th->acc); }
        text(med, names[i], 80, y + 8, 580, white);
        if (kind == 3 ? actv[i] : !strcmp(names[i], active)) text(small, "Active", 690, y + 13, 70, green);
    }
    boxc(810, 112, 410, 2, th->acc);
    boxc(810, 114, 410, 220, th->panel);
    text(small, "Currently active", 830, 134, 370, grey);
    text(med, active, 830, 164, 370, white);
    text(small, "Selected", 830, 230, 370, grey);
    text(med, names[sel], 830, 260, 370, green);
    text(small, status, 64, 650, 520, grey);
    text(small, !ISNONE(sel) ? "A  Enable     B  Back     +  Exit" : "A  Disable     B  Back     +  Exit", 620, 650, 440, white);
    if (prog >= 0) {
        char pc[16];
        boxc(330, 250, 620, 200, th->acc);
        boxc(332, 252, 616, 196, th->panel);
        text(med, pmsg, 370, 280, 540, white);
        boxc(370, 350, 540, 24, th->bg);
        boxc(370, 350, 540 * prog / 100, 24, th->acc);
        snprintf(pc, sizeof pc, "%d%%", prog);
        text(med, pc, 370, 390, 200, green);
    }
    SDL_RenderPresent(ren);
}

typedef struct { const char *name, *tag1, *tag2, *icon, *dir; int ready; } Mode;
typedef struct { const char *name, *sub, *tag, *icon; int ready, nmodes; Mode modes[2]; const char *warn[3]; const char *scripts, *lib; } Game;
static const Game games[] = {
    {"Modern Warfare 2", "Script mods", "MW2", ROOT "/icons/mw2.png", 1},
    {"Black Ops 2", "Multiplayer, Zombies", "BO2", ROOT "/icons/bo2.png", 0, 2,
        {{"Multiplayer", "BO2", "MP", ROOT "/icons/bo2_mp.png", "mp", 1},
         {"Zombies", "BO2", "ZM", ROOT "/icons/bo2_zm.png", "zm", 1}}, {"Some GSC Files May Not Work Due To Needing", "Porting To Work On This Version Of Blackops II"}, T6SCRIPTS, "bo2"},
    {"Call of Duty 4", "Not supported yet", "COD4", ROOT "/icons/cod4.png", 0, 0, {{0}}, {"This Game Is Currently Not Supported At This Time."}},
    {"Call Of Duty Black Ops", "Multiplayer, Zombies", "BO1", ROOT "/icons/bo1.png", 0, 2,
        {{"Multiplayer", "BO1", "MP", ROOT "/icons/bo1_mp.png", "mp", 1},
         {"Zombies", "BO1", "ZM", ROOT "/icons/bo1_zm.png", "zm", 1}}, {"Both The Mod Loader And The Call Of Duty Black Ops", "Game Is Currently In Beta.", "Not All GSC Mods May Load."}, BO1SCRIPTS, "bo1"},
};
#define NGAMES ((int)(sizeof games / sizeof games[0]))
static SDL_Texture *icons[NGAMES], *modeIcons[NGAMES][2];

static SDL_Rect tileRect(int i) { SDL_Rect r = {60 + i * 158, 150, 128, 128}; return r; }

static void drawHome(int sel) {
    SDL_Color white = {232, 238, 248, 255}, grey = {132, 148, 168, 255};
    SDL_Color green = {th->acc[0], th->acc[1], th->acc[2], 255};
    drawBg();
    drawHeader("Switch NX Multi Cod Mod Loader", white);
    text(small, "By SwitchBrew", 760, 56, 300, grey);
    text(small, "Select a game", 64, 112, 300, grey);
    for (int i = 0; i < NGAMES; i++) {
        SDL_Rect r = tileRect(i);
        int on = i == sel && hrow == 0;
        boxc(r.x, r.y, r.w, r.h, on ? th->acc : th->row);
        boxc(r.x + 3, r.y + 3, r.w - 6, r.h - 6, on ? th->row : th->panel);
        if (icons[i]) {
            SDL_Rect in = {r.x + 3, r.y + 3, r.w - 6, r.h - 6};
            SDL_RenderCopy(ren, icons[i], NULL, &in);
        } else text(big, games[i].tag, r.x + 24, r.y + 44, r.w - 40, on ? green : white);
        {   /* long names wrap onto a second line instead of being cut off */
            const char *nm = games[i].name;
            int ty = r.y + r.h + 10, w = 0, h = 0, cut = -1;
            TTF_SizeUTF8(small, nm, &w, &h);
            if (w > 150) {
                for (int c = 0; nm[c]; c++) {
                    char t[96];
                    int tw = 0;
                    if (nm[c] != ' ') continue;
                    snprintf(t, sizeof t, "%.*s", c, nm);
                    TTF_SizeUTF8(small, t, &tw, &h);
                    if (tw <= 150) cut = c;
                }
            }
            if (cut > 0) {
                char l1[96];
                snprintf(l1, sizeof l1, "%.*s", cut, nm);
                text(small, l1, r.x, ty, 150, white);
                text(small, nm + cut + 1, r.x, ty + 24, 150, white);
                ty += 48;
            } else {
                text(small, nm, r.x, ty, 150, white);
                ty += 24;
            }
            text(small, games[i].sub, r.x, ty, 150, grey);
        }
    }
    text(small, homeMsg, 64, 590, 900, grey);
    text(small, "A  Select     +  Exit", 620, 650, 440, white);
    drawBtn(&pwrBtn, "Power Off", white, hrow == 1 && hbtn == 0);
    drawBtn(&rstBtn, "Restart", white, hrow == 1 && hbtn == 1);
    drawBtn(&credBtn, "Credits", white, hrow == 1 && hbtn == 2);
    drawBtn(&setBtn, "Y  Settings", white, hrow == 1 && hbtn == 3);
    if (confirmDlg) {
        boxc(330, 250, 620, 200, th->acc);
        boxc(332, 252, 616, 196, th->panel);
        text(med, confirmDlg == 1 ? "Power off the console?" : "Restart the console?", 370, 290, 540, white);
        text(small, "Unsaved game progress will be lost.", 370, 340, 540, grey);
        text(med, "A  Yes          B  Cancel", 370, 390, 540, green);
    }
    if (warnDlg) {
        int n = 0, by;
        while (n < 3 && games[sel].warn[n]) n++;
        by = 330 + n * 36 + 16;
        boxc(240, 230, 800, by + 60 - 230, th->acc);
        boxc(242, 232, 796, by + 56 - 230, th->panel);
        text(big, "Please Note*", 280, 258, 720, green);
        for (int l = 0; l < n; l++) text(med, games[sel].warn[l], 280, 330 + l * 36, 730, white);
        text(med, games[sel].nmodes ? "A  OK          B  Cancel" : "A  OK", 280, by, 720, green);
    }
    SDL_RenderPresent(ren);
}

static void drawModes(int gi, int msel) {
    SDL_Color white = {232, 238, 248, 255}, grey = {132, 148, 168, 255};
    SDL_Color green = {th->acc[0], th->acc[1], th->acc[2], 255};
    drawBg();
    drawHeader(games[gi].name, white);
    text(small, "Select a mode", 64, 112, 300, grey);
    for (int i = 0; i < games[gi].nmodes; i++) {
        SDL_Rect r = tileRect(i);
        int on = i == msel;
        boxc(r.x, r.y, r.w, r.h, on ? th->acc : th->row);
        boxc(r.x + 3, r.y + 3, r.w - 6, r.h - 6, on ? th->row : th->panel);
        if (modeIcons[gi][i]) {
            SDL_Rect in = {r.x + 3, r.y + 3, r.w - 6, r.h - 6};
            SDL_RenderCopy(ren, modeIcons[gi][i], NULL, &in);
        } else {
            text(big, games[gi].modes[i].tag1, r.x + 24, r.y + 18, r.w - 40, on ? green : white);
            text(big, games[gi].modes[i].tag2, r.x + 24, r.y + 62, r.w - 40, on ? green : white);
        }
        text(small, games[gi].modes[i].name, r.x, r.y + r.h + 10, 150, white);
    }
    text(small, homeMsg, 64, 590, 900, grey);
    text(small, "A  Select     B  Back     +  Exit", 620, 650, 440, white);
    SDL_RenderPresent(ren);
}

static void drawCredits(void) {
    SDL_Color white = {232, 238, 248, 255}, grey = {132, 148, 168, 255};
    SDL_Color green = {th->acc[0], th->acc[1], th->acc[2], 255};
    static const char *lines[][2] = {
        {"Created by", "SwitchBrew"},
        {"Modern Warfare 2 port", "mw2nx by kyokoxdev"},
        {"Black Ops 2 port", "BO2-Requiem-NX by HDErick"},
        {"Black Ops port", "OpenBLOPS-NX by HDErick"},
        {"Homebrew tools", "devkitPro and libnx"},
        {"Graphics and text", "SDL2, SDL2_image and SDL2_ttf"},
        {"Special thanks", "Motions, for keeping me motivated and giving me ideas to make the app better"},
    };
    drawBg();
    drawHeader("Credits", white);
    text(small, "By SwitchBrew", 1110, 56, 300, grey);
    boxc(60, 112, 1160, 2, th->acc);
    boxc(60, 114, 1160, 440, th->panel);
    for (int i = 0; i < (int)(sizeof lines / sizeof lines[0]); i++) {
        int y = 134 + i * 58;
        text(small, lines[i][0], 90, y, 400, grey);
        text(med, lines[i][1], 90, y + 24, 1000, i == 0 ? green : white);
    }
    text(small, "Call of Duty is a trademark of Activision. This app is not affiliated with Activision or Nintendo.", 64, 590, 1150, grey);
    text(small, "B  Back     +  Exit", 900, 650, 320, white);
    SDL_RenderPresent(ren);
}

#define SROWS 4

static void drawSettings(int sel) {
    SDL_Color white = {232, 238, 248, 255}, grey = {132, 148, 168, 255};
    SDL_Color green = {th->acc[0], th->acc[1], th->acc[2], 255};
    char v[300], n[96];
    const char *label[SROWS] = {"Accent colour", "Background dimming", "Loading bar", "Background"};
    drawBg();
    drawHeader("Settings", white);
    for (int i = 0; i < SROWS; i++) {
        int y = 130 + i * 72;
        if (i == 0) snprintf(v, sizeof v, "<  %s  >", themes[themeIdx].name);
        else if (i == 1) snprintf(v, sizeof v, "<  %d%%  >", dim);
        else if (i == 2) snprintf(v, sizeof v, "<  %s  >", anim ? "On" : "Off");
        else snprintf(v, sizeof v, "<  %s  >", bgNames[bgIdx]);
        boxc(60, y, 1160, 60, i == sel ? th->row : th->panel);
        if (i == sel) boxc(60, y, 4, 60, th->acc);
        text(med, label[i], 90, y + 16, 500, white);
        text(med, v, 860, y + 16, 300, i == sel ? green : grey);
        if (i == 0) boxc(1170, y + 18, 24, 24, th->acc);
    }
    snprintf(n, sizeof n, "%d image%s found in the app folder (PNG or JPG)", bgCount - 1, bgCount == 2 ? "" : "s");
    text(small, n, 64, 430, 900, grey);
    if (bgFail) text(small, "Could not load that image. Try a smaller PNG or JPG.", 64, 460, 900, grey);
    text(small, "Changes save automatically.", 64, 650, 500, grey);
    text(small, "Up/Down  Select     Left/Right  Change     B  Back", 640, 650, 580, white);
    SDL_RenderPresent(ren);
}

static void apply3(int i, int top) {
    int rc = 1;
    for (prog = 0; prog < 100 && rc > 0; prog += 2) {
        snprintf(pmsg, sizeof pmsg, prog < 30 ? "Preparing %s..." : prog < 70 ? (i ? "Copying into scripts..." : "Removing from scripts...") : "Verifying...", names[i]);
        if (prog == 30) {
            for (int j = 1; j < count && rc > 0; j++)        /* only one mod at a time, like MW2 */
                if (j != i && isActive(j)) rc = toggle3(j, 0);
            if (rc > 0 && i > 0) rc = toggle3(i, 1);
        }
        if (prog == 70) { refreshActive(); if (!actv[i]) rc = 0; }
        if (anim) { draw(i, top); SDL_Delay(25); }
    }
    refreshActive();
    if (rc > 0) {
        prog = 100;
        strcpy(pmsg, i ? "Mod loaded" : "Mods disabled");
        strcpy(status, i ? "Mod set. Start the game." : "Mods disabled.");
    } else {
        strcpy(pmsg, rc < 0 ? "A different file is in the way." : "Failed. Check the SD card.");
        strcpy(status, rc < 0 ? "A different file with that name is already in the scripts folder." : "Could not change the mod. Check the SD card.");
    }
    if (anim) { draw(i, top); SDL_Delay(rc > 0 ? 900 : 1500); }
    prog = -1;
}

static void apply(int i, int top) {
    int ok = 1;
    if (kind == 3) { apply3(i, top); return; }
    if (!anim) {
        ok = setMod(modValue(i));
        if (ok) { readActive(); ok = !strcmp(active, names[i]); }
        if (ok) strcpy(status, !ISNONE(i) ? "Mod loaded. Start the game." : "Mods disabled.");
        else { readActive(); strcpy(status, "Could not set the mod. Check the SD card."); }
        return;
    }
    for (prog = 0; prog < 100 && ok; prog += 2) {
        snprintf(pmsg, sizeof pmsg, prog < 30 ? "Preparing %s..." : prog < 70 ? "Writing settings..." : "Verifying...", names[i]);
        if (prog == 30) ok = setMod(modValue(i));
        if (prog == 70) { readActive(); ok = !strcmp(active, names[i]); }
        draw(i, top);
        SDL_Delay(25);
    }
    if (ok) {
        prog = 100;
        strcpy(active, names[i]);
        strcpy(pmsg, !ISNONE(i) ? "Mod loaded" : "Mods disabled");
        strcpy(status, !ISNONE(i) ? "Mod set. Start the game." : "Mods disabled.");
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

static void change(int row, int dir) {
    if (row == 0) { setTheme((themeIdx + NTHEMES + dir) % NTHEMES); }
    else if (row == 1) { dim += dir * 10; if (dim < 0) dim = 0; if (dim > 80) dim = 80; }
    else if (row == 2) anim = !anim;
    else {
        bgIdx = (bgIdx + bgCount + dir) % bgCount;
        snprintf(curBg, sizeof curBg, "%s", bgNames[bgIdx]);
        loadBg();
    }
    saveSettings();
}

#define SPLASH_MS 2500
static SDL_Texture *splashTex;

static void drawSplash(int pct) {
    updateRainbow();
    SDL_Color white = {232, 238, 248, 255}, grey = {132, 148, 168, 255};
    char s[32];
    boxc(0, 0, 1280, 720, th->bg);
    if (splashTex) SDL_RenderCopy(ren, splashTex, NULL, NULL);
    else {
        boxc(560, 250, 5, 70, th->acc);
        text(huge, "Switch NX", 580, 220, 640, white);
        text(big, "Multi Cod Mod Loader", 584, 316, 640, white);
    }
    /* loading bar along the bottom */
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 10, 16, 28, 170);
    SDL_Rect strip = {0, 610, 1280, 110};
    SDL_RenderFillRect(ren, &strip);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);
    snprintf(s, sizeof s, "Loading...  %d%%", pct);
    text(small, s, 240, 628, 600, grey);
    boxc(240, 660, 800, 20, th->acc);
    boxc(242, 662, 796, 16, th->bg);
    boxc(242, 662, 796 * pct / 100, 16, th->acc);
    SDL_RenderPresent(ren);
}

static void splashSurface(void) {
    SDL_Surface *sf = IMG_Load(ROOT "/splash.png");
    if (!sf) sf = IMG_Load(ROOT "/splash.jpg");
    if (sf) { splashTex = SDL_CreateTextureFromSurface(ren, sf); SDL_FreeSurface(sf); }
}

/* Does the real start-up loading one step per frame, and holds the screen for at least SPLASH_MS */
static void runSplash(void) {
    int done = 0, total = NGAMES + 2;
    unsigned t0 = SDL_GetTicks();
    splashSurface();
    for (;;) {
        if (done < NGAMES) {
            SDL_Surface *is = IMG_Load(games[done].icon);
            if (is) { icons[done] = SDL_CreateTextureFromSurface(ren, is); SDL_FreeSurface(is); }
            for (int m = 0; m < games[done].nmodes; m++) {
                SDL_Surface *ms = IMG_Load(games[done].modes[m].icon);
                if (ms) { modeIcons[done][m] = SDL_CreateTextureFromSurface(ren, ms); SDL_FreeSurface(ms); }
            }
            done++;
        } else if (done == NGAMES) { rescanBg(); done++; }
        else if (done == NGAMES + 1) { loadBg(); done++; }
        unsigned el = SDL_GetTicks() - t0;
        int tp = el >= SPLASH_MS ? 100 : (int)(el * 100 / SPLASH_MS);
        int wp = done * 100 / total;
        int pct = tp < wp ? tp : wp;
        drawSplash(pct);
        if (pct >= 100 || !appletMainLoop()) break;
    }
    if (splashTex) { SDL_DestroyTexture(splashTex); splashTex = NULL; }
}

int main(void) {
    PlFontData font;
    PadState pad;
    SDL_Event ev;
    int sel = 0, top = 0, page = 0, back = 0, srow = 0, gsel = 0, msel = 0, modsFrom = 0;
    {   /* move an existing mw2loader data folder across, so settings and images carry over */
        struct stat st;
        if (stat(ROOT, &st) != 0 && stat(OLDROOT, &st) == 0) rename(OLDROOT, ROOT);
    }
    mkdir(ROOT, 0777);
    loadSettings();
    if (R_FAILED(plInitialize(PlServiceType_User))) return 1;
    plGetSharedFontByType(&font, PlSharedFontType_Standard);
    SDL_Init(SDL_INIT_VIDEO);
    TTF_Init();
    SDL_Window *win = SDL_CreateWindow("", 0, 0, 1280, 720, 0);
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    mkdir(ROOT "/icons", 0777);
    huge = TTF_OpenFontRW(SDL_RWFromMem(font.address, font.size), 1, 84);
    big = TTF_OpenFontRW(SDL_RWFromMem(font.address, font.size), 1, 34);
    med = TTF_OpenFontRW(SDL_RWFromMem(font.address, font.size), 1, 24);
    small = TTF_OpenFontRW(SDL_RWFromMem(font.address, font.size), 1, 18);
    runSplash();
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 k = padGetButtonsDown(&pad);
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_FINGERDOWN && warnDlg) { k |= HidNpadButton_A; continue; }
            if (ev.type != SDL_FINGERDOWN || confirmDlg) continue;
            int x = (int)(ev.tfinger.x * 1280), y = (int)(ev.tfinger.y * 720);
            if (page == 0 && x >= setBtn.x && x < setBtn.x + setBtn.w && y >= setBtn.y && y < setBtn.y + setBtn.h) { hrow = 1; hbtn = 3; k |= HidNpadButton_A; }
            else if (page == 0 && x >= credBtn.x && x < credBtn.x + credBtn.w && y >= credBtn.y && y < credBtn.y + credBtn.h) { hrow = 1; hbtn = 2; k |= HidNpadButton_A; }
            else if (page == 0 && x >= pwrBtn.x && x < pwrBtn.x + pwrBtn.w && y >= pwrBtn.y && y < pwrBtn.y + pwrBtn.h) { hrow = 1; hbtn = 0; k |= HidNpadButton_A; }
            else if (page == 0 && x >= rstBtn.x && x < rstBtn.x + rstBtn.w && y >= rstBtn.y && y < rstBtn.y + rstBtn.h) { hrow = 1; hbtn = 1; k |= HidNpadButton_A; }
            else if (page == 3) {
                for (int i = 0; i < games[gsel].nmodes; i++) {
                    SDL_Rect r = tileRect(i);
                    if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) { msel = i; k |= HidNpadButton_A; }
                }
            }
            else if (page == 0) {
                for (int i = 0; i < NGAMES; i++) {
                    SDL_Rect r = tileRect(i);
                    if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) { gsel = i; hrow = 0; k |= HidNpadButton_A; }
                }
            }
        }
        if (k & HidNpadButton_Plus) break;
        if (page == 0) {
            if (warnDlg) {
                if (k & HidNpadButton_A) {
                    warnDlg = 0;
                    if (games[gsel].nmodes) { msel = 0; homeMsg[0] = 0; page = 3; continue; }
                }
                if (k & HidNpadButton_B) warnDlg = 0;
                drawHome(gsel);
                continue;
            }
            if (confirmDlg) {
                if (k & HidNpadButton_A) doPower();
                else if (k & HidNpadButton_B) confirmDlg = 0;
                drawHome(gsel);
                continue;
            }
            if (k & HidNpadButton_B) break;
            if (k & HidNpadButton_Y) { rescanBg(); back = 0; page = 1; continue; }
            if (k & HidNpadButton_AnyDown) hrow = 1;
            if (k & HidNpadButton_AnyUp) hrow = 0;
            if (hrow == 0) {
                if (k & HidNpadButton_AnyRight) { gsel = (gsel + 1) % NGAMES; homeMsg[0] = 0; }
                if (k & HidNpadButton_AnyLeft) { gsel = (gsel + NGAMES - 1) % NGAMES; homeMsg[0] = 0; }
                if (k & HidNpadButton_A) {
                    if (games[gsel].warn[0]) { homeMsg[0] = 0; warnDlg = 1; }
                    else if (games[gsel].nmodes) { homeMsg[0] = 0; msel = 0; page = 3; continue; }
                    else if (games[gsel].ready) { loadList(1, games[gsel].name, NULL, NULL, NULL); sel = top = 0; modsFrom = 0; page = 2; continue; }
                    else snprintf(homeMsg, sizeof homeMsg, "%s has no mod support set up yet.", games[gsel].name);
                }
            } else {
                if ((k & HidNpadButton_AnyRight) && hbtn < 3) hbtn++;
                if ((k & HidNpadButton_AnyLeft) && hbtn > 0) hbtn--;
                if (k & HidNpadButton_A) {
                    homeMsg[0] = 0;
                    if (hbtn == 3) { rescanBg(); back = 0; page = 1; continue; }
                    if (hbtn == 2) { page = 4; continue; }
                    confirmDlg = hbtn + 1;
                }
            }
            drawHome(gsel);
        } else if (page == 4) {
            if (k & HidNpadButton_B) { page = 0; continue; }
            drawCredits();
        } else if (page == 3) {
            int n = games[gsel].nmodes;
            if (k & HidNpadButton_B) { homeMsg[0] = 0; page = 0; continue; }
            if (k & HidNpadButton_AnyRight) { msel = (msel + 1) % n; homeMsg[0] = 0; }
            if (k & HidNpadButton_AnyLeft) { msel = (msel + n - 1) % n; homeMsg[0] = 0; }
            if (k & HidNpadButton_A) {
                char t[96];
                snprintf(t, sizeof t, "%s %s", games[gsel].name, games[gsel].modes[msel].name);
                if (!games[gsel].modes[msel].ready) {
                    snprintf(homeMsg, sizeof homeMsg, "%s has no mod support set up yet.", t);
                } else {
                    loadList(3, t, games[gsel].modes[msel].dir, games[gsel].scripts, games[gsel].lib);
                    sel = top = 0; modsFrom = 3; page = 2;
                    continue;
                }
            }
            drawModes(gsel, msel);
        } else if (page == 2) {
            if (k & HidNpadButton_B) { page = modsFrom; continue; }
            if (k & HidNpadButton_AnyDown) sel = (sel + 1) % count;
            if (k & HidNpadButton_AnyUp) sel = (sel + count - 1) % count;
            if (sel < top) top = sel;
            if (sel >= top + ROWS) top = sel - ROWS + 1;
            if (k & HidNpadButton_A) apply(sel, top);
            draw(sel, top);
        } else {
            if (k & (HidNpadButton_B | HidNpadButton_Y)) { page = back; continue; }
            if (k & HidNpadButton_AnyDown) srow = (srow + 1) % SROWS;
            if (k & HidNpadButton_AnyUp) srow = (srow + SROWS - 1) % SROWS;
            if (k & HidNpadButton_AnyLeft) change(srow, -1);
            if (k & (HidNpadButton_AnyRight | HidNpadButton_A)) change(srow, 1);
            drawSettings(srow);
        }
    }
    for (int i = 0; i < NGAMES; i++) {
        if (icons[i]) SDL_DestroyTexture(icons[i]);
        for (int m = 0; m < 2; m++) if (modeIcons[i][m]) SDL_DestroyTexture(modeIcons[i][m]);
    }
    if (bg) SDL_DestroyTexture(bg);
    IMG_Quit();
    TTF_Quit();
    SDL_Quit();
    plExit();
    return 0;
}
