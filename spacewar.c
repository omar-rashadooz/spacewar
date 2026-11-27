// SpaceWar v3 - C + raylib
//
// Build:  gcc spacewar.c -o spacewar -lraylib -lm && ./spacewar
//
// Menu:    ENTER start | H hangar | N change pilot | ESC quit
// In game: Arrows / A D move | SPACE fire | P pause | 1 2 3 pick reward
// Saves:   one file per pilot -> save_<name>.txt (next to the executable)
#include "raylib.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define W 800
#define H 600
#define MAX_BULLETS 160
#define MAX_PARTICLES 700
#define MAX_STARS 120
#define ROWS 5
#define COLS 8
#define BOSS_EVERY 5
#define MAX_NAME 12
#define NUM_SHIPS 5
#define NUM_RANKS 5
#define MAX_LEVEL 5

#define V2(x, y) ((Vector2){ (x), (y) })

typedef enum {
    STATE_NAME, STATE_TITLE, STATE_HANGAR, STATE_PLAY, STATE_PAUSE, STATE_REWARD, STATE_GAMEOVER
} State;
typedef enum { R_LIFE, R_FIRE, R_MULTI, R_SHIELD, R_SPEED, R_BONUS, R_COUNT } Reward;

typedef struct { Vector2 pos, vel; bool active; } Bullet;
typedef struct { Rectangle rect; int type, hp; bool alive; float flash, phase; } Enemy;
typedef struct { Rectangle rect; int hp, maxhp; float dir, shootT, hitFlash; } Boss;
typedef struct { Vector2 pos, vel; float life, maxLife, size; Color col; bool active; } Particle;
typedef struct { float x, y, z; } Star;

typedef struct {
    char name[MAX_NAME + 1];
    int coins, totalScore, bestScore, bestRound, runs, bosses, selected;
    int owned[NUM_SHIPS];
    int level[NUM_SHIPS];
} Profile;

typedef struct {
    const char *name, *desc;
    int price;
    float speed, delay;
    int shots, lives;
    bool shield;
    Color c1, c2;
} ShipDef;

typedef struct {
    State state;
    Profile prof;
    Rectangle player;
    float playerSpeed, fireDelay, cooldown, invuln;
    int lives, shots, damage, score, round;
    bool shield, bossRound;
    int paidScore, paidCoins;
    bool runCounted;
    int rankUp;                       // -1 = none, otherwise new rank index
    Bullet pBullets[MAX_BULLETS], eBullets[MAX_BULLETS];
    Enemy enemies[ROWS][COLS];
    Boss boss;
    Particle parts[MAX_PARTICLES];
    Star stars[MAX_STARS];
    float dir, speed, enemyShootT, banner, time, shake, clearT;
    Reward options[3];
    int hangarSel;
    char msg[48];
    float msgT;
    bool msgGood;
    char input[MAX_NAME + 1];
    int inputLen;
    bool quit;
} Game;

static Game game;

// ---------------------------------------------------------------- data tables

static const ShipDef SHIPS[NUM_SHIPS] = {
    { "FALCON",  "Balanced starter fighter",       0,     400, 0.25f, 1, 3, false, { 230,  60,  60, 255 }, { 255, 170,  50, 255 } },
    { "VIPER",   "Fast and agile interceptor",     1000,  480, 0.22f, 1, 3, false, {  50, 200, 110, 255 }, { 210, 255,  90, 255 } },
    { "TITAN",   "Heavy twin-cannon gunship",      3000,  350, 0.28f, 2, 4, false, { 235, 135,  40, 255 }, { 175, 180, 195, 255 } },
    { "PHANTOM", "Stealth ship, starts shielded",  7000,  450, 0.18f, 2, 3, true,  { 140,  70, 220, 255 }, {  90, 230, 255, 255 } },
    { "NOVA",    "Legendary triple-gun flagship",  15000, 480, 0.15f, 3, 4, true,  { 250, 215,  70, 255 }, { 255, 255, 255, 255 } },
};

static const char *RANK_NAME[NUM_RANKS] = { "BRONZE", "SILVER", "GOLD", "PLATINUM", "DIAMOND" };
static const int RANK_MIN[NUM_RANKS] = { 0, 5000, 15000, 40000, 100000 };
static const Color RANK_COL[NUM_RANKS] = {
    { 205, 127, 50, 255 }, { 195, 200, 215, 255 }, { 255, 205, 50, 255 },
    { 120, 225, 215, 255 }, { 90, 190, 255, 255 }
};

static const int ENEMY_HP[5]    = { 1, 1, 2, 2, 3 };
static const int ENEMY_SCORE[5] = { 10, 20, 30, 40, 50 };
static const Color ENEMY_COL[5] = {
    { 255, 200, 0, 255 }, { 190, 90, 255, 255 }, { 80, 255, 120, 255 },
    { 80, 200, 255, 255 }, { 255, 70, 70, 255 }
};

static const char *REWARD_NAME[R_COUNT] = {
    "EXTRA LIFE", "RAPID FIRE", "MULTI SHOT", "SHIELD", "ENGINE BOOST", "SCORE BONUS"
};
static const char *REWARD_DESC[R_COUNT] = {
    "+1 life (max 5)", "Shoot faster", "+1 gun (max 4)", "Absorbs one hit", "Move faster", "+300 points"
};
static const Color REWARD_COL[R_COUNT] = {
    { 255, 80, 90, 255 }, { 255, 160, 40, 255 }, { 255, 230, 70, 255 },
    { 90, 200, 255, 255 }, { 90, 240, 120, 255 }, { 255, 205, 50, 255 }
};

static const float NEB_X[3] = { 150, 620, 400 };
static const float NEB_Y[3] = { 0, 200, 400 };
static const float NEB_R[3] = { 170, 210, 150 };
static const Color NEB_COL[3] = { { 120, 40, 200, 255 }, { 30, 90, 200, 255 }, { 200, 40, 120, 255 } };

// ---------------------------------------------------------------- small helpers

static void Tri(Vector2 a, Vector2 b, Vector2 c, Color col) {   // works for any vertex order
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0) { Vector2 t = b; b = c; c = t; }
    DrawTriangle(a, b, c, col);
}

static Color Shade(Color c, float k) {
    float r = c.r * k, g = c.g * k, b = c.b * k;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return (Color){ (unsigned char)r, (unsigned char)g, (unsigned char)b, c.a };
}

static void TextS(const char *t, int x, int y, int size, Color c) {
    DrawText(t, x + 2, y + 2, size, Fade(BLACK, 0.6f));
    DrawText(t, x, y, size, c);
}

static void TextC(const char *t, int cx, int y, int size, Color c) {   // centered on cx
    TextS(t, cx - MeasureText(t, size) / 2, y, size, c);
}

static void CenterText(const char *t, int y, int size, Color c) { TextC(t, W / 2, y, size, c); }

static void Panel(Rectangle r, Color border) {
    DrawRectangleRec(r, Fade((Color){ 8, 12, 36, 255 }, 0.84f));
    DrawRectangleLinesEx(r, 2, border);
    DrawRectangle((int)r.x + 2, (int)r.y + 2, (int)r.width - 4, 3, Fade(border, 0.5f));
}

static void Bar(float x, float y, float w, float h, float frac, Color col) {
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    DrawRectangle((int)x, (int)y, (int)w, (int)h, (Color){ 25, 28, 55, 255 });
    DrawRectangle((int)x, (int)y, (int)(w * frac), (int)h, col);
    DrawRectangle((int)x, (int)y, (int)(w * frac), (int)(h / 2), Fade(WHITE, 0.18f));
    DrawRectangleLines((int)x, (int)y, (int)w, (int)h, Fade(WHITE, 0.45f));
}

static void DrawCoin(float cx, float cy, float r) {
    DrawCircleV(V2(cx, cy), r, (Color){ 190, 130, 0, 255 });
    DrawCircleV(V2(cx, cy), r * 0.84f, GOLD);
    DrawCircleV(V2(cx, cy), r * 0.55f, (Color){ 255, 236, 130, 255 });
    DrawCircleV(V2(cx - r * 0.3f, cy - r * 0.3f), r * 0.2f, Fade(WHITE, 0.8f));
}

static void SetMsg(Game *g, const char *text, bool good) {
    snprintf(g->msg, sizeof g->msg, "%s", text);
    g->msgT = 2.2f;
    g->msgGood = good;
}

// ---------------------------------------------------------------- ranks

static int RankOf(int total) {
    int r = 0;
    for (int i = 0; i < NUM_RANKS; i++) if (total >= RANK_MIN[i]) r = i;
    return r;
}

static void DrawRankBadge(int rank, float cx, float cy, float r, bool dim) {
    Color c = RANK_COL[rank];
    Vector2 p = V2(cx, cy);
    if (rank == NUM_RANKS - 1) {   // diamond
        DrawPoly(p, 4, r * 1.2f, 0, Shade(c, 0.55f));
        DrawPoly(p, 4, r * 1.0f, 0, c);
        Tri(V2(cx - r * 0.7f, cy), V2(cx, cy - r * 0.95f), V2(cx, cy), Fade(WHITE, 0.45f));
        Tri(V2(cx, cy - r * 0.95f), V2(cx + r * 0.7f, cy), V2(cx, cy), Fade(WHITE, 0.15f));
        Tri(V2(cx - r * 0.7f, cy), V2(cx, cy + r * 0.95f), V2(cx, cy), Fade(BLACK, 0.2f));
    } else {
        DrawPoly(p, 6, r, 0, Shade(c, 0.5f));
        DrawPoly(p, 6, r * 0.84f, 0, c);
        DrawPoly(p, 6, r * 0.56f, 0, Shade(c, 0.72f));
        const char tx[2] = { RANK_NAME[rank][0], 0 };
        int fs = (int)(r * 0.9f);
        if (fs < 8) fs = 8;
        DrawText(tx, (int)cx - MeasureText(tx, fs) / 2, (int)cy - fs / 2, fs, WHITE);
    }
    if (dim) DrawPoly(p, rank == NUM_RANKS - 1 ? 4 : 6, r * 1.2f, 0, Fade(BLACK, 0.6f));
}

static void DrawRankLadder(float cx, float y, int current) {
    for (int i = 0; i < NUM_RANKS; i++) {
        float x = cx + (i - 2) * 46;
        if (i == current) {
            DrawCircleV(V2(x, y), 26, Fade(RANK_COL[i], 0.18f));
            DrawRankBadge(i, x, y, 19, false);
        } else {
            DrawRankBadge(i, x, y, 13, i > current);
        }
    }
}

static void DrawRankProgress(float x, float y, float w, int total) {
    int rank = RankOf(total);
    if (rank < NUM_RANKS - 1) {
        int lo = RANK_MIN[rank], hi = RANK_MIN[rank + 1];
        Bar(x, y, w, 14, (float)(total - lo) / (float)(hi - lo), RANK_COL[rank]);
        DrawText(TextFormat("%d / %d  to %s", total, hi, RANK_NAME[rank + 1]), (int)x, (int)y + 18, 14, LIGHTGRAY);
    } else {
        Bar(x, y, w, 14, 1.0f, RANK_COL[rank]);
        DrawText(TextFormat("%d  -  MAX RANK", total), (int)x, (int)y + 18, 14, LIGHTGRAY);
    }
}

// ---------------------------------------------------------------- save / load

static void SavePath(char *out, size_t n, const char *name) {
    snprintf(out, n, "save_%s.txt", name);
}

static void ProfileDefaults(Profile *p, const char *name) {
    memset(p, 0, sizeof *p);
    strncpy(p->name, name, MAX_NAME);
    p->name[MAX_NAME] = 0;
    p->owned[0] = 1;
    for (int i = 0; i < NUM_SHIPS; i++) p->level[i] = 1;
}

static bool SaveExists(const char *name) {
    char path[64];
    SavePath(path, sizeof path, name);
    FILE *f = fopen(path, "r");
    if (!f) return false;
    fclose(f);
    return true;
}

static void SaveProfile(const Profile *p) {
    char path[64];
    SavePath(path, sizeof path, p->name);
    FILE *f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "name %s\n", p->name);
    fprintf(f, "rank %s\n", RANK_NAME[RankOf(p->totalScore)]);
    fprintf(f, "coins %d\n", p->coins);
    fprintf(f, "total_score %d\n", p->totalScore);
    fprintf(f, "best_score %d\n", p->bestScore);
    fprintf(f, "best_round %d\n", p->bestRound);
    fprintf(f, "runs %d\n", p->runs);
    fprintf(f, "bosses_defeated %d\n", p->bosses);
    fprintf(f, "selected_ship %d\n", p->selected);
    fprintf(f, "owned");
    for (int i = 0; i < NUM_SHIPS; i++) fprintf(f, " %d", p->owned[i]);
    fprintf(f, "\nlevels");
    for (int i = 0; i < NUM_SHIPS; i++) fprintf(f, " %d", p->level[i]);
    fprintf(f, "\n");
    fclose(f);
}

static bool LoadProfile(Profile *p, const char *name) {
    ProfileDefaults(p, name);
    char path[64];
    SavePath(path, sizeof path, name);
    FILE *f = fopen(path, "r");
    if (!f) return false;

    char key[48];
    while (fscanf(f, "%47s", key) == 1) {
        if (!strcmp(key, "coins")) { if (fscanf(f, "%d", &p->coins) != 1) break; }
        else if (!strcmp(key, "total_score")) { if (fscanf(f, "%d", &p->totalScore) != 1) break; }
        else if (!strcmp(key, "best_score")) { if (fscanf(f, "%d", &p->bestScore) != 1) break; }
        else if (!strcmp(key, "best_round")) { if (fscanf(f, "%d", &p->bestRound) != 1) break; }
        else if (!strcmp(key, "runs")) { if (fscanf(f, "%d", &p->runs) != 1) break; }
        else if (!strcmp(key, "bosses_defeated")) { if (fscanf(f, "%d", &p->bosses) != 1) break; }
        else if (!strcmp(key, "selected_ship")) { if (fscanf(f, "%d", &p->selected) != 1) break; }
        else if (!strcmp(key, "owned")) {
            for (int i = 0; i < NUM_SHIPS; i++) if (fscanf(f, "%d", &p->owned[i]) != 1) break;
        } else if (!strcmp(key, "levels")) {
            for (int i = 0; i < NUM_SHIPS; i++) if (fscanf(f, "%d", &p->level[i]) != 1) break;
        } else {
            char skip[64];   // name / rank / unknown keys
            if (fscanf(f, "%63s", skip) != 1) break;
        }
    }
    fclose(f);

    // sanitize
    if (p->coins < 0) p->coins = 0;
    p->owned[0] = 1;
    for (int i = 0; i < NUM_SHIPS; i++) {
        if (p->level[i] < 1) p->level[i] = 1;
        if (p->level[i] > MAX_LEVEL) p->level[i] = MAX_LEVEL;
    }
    if (p->selected < 0 || p->selected >= NUM_SHIPS || !p->owned[p->selected]) p->selected = 0;
    return true;
}

// ---------------------------------------------------------------- ship stats

static float ShipSpeed(int t, int lv)   { return SHIPS[t].speed * (1.0f + 0.06f * (lv - 1)); }
static float ShipDelay(int t, int lv)   { return SHIPS[t].delay * (1.0f - 0.07f * (lv - 1)); }
static int   ShipLives(int t, int lv)   { return SHIPS[t].lives + (lv >= 3 ? 1 : 0); }
static int   ShipDamage(int lv)         { return 1 + (lv >= 5 ? 1 : 0); }
static int   UpgradeCost(int t, int lv) { return (200 + 150 * t) * lv; }

// ---------------------------------------------------------------- particles

static void SpawnParticle(Game *g, Vector2 pos, Vector2 vel, float life, float size, Color col) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &g->parts[i];
        if (!p->active) {
            p->active = true;
            p->pos = pos;
            p->vel = vel;
            p->life = life;
            p->maxLife = life;
            p->size = size;
            p->col = col;
            return;
        }
    }
}

static void Explosion(Game *g, Vector2 pos, Color col, int n, float power) {
    SpawnParticle(g, pos, V2(0, 0), 0.16f, power * 0.12f, col);   // flash
    for (int i = 0; i < n; i++) {
        float a = GetRandomValue(0, 359) * DEG2RAD;
        float sp = power * (0.25f + GetRandomValue(0, 100) / 100.0f);
        SpawnParticle(g, pos, V2(cosf(a) * sp, sinf(a) * sp),
                      0.35f + GetRandomValue(0, 60) / 100.0f,
                      2.0f + GetRandomValue(0, 30) / 10.0f,
                      (i % 4 == 0) ? WHITE : col);
    }
}

static void UpdateParticles(Game *g, float dt) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &g->parts[i];
        if (!p->active) continue;
        p->life -= dt;
        if (p->life <= 0) { p->active = false; continue; }
        p->pos.x += p->vel.x * dt;
        p->pos.y += p->vel.y * dt;
        float drag = 1.0f - 2.2f * dt;
        if (drag < 0) drag = 0;
        p->vel.x *= drag;
        p->vel.y *= drag;
    }
}

static void DrawParticles(const Game *g) {
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < MAX_PARTICLES; i++) {
        const Particle *p = &g->parts[i];
        if (!p->active) continue;
        float k = p->life / p->maxLife;
        DrawCircleV(p->pos, p->size * (0.4f + 0.6f * k), Fade(p->col, k));
        DrawCircleV(p->pos, p->size * 2.0f * k, Fade(p->col, 0.22f * k));
    }
    EndBlendMode();
}

// ---------------------------------------------------------------- background

static void InitStars(Game *g) {
    for (int i = 0; i < MAX_STARS; i++)
        g->stars[i] = (Star){ GetRandomValue(0, W), GetRandomValue(0, H), 0.2f + GetRandomValue(0, 80) / 100.0f };
}

static void UpdateBackground(Game *g, float dt) {
    for (int i = 0; i < MAX_STARS; i++) {
        g->stars[i].y += (15 + g->stars[i].z * 110) * dt;
        if (g->stars[i].y > H) { g->stars[i].y = 0; g->stars[i].x = GetRandomValue(0, W); }
    }
}

static void DrawBackground(const Game *g) {
    DrawRectangleGradientV(0, 0, W, H, (Color){ 3, 3, 20, 255 }, (Color){ 16, 8, 42, 255 });

    BeginBlendMode(BLEND_ADDITIVE);
    for (int n = 0; n < 3; n++) {
        float ny = fmodf(NEB_Y[n] + g->time * (5 + n * 2), H + 500) - 250;
        for (int k = 0; k < 6; k++)
            DrawCircleV(V2(NEB_X[n], ny), NEB_R[n] * (1.0f - k * 0.14f), Fade(NEB_COL[n], 0.035f));
    }
    EndBlendMode();

    for (int i = 0; i < MAX_STARS; i++) {
        const Star *s = &g->stars[i];
        float tw = 0.8f + 0.2f * sinf(g->time * 3 + i);
        Color c = (i % 5 == 0) ? (Color){ 170, 200, 255, 255 } : RAYWHITE;
        if (s->z < 0.5f) DrawPixelV(V2(s->x, s->y), Fade(c, (0.3f + s->z) * tw));
        else DrawCircleV(V2(s->x, s->y), 0.6f + s->z, Fade(c, (0.4f + 0.6f * s->z) * tw));
    }
}

// ---------------------------------------------------------------- ships

#define PT(x, y) ((Vector2){ cx + (x) * s, cy + (y) * s })
#define RC(x, y, w, h) ((Rectangle){ cx + (x) * s, cy + (y) * s, (w) * s, (h) * s })

static void DrawShip(int type, float cx, float cy, float s, float t) {
    const ShipDef *d = &SHIPS[type];
    Color c1 = d->c1, c2 = d->c2;
    Color dk = Shade(c1, 0.55f), lt = Shade(c1, 1.3f);
    float fl = sinf(t * 40) * 3;
    Color cockpit = (Color){ 120, 210, 255, 255 };

    switch (type) {
    case 0: // FALCON
        Tri(PT(-8, 18), PT(8, 18), PT(0, 34 + fl), ORANGE);
        Tri(PT(-4, 18), PT(4, 18), PT(0, 26 + fl), YELLOW);
        Tri(PT(-6, -6), PT(-33, 20), PT(-6, 18), dk);
        Tri(PT(6, -6), PT(33, 20), PT(6, 18), dk);
        Tri(PT(-6, 2), PT(-26, 18), PT(-6, 16), c1);
        Tri(PT(6, 2), PT(26, 18), PT(6, 16), c1);
        DrawRectangleRec(RC(-31, 6, 4, 14), GRAY);
        DrawRectangleRec(RC(27, 6, 4, 14), GRAY);
        Tri(PT(0, -30), PT(-12, 18), PT(12, 18), c1);
        Tri(PT(0, -30), PT(-12, 18), PT(0, 18), lt);
        Tri(PT(0, -20), PT(-4, 14), PT(4, 14), c2);
        DrawCircleV(PT(0, -4), 5.5f * s, cockpit);
        DrawCircleV(PT(-1.5f, -5.5f), 2.2f * s, WHITE);
        break;

    case 1: // VIPER
        Tri(PT(-6, 18), PT(-1, 18), PT(-3.5f, 32 + fl), ORANGE);
        Tri(PT(1, 18), PT(6, 18), PT(3.5f, 32 + fl), ORANGE);
        Tri(PT(-4, -10), PT(-36, 26), PT(-4, 14), dk);
        Tri(PT(4, -10), PT(36, 26), PT(4, 14), dk);
        Tri(PT(-4, -4), PT(-29, 23), PT(-4, 12), c1);
        Tri(PT(4, -4), PT(29, 23), PT(4, 12), c1);
        Tri(PT(-36, 26), PT(-32, 6), PT(-27, 22), c2);
        Tri(PT(36, 26), PT(32, 6), PT(27, 22), c2);
        Tri(PT(0, -32), PT(-8, 20), PT(8, 20), c1);
        Tri(PT(0, -32), PT(-8, 20), PT(0, 20), lt);
        Tri(PT(0, -22), PT(-2.5f, 16), PT(2.5f, 16), c2);
        DrawEllipse((int)cx, (int)(cy - 8 * s), 3.2f * s, 8 * s, cockpit);
        break;

    case 2: // TITAN
        Tri(PT(-12, 18), PT(-4, 18), PT(-8, 32 + fl), ORANGE);
        Tri(PT(4, 18), PT(12, 18), PT(8, 32 + fl), ORANGE);
        Tri(PT(-10, -8), PT(-35, 10), PT(-10, 18), dk);
        Tri(PT(-35, 10), PT(-35, 22), PT(-10, 18), dk);
        Tri(PT(10, -8), PT(35, 10), PT(10, 18), dk);
        Tri(PT(35, 10), PT(35, 22), PT(10, 18), dk);
        DrawRectangleRec(RC(-31, -10, 7, 28), GRAY);
        DrawRectangleRec(RC(24, -10, 7, 28), GRAY);
        DrawRectangleRec(RC(-30, -17, 5, 8), LIGHTGRAY);
        DrawRectangleRec(RC(25, -17, 5, 8), LIGHTGRAY);
        DrawRectangleRec(RC(-12, -16, 24, 36), c1);
        DrawRectangleRec(RC(-12, -16, 8, 36), lt);
        Tri(PT(-12, -16), PT(0, -32), PT(12, -16), c1);
        DrawRectangleRec(RC(-4, -12, 8, 28), c2);
        DrawEllipse((int)cx, (int)(cy - 6 * s), 5 * s, 8 * s, cockpit);
        break;

    case 3: // PHANTOM
        Tri(PT(-7, 8), PT(7, 8), PT(0, 28 + fl), c2);
        Tri(PT(-3, 8), PT(3, 8), PT(0, 20 + fl), WHITE);
        Tri(PT(0, -32), PT(-36, 22), PT(0, 8), dk);
        Tri(PT(0, -32), PT(36, 22), PT(0, 8), dk);
        Tri(PT(0, -26), PT(-24, 16), PT(0, 5), c1);
        Tri(PT(0, -26), PT(24, 16), PT(0, 5), c1);
        Tri(PT(0, -32), PT(-5, 8), PT(5, 8), lt);
        DrawLineEx(PT(0, -32), PT(-36, 22), 1.6f * s, c2);
        DrawLineEx(PT(0, -32), PT(36, 22), 1.6f * s, c2);
        DrawCircleV(PT(0, -6), 7 * s, Fade(c2, 0.35f));
        DrawCircleV(PT(0, -6), 4.5f * s, c2);
        DrawCircleV(PT(0, -6), 2.2f * s, WHITE);
        break;

    default: // NOVA
        Tri(PT(-6, 18), PT(6, 18), PT(0, 38 + fl), c2);
        Tri(PT(-14, 14), PT(-8, 14), PT(-11, 28 + fl), ORANGE);
        Tri(PT(8, 14), PT(14, 14), PT(11, 28 + fl), ORANGE);
        Tri(PT(-6, -12), PT(-37, 8), PT(-8, 22), Shade(c1, 0.7f));
        Tri(PT(6, -12), PT(37, 8), PT(8, 22), Shade(c1, 0.7f));
        Tri(PT(-37, 8), PT(-32, -18), PT(-22, 2), ORANGE);
        Tri(PT(37, 8), PT(32, -18), PT(22, 2), ORANGE);
        Tri(PT(-5, -6), PT(-27, 10), PT(-6, 18), c1);
        Tri(PT(5, -6), PT(27, 10), PT(6, 18), c1);
        Tri(PT(0, -34), PT(-10, 20), PT(10, 20), c2);
        Tri(PT(0, -34), PT(-10, 20), PT(0, 20), Shade(c2, 0.82f));
        Tri(PT(0, -26), PT(-3, 16), PT(3, 16), c1);
        DrawPoly(PT(0, -2), 4, 8 * s, 0, Fade(SKYBLUE, 0.4f));
        DrawPoly(PT(0, -2), 4, 5.5f * s, 0, SKYBLUE);
        DrawPoly(PT(0, -2), 4, 2.5f * s, 0, WHITE);
        break;
    }
}

#undef PT
#undef RC

static void DrawPlayer(const Game *g) {
    if (g->invuln > 0 && ((int)(g->invuln * 12) % 2 == 0)) return;   // blink after a hit
    float cx = g->player.x + g->player.width / 2;
    float cy = g->player.y + g->player.height / 2;
    DrawShip(g->prof.selected, cx, cy, 0.85f, g->time);
    if (g->shield) {
        float pulse = 0.5f + 0.5f * sinf(g->time * 6);
        DrawCircleV(V2(cx, cy), 40, Fade(SKYBLUE, 0.08f + 0.06f * pulse));
        DrawCircleLines((int)cx, (int)cy, 40, Fade(SKYBLUE, 0.9f));
        DrawCircleLines((int)cx, (int)cy, 38, Fade(SKYBLUE, 0.4f));
    }
}

// ---------------------------------------------------------------- enemies & boss

static void DrawEnemy(const Enemy *e, float t) {
    float cx = e->rect.x + e->rect.width / 2;
    float cy = e->rect.y + e->rect.height / 2 + sinf(t * 3 + e->phase) * 2.0f;
    Vector2 c = V2(cx, cy);
    float flap = sinf(t * 12 + e->phase) * 4;

    DrawCircleV(c, 30, Fade(ENEMY_COL[e->type], 0.06f));
    DrawCircleV(c, 23, Fade(ENEMY_COL[e->type], 0.08f));

    switch (e->type) {
    case 0: // Chick
        Tri(V2(cx - 12, cy - 2), V2(cx - 28, cy - 10 + flap), V2(cx - 22, cy + 8), (Color){ 255, 140, 0, 255 });
        Tri(V2(cx + 12, cy - 2), V2(cx + 28, cy - 10 + flap), V2(cx + 22, cy + 8), (Color){ 255, 140, 0, 255 });
        Tri(V2(cx - 12, cy), V2(cx - 22, cy - 4 + flap), V2(cx - 19, cy + 6), GOLD);
        Tri(V2(cx + 12, cy), V2(cx + 22, cy - 4 + flap), V2(cx + 19, cy + 6), GOLD);
        DrawCircleV(V2(cx, cy + 3), 16, (Color){ 215, 150, 0, 255 });
        DrawCircleV(c, 16, GOLD);
        DrawCircleV(V2(cx - 5, cy - 8), 6, Fade(WHITE, 0.35f));
        Tri(V2(cx - 5, cy - 14), V2(cx - 2, cy - 23), V2(cx + 1, cy - 14), RED);
        Tri(V2(cx + 1, cy - 14), V2(cx + 4, cy - 24), V2(cx + 7, cy - 14), RED);
        DrawCircleV(V2(cx - 6, cy - 3), 4.5f, WHITE);
        DrawCircleV(V2(cx + 6, cy - 3), 4.5f, WHITE);
        DrawCircleV(V2(cx - 6, cy - 2), 2.2f, BLACK);
        DrawCircleV(V2(cx + 6, cy - 2), 2.2f, BLACK);
        Tri(V2(cx - 4, cy + 3), V2(cx + 4, cy + 3), V2(cx, cy + 11), ORANGE);
        break;

    case 1: // Bat
        Tri(V2(cx - 6, cy - 4), V2(cx - 28, cy - 12 + flap), V2(cx - 20, cy + 10), (Color){ 140, 60, 220, 255 });
        Tri(V2(cx + 6, cy - 4), V2(cx + 28, cy - 12 + flap), V2(cx + 20, cy + 10), (Color){ 140, 60, 220, 255 });
        Tri(V2(cx - 6, cy - 4), V2(cx - 28, cy - 12 + flap), V2(cx - 14, cy + 2), (Color){ 195, 120, 255, 255 });
        Tri(V2(cx + 6, cy - 4), V2(cx + 28, cy - 12 + flap), V2(cx + 14, cy + 2), (Color){ 195, 120, 255, 255 });
        DrawCircleV(c, 11, (Color){ 70, 20, 110, 255 });
        DrawCircleV(V2(cx - 3, cy - 5), 5, Fade(WHITE, 0.15f));
        Tri(V2(cx - 9, cy - 8), V2(cx - 5, cy - 19), V2(cx - 1, cy - 9), (Color){ 70, 20, 110, 255 });
        Tri(V2(cx + 9, cy - 8), V2(cx + 5, cy - 19), V2(cx + 1, cy - 9), (Color){ 70, 20, 110, 255 });
        DrawCircleV(V2(cx - 4, cy - 2), 3, (Color){ 255, 60, 60, 255 });
        DrawCircleV(V2(cx + 4, cy - 2), 3, (Color){ 255, 60, 60, 255 });
        DrawCircleV(V2(cx - 4, cy - 2), 1.2f, WHITE);
        DrawCircleV(V2(cx + 4, cy - 2), 1.2f, WHITE);
        Tri(V2(cx - 4, cy + 4), V2(cx - 1, cy + 4), V2(cx - 2.5f, cy + 10), WHITE);
        Tri(V2(cx + 1, cy + 4), V2(cx + 4, cy + 4), V2(cx + 2.5f, cy + 10), WHITE);
        break;

    case 2: // Crystal
        DrawPoly(c, 4, 22, 0, (Color){ 20, 120, 50, 255 });
        DrawPoly(c, 4, 18, 0, LIME);
        Tri(V2(cx, cy - 18), V2(cx - 18, cy), V2(cx, cy), Fade(WHITE, 0.3f));
        Tri(V2(cx, cy + 18), V2(cx + 18, cy), V2(cx, cy), Fade(BLACK, 0.2f));
        DrawPoly(c, 4, 10, 0, DARKGREEN);
        DrawCircleV(c, 6, WHITE);
        DrawCircleV(V2(cx + sinf(t * 2 + e->phase) * 2, cy), 3, BLACK);
        break;

    case 3: // UFO
        DrawCircleV(V2(cx, cy - 4), 11, Fade(SKYBLUE, 0.9f));
        DrawCircleV(V2(cx - 3, cy - 8), 3, Fade(WHITE, 0.6f));
        DrawCircleV(V2(cx, cy - 5), 4, GREEN);
        DrawEllipse((int)cx, (int)cy + 5, 24, 9, (Color){ 30, 80, 180, 255 });
        DrawEllipse((int)cx, (int)cy + 3, 24, 8, (Color){ 70, 140, 235, 255 });
        for (int i = 0; i < 3; i++) {
            Color lc = (((int)(t * 6) + i) % 3 == 0) ? YELLOW : (Color){ 255, 140, 0, 255 };
            DrawCircleV(V2(cx - 12 + i * 12, cy + 5), 2.5f, lc);
        }
        break;

    default: // Spiky mine
        for (int k = 0; k < 8; k++) {
            float a = t * 0.8f + k * (PI / 4);
            Vector2 tip = V2(cx + cosf(a) * 26, cy + sinf(a) * 26);
            Vector2 b1 = V2(cx + cosf(a - 0.3f) * 13, cy + sinf(a - 0.3f) * 13);
            Vector2 b2 = V2(cx + cosf(a + 0.3f) * 13, cy + sinf(a + 0.3f) * 13);
            Tri(tip, b1, b2, (Color){ 210, 50, 50, 255 });
        }
        DrawCircleV(c, 15, MAROON);
        DrawCircleV(c, 11, RED);
        DrawCircleV(V2(cx - 4, cy - 5), 4, Fade(WHITE, 0.3f));
        DrawCircleV(c, 6, YELLOW);
        DrawCircleV(c, 3, BLACK);
        break;
    }

    if (e->flash > 0) {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleV(c, 24, Fade(WHITE, 0.6f));
        EndBlendMode();
    }
    if (e->hp > 1)
        for (int i = 0; i < e->hp; i++)
            DrawRectangle((int)(cx - e->hp * 4 + i * 8), (int)(e->rect.y + e->rect.height + 3), 6, 3, WHITE);
}

static void DrawBoss(const Boss *b, float t, float playerX) {
    float cx = b->rect.x + b->rect.width / 2;
    float cy = b->rect.y + b->rect.height / 2;
    bool flash = b->hitFlash > 0;
    Color body = flash ? WHITE : (Color){ 115, 45, 160, 255 };
    Color dark = flash ? LIGHTGRAY : (Color){ 60, 20, 90, 255 };
    Color mid  = flash ? WHITE : (Color){ 150, 80, 200, 255 };
    float flap = sinf(t * 6) * 8;

    DrawCircleV(V2(cx, cy), 120, Fade((Color){ 160, 60, 255, 255 }, 0.05f));
    DrawCircleV(V2(cx, cy), 95, Fade((Color){ 160, 60, 255, 255 }, 0.06f));

    // wings
    Tri(V2(cx - 40, cy - 10), V2(cx - 92, cy - 42 + flap), V2(cx - 70, cy + 32), dark);
    Tri(V2(cx + 40, cy - 10), V2(cx + 92, cy - 42 + flap), V2(cx + 70, cy + 32), dark);
    Tri(V2(cx - 40, cy - 6), V2(cx - 80, cy - 30 + flap), V2(cx - 62, cy + 22), mid);
    Tri(V2(cx + 40, cy - 6), V2(cx + 80, cy - 30 + flap), V2(cx + 62, cy + 22), mid);
    // cannons
    for (int i = -1; i <= 1; i++) {
        DrawRectangle((int)(cx + i * 55 - 6), (int)(cy + 24), 12, 26, GRAY);
        DrawRectangle((int)(cx + i * 55 - 4), (int)(cy + 44), 8, 8, (Color){ 255, 140, 40, 255 });
    }
    // body
    DrawEllipse((int)cx, (int)cy, 72, 40, dark);
    DrawEllipse((int)cx, (int)cy, 66, 34, body);
    DrawEllipse((int)cx, (int)(cy - 8), 52, 18, Fade(WHITE, 0.12f));
    // crown
    for (int i = -1; i <= 1; i++)
        Tri(V2(cx + i * 22 - 8, cy - 28), V2(cx + i * 22, cy - 48), V2(cx + i * 22 + 8, cy - 28), GOLD);
    // eyes (pupils follow the player)
    float look = (playerX - cx) / 60.0f;
    if (look > 1) look = 1;
    if (look < -1) look = -1;
    for (int i = -1; i <= 1; i += 2) {
        DrawCircleV(V2(cx + i * 24, cy - 6), 13, WHITE);
        DrawCircleV(V2(cx + i * 24 + look * 5, cy - 3), 6.5f, RED);
        DrawCircleV(V2(cx + i * 24 + look * 5, cy - 3), 3, BLACK);
    }
    // mouth + teeth
    DrawRectangle((int)cx - 30, (int)cy + 14, 60, 10, BLACK);
    for (int i = 0; i < 6; i++)
        Tri(V2(cx - 28 + i * 10, cy + 14), V2(cx - 18 + i * 10, cy + 14), V2(cx - 23 + i * 10, cy + 22), WHITE);
}

// ---------------------------------------------------------------- reward icons

static void DrawRewardIcon(Reward r, float cx, float cy, Color col) {
    switch (r) {
    case R_LIFE:
        DrawCircleV(V2(cx - 9, cy - 6), 10, col);
        DrawCircleV(V2(cx + 9, cy - 6), 10, col);
        Tri(V2(cx - 18, cy - 1), V2(cx + 18, cy - 1), V2(cx, cy + 20), col);
        DrawCircleV(V2(cx - 10, cy - 9), 3, Fade(WHITE, 0.6f));
        break;
    case R_FIRE:
        Tri(V2(cx + 5, cy - 22), V2(cx - 11, cy + 3), V2(cx + 1, cy + 3), col);
        Tri(V2(cx - 5, cy + 22), V2(cx + 11, cy - 4), V2(cx - 1, cy - 4), col);
        break;
    case R_MULTI:
        for (int i = -1; i <= 1; i++) {
            DrawRectangle((int)cx + i * 14 - 3, (int)cy - 6, 6, 24, col);
            Tri(V2(cx + i * 14 - 3, cy - 6), V2(cx + i * 14, cy - 18), V2(cx + i * 14 + 3, cy - 6), WHITE);
        }
        break;
    case R_SHIELD:
        DrawPoly(V2(cx, cy), 6, 22, 0, Fade(col, 0.35f));
        DrawCircleLines((int)cx, (int)cy, 22, col);
        DrawCircleLines((int)cx, (int)cy, 17, Fade(col, 0.6f));
        Tri(V2(cx - 9, cy - 8), V2(cx + 9, cy - 8), V2(cx, cy + 12), col);
        break;
    case R_SPEED:
        Tri(V2(cx - 16, cy - 2), V2(cx, cy - 18), V2(cx + 16, cy - 2), col);
        Tri(V2(cx - 16, cy + 14), V2(cx, cy - 2), V2(cx + 16, cy + 14), Fade(col, 0.7f));
        break;
    default:
        DrawCoin(cx, cy, 20);
        break;
    }
}

// ---------------------------------------------------------------- game setup

static void NewGame(Game *g) {
    const Profile *p = &g->prof;
    int t = p->selected, lv = p->level[t];
    g->player = (Rectangle){ W / 2 - 25, H - 80, 50, 40 };
    g->playerSpeed = ShipSpeed(t, lv);
    g->fireDelay = ShipDelay(t, lv);
    g->shots = SHIPS[t].shots;
    g->lives = ShipLives(t, lv);
    g->damage = ShipDamage(lv);
    g->shield = SHIPS[t].shield;
    g->cooldown = 0;
    g->invuln = 0;
    g->score = 0;
    g->round = 1;
    g->paidScore = 0;
    g->paidCoins = 0;
    g->runCounted = false;
    g->rankUp = -1;
    g->shake = 0;
    for (int i = 0; i < MAX_PARTICLES; i++) g->parts[i].active = false;
}

static void ClearBullets(Bullet *b) {
    for (int i = 0; i < MAX_BULLETS; i++) b[i].active = false;
}

static void StartRound(Game *g) {
    ClearBullets(g->pBullets);
    ClearBullets(g->eBullets);
    g->player.x = W / 2 - g->player.width / 2;
    g->bossRound = (g->round % BOSS_EVERY == 0);
    g->banner = 2.0f;
    g->clearT = -1;
    g->dir = 1;
    g->speed = 70 + (g->round - 1) * 8;
    if (g->speed > 200) g->speed = 200;
    g->enemyShootT = 1.5f;

    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++) {
            Enemy *e = &g->enemies[r][c];
            e->rect = (Rectangle){ 98 + c * 80, 85 + r * 48, 44, 36 };
            e->type = r;
            e->hp = ENEMY_HP[r];
            e->alive = !g->bossRound;
            e->flash = 0;
            e->phase = r * 0.7f + c * 0.4f;
        }

    if (g->bossRound) {
        g->boss.rect = (Rectangle){ W / 2 - 90, 100, 180, 100 };
        g->boss.maxhp = 60 + (g->round / BOSS_EVERY - 1) * 40;
        g->boss.hp = g->boss.maxhp;
        g->boss.dir = 1;
        g->boss.shootT = 1.0f;
        g->boss.hitFlash = 0;
    }
}

static void BankProgress(Game *g, bool finishRun) {
    Profile *p = &g->prof;
    int oldRank = RankOf(p->totalScore);
    int dScore = g->score - g->paidScore;
    int dCoins = g->score / 4 - g->paidCoins;
    if (dScore > 0) { p->totalScore += dScore; g->paidScore = g->score; }
    if (dCoins > 0) { p->coins += dCoins; g->paidCoins += dCoins; }
    if (g->score > p->bestScore) p->bestScore = g->score;
    if (g->round > p->bestRound) p->bestRound = g->round;
    if (finishRun && !g->runCounted) { p->runs++; g->runCounted = true; }
    int newRank = RankOf(p->totalScore);
    if (newRank > oldRank) g->rankUp = newRank;
    SaveProfile(p);
}

static void EndRun(Game *g) {
    g->state = STATE_GAMEOVER;
    float cx = g->player.x + g->player.width / 2, cy = g->player.y + g->player.height / 2;
    Explosion(g, V2(cx, cy), ORANGE, 50, 320);
    Explosion(g, V2(cx, cy), SKYBLUE, 30, 220);
    g->shake = 14;
    BankProgress(g, true);
}

// ---------------------------------------------------------------- rewards

static bool RewardAvailable(const Game *g, Reward r) {
    switch (r) {
        case R_LIFE:   return g->lives < 5;
        case R_FIRE:   return g->fireDelay > 0.081f;
        case R_MULTI:  return g->shots < 4;
        case R_SHIELD: return !g->shield;
        case R_SPEED:  return g->playerSpeed < 650;
        default:       return true;
    }
}

static void RollRewards(Game *g) {
    int n = 0;
    for (int tries = 0; tries < 200 && n < 3; tries++) {
        Reward r = (Reward)GetRandomValue(0, R_COUNT - 1);
        if (!RewardAvailable(g, r)) continue;
        bool dup = false;
        for (int i = 0; i < n; i++) if (g->options[i] == r) dup = true;
        if (!dup) g->options[n++] = r;
    }
    while (n < 3) g->options[n++] = R_BONUS;
}

static void ApplyReward(Game *g, Reward r) {
    switch (r) {
        case R_LIFE:   g->lives++; break;
        case R_FIRE:   g->fireDelay *= 0.8f; if (g->fireDelay < 0.08f) g->fireDelay = 0.08f; break;
        case R_MULTI:  g->shots++; break;
        case R_SHIELD: g->shield = true; break;
        case R_SPEED:  g->playerSpeed += 60; break;
        case R_BONUS:  g->score += 300; break;
        default: break;
    }
}

static Rectangle CardRect(int i) {
    return (Rectangle){ 40 + i * 250, 220, 220, 200 };
}

// ---------------------------------------------------------------- gameplay update

static void FireBullet(Bullet *arr, Vector2 pos, Vector2 vel) {
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (!arr[i].active) {
            arr[i].active = true;
            arr[i].pos = pos;
            arr[i].vel = vel;
            return;
        }
    }
}

static void MoveBullets(Bullet *arr, float dt) {
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (!arr[i].active) continue;
        arr[i].pos.x += arr[i].vel.x * dt;
        arr[i].pos.y += arr[i].vel.y * dt;
        if (arr[i].pos.y < -20 || arr[i].pos.y > H + 20 ||
            arr[i].pos.x < -20 || arr[i].pos.x > W + 20) arr[i].active = false;
    }
}

static int CountAlive(const Game *g) {
    int n = 0;
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++)
            if (g->enemies[r][c].alive) n++;
    return n;
}

static void HurtPlayer(Game *g) {
    float cx = g->player.x + g->player.width / 2, cy = g->player.y + g->player.height / 2;
    if (g->shield) {
        g->shield = false;
        g->invuln = 1.0f;
        Explosion(g, V2(cx, cy), SKYBLUE, 24, 240);
        g->shake = fmaxf(g->shake, 5);
    } else {
        g->lives--;
        g->invuln = 2.0f;
        Explosion(g, V2(cx, cy), ORANGE, 26, 260);
        g->shake = fmaxf(g->shake, 9);
        if (g->lives <= 0) EndRun(g);
    }
}

static void UpdatePlay(Game *g, float dt) {
    // Player movement
    if (IsKeyDown(KEY_LEFT)  || IsKeyDown(KEY_A)) g->player.x -= g->playerSpeed * dt;
    if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) g->player.x += g->playerSpeed * dt;
    if (g->player.x < 0) g->player.x = 0;
    if (g->player.x > W - g->player.width) g->player.x = W - g->player.width;

    if (g->invuln > 0) g->invuln -= dt;
    if (g->banner > 0) g->banner -= dt;
    if (g->boss.hitFlash > 0) g->boss.hitFlash -= dt;
    bool frozen = g->banner > 0;   // enemies wait while the round banner shows

    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++)
            if (g->enemies[r][c].flash > 0) g->enemies[r][c].flash -= dt;

    float pcx = g->player.x + g->player.width / 2;

    // Engine trail
    if (GetRandomValue(0, 100) < 70)
        SpawnParticle(g, V2(pcx + GetRandomValue(-4, 4), g->player.y + g->player.height + 6),
                      V2(GetRandomValue(-15, 15), 120 + GetRandomValue(0, 60)),
                      0.35f, 3.0f, SHIPS[g->prof.selected].c2);

    // Shooting
    g->cooldown -= dt;
    if (IsKeyDown(KEY_SPACE) && g->cooldown <= 0) {
        for (int s = 0; s < g->shots; s++) {
            float off = (s - (g->shots - 1) / 2.0f) * 16.0f;
            FireBullet(g->pBullets, V2(pcx + off, g->player.y), V2(0, -620));
        }
        g->cooldown = g->fireDelay;
    }

    MoveBullets(g->pBullets, dt);
    MoveBullets(g->eBullets, dt);

    // ---- Normal round: enemy formation
    if (!g->bossRound && !frozen) {
        bool hitEdge = false;
        for (int r = 0; r < ROWS; r++)
            for (int c = 0; c < COLS; c++) {
                Enemy *e = &g->enemies[r][c];
                if (!e->alive) continue;
                e->rect.x += g->dir * g->speed * dt;
                if ((g->dir > 0 && e->rect.x + e->rect.width > W) ||
                    (g->dir < 0 && e->rect.x < 0)) hitEdge = true;
            }
        if (hitEdge) {
            g->dir = -g->dir;
            for (int r = 0; r < ROWS; r++)
                for (int c = 0; c < COLS; c++)
                    g->enemies[r][c].rect.y += 20;
        }

        // Enemies shoot
        g->enemyShootT -= dt;
        if (g->enemyShootT <= 0) {
            for (int tries = 0; tries < 40; tries++) {
                int r = GetRandomValue(0, ROWS - 1), c = GetRandomValue(0, COLS - 1);
                Enemy *e = &g->enemies[r][c];
                if (e->alive) {
                    float spd = 220 + g->round * 8;
                    if (spd > 380) spd = 380;
                    FireBullet(g->eBullets,
                               V2(e->rect.x + e->rect.width / 2, e->rect.y + e->rect.height),
                               V2(0, spd));
                    break;
                }
            }
            g->enemyShootT = fmaxf(0.3f, 1.1f - 0.06f * g->round);
        }

        // Lose: an enemy reaches the player
        for (int r = 0; r < ROWS; r++)
            for (int c = 0; c < COLS; c++)
                if (g->enemies[r][c].alive &&
                    g->enemies[r][c].rect.y + g->enemies[r][c].rect.height >= g->player.y) {
                    EndRun(g);
                    return;
                }
    }

    // ---- Boss round
    if (g->bossRound && !frozen && g->boss.hp > 0) {
        Boss *b = &g->boss;
        b->rect.x += b->dir * 140 * dt;
        if (b->rect.x < 0) { b->rect.x = 0; b->dir = 1; }
        if (b->rect.x + b->rect.width > W) { b->rect.x = W - b->rect.width; b->dir = -1; }

        b->shootT -= dt;
        if (b->shootT <= 0) {
            bool angry = b->hp < b->maxhp / 2;
            int n = angry ? 7 : 5;
            for (int i = 0; i < n; i++) {
                float a = (i - (n - 1) / 2.0f) * 18.0f * DEG2RAD;
                FireBullet(g->eBullets,
                           V2(b->rect.x + b->rect.width / 2, b->rect.y + b->rect.height - 10),
                           V2(sinf(a) * 260, cosf(a) * 260));
            }
            b->shootT = angry ? 0.9f : 1.4f;
        }
    }

    // ---- Player bullets vs enemies / boss
    for (int i = 0; i < MAX_BULLETS; i++) {
        Bullet *b = &g->pBullets[i];
        if (!b->active) continue;

        if (g->bossRound) {
            if (g->boss.hp > 0 && CheckCollisionPointRec(b->pos, g->boss.rect)) {
                b->active = false;
                g->boss.hp -= g->damage;
                g->boss.hitFlash = 0.08f;
                g->score += 2;
                Explosion(g, b->pos, (Color){ 210, 130, 255, 255 }, 4, 150);
                if (g->boss.hp < 0) g->boss.hp = 0;
            }
        } else {
            bool hit = false;
            for (int r = 0; r < ROWS && !hit; r++)
                for (int c = 0; c < COLS && !hit; c++) {
                    Enemy *e = &g->enemies[r][c];
                    if (e->alive && CheckCollisionPointRec(b->pos, e->rect)) {
                        hit = true;
                        b->active = false;
                        e->hp -= g->damage;
                        e->flash = 0.1f;
                        Vector2 ec = V2(e->rect.x + e->rect.width / 2, e->rect.y + e->rect.height / 2);
                        if (e->hp <= 0) {
                            e->alive = false;
                            g->score += ENEMY_SCORE[e->type];
                            Explosion(g, ec, ENEMY_COL[e->type], 22, 240);
                            g->shake = fmaxf(g->shake, 3);
                        } else {
                            Explosion(g, b->pos, ENEMY_COL[e->type], 4, 130);
                        }
                    }
                }
        }
    }

    // ---- Enemy bullets vs player
    Rectangle hb = { g->player.x + 10, g->player.y + 6, g->player.width - 20, g->player.height - 8 };
    for (int i = 0; i < MAX_BULLETS; i++) {
        Bullet *b = &g->eBullets[i];
        if (b->active && CheckCollisionPointRec(b->pos, hb)) {
            b->active = false;
            if (g->invuln <= 0) {
                HurtPlayer(g);
                if (g->state == STATE_GAMEOVER) return;
            }
        }
    }

    // ---- Round cleared -> short celebration -> reward screen
    bool cleared = g->bossRound ? (g->boss.hp <= 0) : (CountAlive(g) == 0);
    if (cleared) {
        if (g->clearT < 0) {
            g->clearT = g->bossRound ? 1.8f : 0.8f;
            if (g->bossRound) {
                g->prof.bosses++;
                for (int k = 0; k < 14; k++) {
                    Vector2 p = V2(g->boss.rect.x + GetRandomValue(0, (int)g->boss.rect.width),
                                   g->boss.rect.y + GetRandomValue(0, (int)g->boss.rect.height));
                    Explosion(g, p, (k % 2) ? ORANGE : (Color){ 200, 110, 255, 255 }, 26, 300);
                }
                g->shake = 16;
            }
        }
        g->clearT -= dt;
        if (g->clearT <= 0) {
            g->score += g->round * 100 + (g->bossRound ? 500 : 0);
            BankProgress(g, false);
            RollRewards(g);
            ClearBullets(g->pBullets);
            ClearBullets(g->eBullets);
            g->state = STATE_REWARD;
        }
    }
}

// ---------------------------------------------------------------- drawing: world & HUD

static void DrawWorld(const Game *g) {
    if (g->bossRound) {
        if (g->boss.hp > 0) DrawBoss(&g->boss, g->time, g->player.x + g->player.width / 2);
    } else {
        for (int r = 0; r < ROWS; r++)
            for (int c = 0; c < COLS; c++)
                if (g->enemies[r][c].alive) DrawEnemy(&g->enemies[r][c], g->time);
    }

    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (g->pBullets[i].active) {
            Vector2 p = g->pBullets[i].pos;
            DrawCircleV(V2(p.x, p.y + 6), 9, Fade(ORANGE, 0.25f));
            DrawRectangle((int)p.x - 3, (int)p.y, 6, 14, Fade(ORANGE, 0.7f));
            DrawRectangle((int)p.x - 1, (int)p.y + 1, 2, 12, WHITE);
        }
        if (g->eBullets[i].active) {
            Vector2 p = g->eBullets[i].pos;
            float pulse = 4.0f + sinf(g->time * 20 + i) * 1.0f;
            DrawCircleV(p, pulse + 6, Fade(RED, 0.25f));
            DrawCircleV(p, pulse, Fade(ORANGE, 0.9f));
            DrawCircleV(p, pulse * 0.5f, WHITE);
        }
    }
    EndBlendMode();

    if (g->state != STATE_GAMEOVER) DrawPlayer(g);
    DrawParticles(g);
}

static void DrawHUD(const Game *g) {
    DrawRectangle(0, 0, W, 44, Fade(BLACK, 0.45f));
    DrawRectangle(0, 44, W, 1, Fade(WHITE, 0.15f));

    DrawText("SCORE", 12, 5, 12, GRAY);
    DrawText(TextFormat("%d", g->score), 12, 19, 22, WHITE);
    TextC("ROUND", W / 2, 5, 12, GRAY);
    TextC(TextFormat("%d", g->round), W / 2, 19, 22, SKYBLUE);

    for (int i = 0; i < g->lives; i++)
        DrawShip(g->prof.selected, W - 28 - i * 32, 24, 0.32f, 0);

    // pilot + rank (left), run coins (right)
    int rank = RankOf(g->prof.totalScore);
    DrawRankBadge(rank, 20, 62, 10, false);
    DrawText(g->prof.name, 36, 55, 16, LIGHTGRAY);
    DrawCoin(W - 20, 62, 8);
    const char *ct = TextFormat("+%d", g->score / 4);
    DrawText(ct, W - 34 - MeasureText(ct, 16), 55, 16, GOLD);
    if (g->shield) DrawText("SHIELD", W - 84, 74, 14, SKYBLUE);

    if (g->bossRound && g->boss.hp > 0) {
        DrawText("BOSS", W / 2 - 180, 52, 14, (Color){ 255, 120, 120, 255 });
        Bar(W / 2 - 140, 54, 320, 12, (float)g->boss.hp / (float)g->boss.maxhp, (Color){ 220, 50, 70, 255 });
    }
}

// ---------------------------------------------------------------- drawing: screens

static void DrawNameScreen(const Game *g) {
    CenterText("SPACEWAR", 70, 84, GOLD);
    Rectangle box = { 200, 230, 400, 230 };
    Panel(box, (Color){ 90, 120, 220, 255 });
    CenterText("ENTER YOUR PILOT NAME", 250, 24, WHITE);

    Rectangle in = { 250, 300, 300, 48 };
    DrawRectangleRec(in, (Color){ 12, 16, 44, 255 });
    DrawRectangleLinesEx(in, 2, SKYBLUE);
    bool blink = ((int)(g->time * 2)) % 2 == 0;
    const char *txt = TextFormat("%s%s", g->input, blink ? "_" : "");
    DrawText(txt, (int)in.x + 12, (int)in.y + 11, 28, WHITE);

    if (g->inputLen == 0) CenterText("Letters, numbers, _ and -  (max 12)", 366, 16, GRAY);
    else if (SaveExists(g->input)) CenterText("Welcome back! Your progress will be loaded.", 366, 18, GREEN);
    else CenterText("New pilot - a save file will be created.", 366, 18, LIGHTGRAY);

    CenterText("[ENTER] Confirm      [ESC] Quit", 410, 18, GOLD);
}

static void DrawTitle(const Game *g) {
    const Profile *p = &g->prof;
    int rank = RankOf(p->totalScore);

    TextC("SPACEWAR", W / 2 + 3, 28, 84, (Color){ 160, 80, 0, 255 });
    TextC("SPACEWAR", W / 2, 24, 84, GOLD);
    DrawRectangle(W / 2 - 150, 108, 300, 3, Fade(GOLD, 0.6f));

    DrawShip(p->selected, W / 2, 250 + sinf(g->time * 2) * 8, 1.9f, g->time);
    TextC(SHIPS[p->selected].name, W / 2, 330, 20, SHIPS[p->selected].c1);

    // pilot card
    Rectangle pc = { 16, 140, 250, 280 };
    Panel(pc, RANK_COL[rank]);
    DrawText("PILOT", 30, 152, 14, GRAY);
    DrawText(p->name, 30, 168, 28, WHITE);
    DrawRankLadder(pc.x + pc.width / 2, 232, rank);
    TextC(RANK_NAME[rank], (int)(pc.x + pc.width / 2), 262, 22, RANK_COL[rank]);
    DrawRankProgress(30, 292, 220, p->totalScore);
    DrawCoin(40, 345, 9);
    DrawText(TextFormat("%d", p->coins), 56, 337, 18, GOLD);
    DrawText(TextFormat("Best %d  |  Round %d", p->bestScore, p->bestRound), 30, 362, 14, LIGHTGRAY);
    DrawText(TextFormat("Runs %d  |  Bosses %d", p->runs, p->bosses), 30, 382, 14, LIGHTGRAY);

    // controls card
    Rectangle cc = { 534, 140, 250, 280 };
    Panel(cc, (Color){ 90, 120, 220, 255 });
    DrawText("CONTROLS", 548, 152, 14, GRAY);
    static const char *keys[5] = { "A D / ARROWS", "SPACE", "P", "1 / 2 / 3", "H  N  ESC" };
    static const char *desc[5] = { "Move your ship", "Fire weapons", "Pause / resume", "Pick round reward", "Hangar / Pilot / Quit" };
    for (int i = 0; i < 5; i++) {
        DrawText(keys[i], 548, 180 + i * 46, 18, GOLD);
        DrawText(desc[i], 548, 202 + i * 46, 15, LIGHTGRAY);
    }

    // menu
    Panel((Rectangle){ 120, 440, 560, 130 }, (Color){ 90, 120, 220, 255 });
    if (((int)(g->time * 2)) % 2 == 0) CenterText("[ENTER]  START GAME", 458, 36, WHITE);
    else CenterText("[ENTER]  START GAME", 458, 36, GOLD);
    CenterText("[H] Hangar    [N] Change Pilot    [ESC] Quit", 512, 18, LIGHTGRAY);
    CenterText("Every run earns coins - spend them on ships & upgrades", 540, 15, GRAY);
}

static void HangarStat(const char *label, float x, float y, float frac, const char *val, Color col) {
    DrawText(label, (int)x, (int)y, 18, LIGHTGRAY);
    Bar(x + 130, y + 2, 220, 16, frac, col);
    DrawText(val, (int)x + 365, (int)y, 18, WHITE);
}

static void DrawHangar(const Game *g) {
    const Profile *p = &g->prof;
    int sel = g->hangarSel;
    const ShipDef *d = &SHIPS[sel];
    int lv = p->owned[sel] ? p->level[sel] : 1;

    CenterText("HANGAR", 10, 44, GOLD);
    DrawCoin(W - 140, 32, 12);
    DrawText(TextFormat("%d", p->coins), W - 120, 20, 26, GOLD);

    // ship cards
    for (int i = 0; i < NUM_SHIPS; i++) {
        Rectangle r = { 10 + i * 158, 70, 148, 130 };
        bool isSel = (i == sel);
        Panel(r, isSel ? SHIPS[i].c1 : (Color){ 60, 70, 110, 255 });
        if (isSel) DrawRectangleLinesEx(r, 4, SHIPS[i].c1);
        DrawShip(i, r.x + 74, r.y + 52, 1.0f, g->time);
        if (!p->owned[i]) DrawRectangleRec((Rectangle){ r.x + 2, r.y + 6, r.width - 4, r.height - 8 }, Fade(BLACK, 0.5f));
        TextC(SHIPS[i].name, (int)(r.x + 74), (int)r.y + 92, 18, WHITE);
        if (p->selected == i) TextC("EQUIPPED", (int)(r.x + 74), (int)r.y + 112, 14, GREEN);
        else if (p->owned[i]) TextC(TextFormat("LEVEL %d", p->level[i]), (int)(r.x + 74), (int)r.y + 112, 14, SKYBLUE);
        else {
            const char *pr = TextFormat("%d", SHIPS[i].price);
            int w = MeasureText(pr, 14);
            DrawCoin(r.x + 74 - w / 2 - 10, r.y + 119, 7);
            DrawText(pr, (int)(r.x + 74 - w / 2 + 2), (int)r.y + 112, 14, GOLD);
        }
    }

    // preview
    Rectangle pv = { 10, 215, 250, 375 };
    Panel(pv, d->c1);
    DrawEllipse(135, 525, 85, 14, Fade(d->c1, 0.25f));
    DrawShip(sel, 135, 400, 2.6f, g->time);
    if (!p->owned[sel]) TextC("LOCKED", 135, 545, 22, RED);
    else if (p->selected == sel) TextC("EQUIPPED", 135, 545, 22, GREEN);

    // details
    Rectangle dp = { 270, 215, 520, 375 };
    Panel(dp, d->c1);
    DrawText(d->name, 290, 228, 34, d->c1);
    DrawText(d->desc, 290, 268, 18, LIGHTGRAY);
    if (g->msgT > 0) {
        int mw = MeasureText(g->msg, 18);
        TextS(g->msg, 770 - mw, 236, 18, g->msgGood ? GREEN : RED);
    }

    DrawText("LEVEL", 290, 296, 16, GRAY);
    for (int i = 0; i < MAX_LEVEL; i++)
        DrawRectangle(360 + i * 28, 298, 24, 12, (p->owned[sel] && i < lv) ? d->c1 : (Color){ 40, 44, 80, 255 });

    float spd = ShipSpeed(sel, lv), dly = ShipDelay(sel, lv);
    HangarStat("SPEED",     290, 326, spd / 700.0f, TextFormat("%d", (int)spd), (Color){ 90, 200, 255, 255 });
    HangarStat("FIRE RATE", 290, 356, (1.0f / dly) / 10.0f, TextFormat("%.1f/s", 1.0f / dly), (Color){ 255, 170, 60, 255 });
    HangarStat("GUNS",      290, 386, d->shots / 4.0f, TextFormat("%d", d->shots), (Color){ 255, 230, 80, 255 });
    HangarStat("LIVES",     290, 416, ShipLives(sel, lv) / 6.0f, TextFormat("%d", ShipLives(sel, lv)), (Color){ 255, 90, 100, 255 });
    HangarStat("DAMAGE",    290, 446, ShipDamage(lv) / 2.0f, TextFormat("%dx", ShipDamage(lv)), (Color){ 200, 110, 255, 255 });

    DrawText(d->shield ? "Starts every run with a shield" : "Lv3: +1 life     Lv5: 2x damage", 290, 478, 15, d->shield ? SKYBLUE : GRAY);

    // actions
    if (!p->owned[sel]) {
        bool can = p->coins >= d->price;
        const char *bt = "[ENTER]  Buy for";
        int bw = MeasureText(bt, 20);
        DrawText(bt, 290, 504, 20, can ? WHITE : RED);
        DrawCoin(290 + bw + 18, 514, 9);
        DrawText(TextFormat("%d", d->price), 290 + bw + 34, 504, 20, can ? GOLD : RED);
    } else {
        DrawText(p->selected == sel ? "[ENTER]  Equipped" : "[ENTER]  Equip this ship", 290, 504, 20, p->selected == sel ? GREEN : WHITE);
        if (p->level[sel] < MAX_LEVEL) {
            int cost = UpgradeCost(sel, p->level[sel]);
            bool can = p->coins >= cost;
            const char *ut = TextFormat("[U]  Upgrade to Lv%d  -", p->level[sel] + 1);
            int uw = MeasureText(ut, 20);
            DrawText(ut, 290, 530, 20, can ? WHITE : RED);
            DrawCoin(290 + uw + 18, 540, 9);
            DrawText(TextFormat("%d", cost), 290 + uw + 34, 530, 20, can ? GOLD : RED);
        } else {
            DrawText("MAX LEVEL", 290, 530, 20, GOLD);
        }
    }
    DrawText("LEFT / RIGHT browse     ESC back", 290, 562, 14, GRAY);
}

static void DrawRewardScreen(const Game *g) {
    DrawRectangle(0, 0, W, H, Fade(BLACK, 0.65f));
    CenterText(TextFormat("ROUND %d CLEARED!", g->round), 60, 44, GOLD);
    CenterText(TextFormat("Run coins: %d", g->score / 4), 112, 20, LIGHTGRAY);
    if (g->rankUp >= 0)
        CenterText(TextFormat("RANK UP!  %s", RANK_NAME[g->rankUp]), 142, 28, RANK_COL[g->rankUp]);
    CenterText("Choose a reward", 182, 24, WHITE);

    Vector2 m = GetMousePosition();
    for (int i = 0; i < 3; i++) {
        Rectangle r = CardRect(i);
        Color col = REWARD_COL[g->options[i]];
        bool hover = CheckCollisionPointRec(m, r);
        Panel(r, col);
        if (hover) DrawRectangleRec(r, Fade(col, 0.12f));
        DrawText(TextFormat("%d", i + 1), (int)r.x + 12, (int)r.y + 10, 30, col);
        DrawRewardIcon(g->options[i], r.x + r.width / 2, r.y + 75, col);
        TextC(REWARD_NAME[g->options[i]], (int)(r.x + r.width / 2), (int)r.y + 128, 24, col);
        TextC(REWARD_DESC[g->options[i]], (int)(r.x + r.width / 2), (int)r.y + 162, 18, WHITE);
    }
}

static void DrawPauseScreen(void) {
    static const char *keys[4] = { "A D / ARROWS", "SPACE", "P / ESC", "1 / 2 / 3" };
    static const char *desc[4] = { "Move", "Fire", "Resume", "Pick reward" };
    DrawRectangle(0, 0, W, H, Fade(BLACK, 0.7f));
    CenterText("PAUSED", 110, 70, GOLD);
    Panel((Rectangle){ 220, 210, 360, 140 }, (Color){ 90, 120, 220, 255 });
    for (int i = 0; i < 4; i++) {
        DrawText(keys[i], 250, 226 + i * 28, 18, GOLD);
        DrawText(desc[i], 420, 226 + i * 28, 18, LIGHTGRAY);
    }
    CenterText("[P] or [ESC]  Resume", 392, 24, WHITE);
    CenterText("[Q]  Quit to menu (progress is saved)", 440, 18, LIGHTGRAY);
}

static void DrawGameOver(const Game *g) {
    const Profile *p = &g->prof;
    int rank = RankOf(p->totalScore);
    DrawRectangle(0, 0, W, H, Fade(BLACK, 0.7f));
    Panel((Rectangle){ 130, 70, 540, 460 }, RANK_COL[rank]);
    CenterText("GAME OVER", 88, 56, RED);
    CenterText(TextFormat("Score %d     Round %d", g->score, g->round), 160, 26, WHITE);
    const char *coinTxt = TextFormat("+%d coins   (total %d)", g->paidCoins, p->coins);
    int coinW = MeasureText(coinTxt, 22) + 30;
    DrawCoin(W / 2 - coinW / 2 + 11, 214, 11);
    TextS(coinTxt, W / 2 - coinW / 2 + 30, 203, 22, GOLD);
    if (g->score >= p->bestScore && g->score > 0) CenterText("NEW BEST SCORE!", 240, 20, GREEN);

    DrawRankLadder(W / 2, 300, rank);
    CenterText(RANK_NAME[rank], 336, 24, RANK_COL[rank]);
    if (g->rankUp >= 0) CenterText("RANK UP!", 366, 26, GOLD);
    DrawRankProgress(250, 400, 300, p->totalScore);

    CenterText("[R] Play again     [M] Menu     [H] Hangar", 470, 20, WHITE);
}

// ---------------------------------------------------------------- main

static void StartRun(Game *g) {
    NewGame(g);
    StartRound(g);
    g->state = STATE_PLAY;
}

int main(void) {
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(W, H, "SpaceWar");
    SetExitKey(KEY_NULL);            // ESC is used by our menus
    SetTargetFPS(60);
    SetRandomSeed((unsigned int)time(NULL));

    InitStars(&game);
    game.state = STATE_NAME;
    game.clearT = -1;
    game.rankUp = -1;

    while (!game.quit && !WindowShouldClose()) {
        float dt = GetFrameTime();
        if (dt > 0.05f) dt = 0.05f;

        if (game.state != STATE_PAUSE) {
            game.time += dt;
            UpdateBackground(&game, dt);
            UpdateParticles(&game, dt);
            if (game.shake > 0) { game.shake -= 40 * dt; if (game.shake < 0) game.shake = 0; }
        }
        if (game.msgT > 0) game.msgT -= dt;

        // ---------- Update ----------
        switch (game.state) {
        case STATE_NAME: {
            int k;
            while ((k = GetCharPressed()) > 0) {
                bool ok = (k >= 'a' && k <= 'z') || (k >= 'A' && k <= 'Z') || (k >= '0' && k <= '9') || k == '_' || k == '-';
                if (ok && game.inputLen < MAX_NAME) {
                    game.input[game.inputLen++] = (char)k;
                    game.input[game.inputLen] = 0;
                }
            }
            if (IsKeyPressed(KEY_BACKSPACE) && game.inputLen > 0) game.input[--game.inputLen] = 0;
            if (IsKeyPressed(KEY_ENTER) && game.inputLen > 0) {
                if (!LoadProfile(&game.prof, game.input)) SaveProfile(&game.prof);   // new pilot -> create file
                game.hangarSel = game.prof.selected;
                game.state = STATE_TITLE;
            }
            if (IsKeyPressed(KEY_ESCAPE)) game.quit = true;
            break;
        }

        case STATE_TITLE:
            if (IsKeyPressed(KEY_ENTER)) StartRun(&game);
            if (IsKeyPressed(KEY_H)) { game.hangarSel = game.prof.selected; game.state = STATE_HANGAR; }
            if (IsKeyPressed(KEY_N)) {
                snprintf(game.input, sizeof game.input, "%s", game.prof.name);
                game.inputLen = (int)strlen(game.input);
                game.state = STATE_NAME;
            }
            if (IsKeyPressed(KEY_ESCAPE)) game.quit = true;
            break;

        case STATE_HANGAR: {
            Profile *p = &game.prof;
            if (IsKeyPressed(KEY_LEFT)  || IsKeyPressed(KEY_A)) game.hangarSel = (game.hangarSel + NUM_SHIPS - 1) % NUM_SHIPS;
            if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) game.hangarSel = (game.hangarSel + 1) % NUM_SHIPS;
            int i = game.hangarSel;
            if (IsKeyPressed(KEY_ENTER)) {
                if (p->owned[i]) {
                    p->selected = i;
                    SaveProfile(p);
                    SetMsg(&game, "Ship equipped", true);
                } else if (p->coins >= SHIPS[i].price) {
                    p->coins -= SHIPS[i].price;
                    p->owned[i] = 1;
                    p->selected = i;
                    SaveProfile(p);
                    SetMsg(&game, "Ship purchased and equipped!", true);
                } else {
                    SetMsg(&game, "Not enough coins", false);
                }
            }
            if (IsKeyPressed(KEY_U)) {
                if (!p->owned[i]) SetMsg(&game, "Buy this ship first", false);
                else if (p->level[i] >= MAX_LEVEL) SetMsg(&game, "Already at max level", false);
                else {
                    int cost = UpgradeCost(i, p->level[i]);
                    if (p->coins >= cost) {
                        p->coins -= cost;
                        p->level[i]++;
                        SaveProfile(p);
                        SetMsg(&game, "Upgraded!", true);
                    } else SetMsg(&game, "Not enough coins", false);
                }
            }
            if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE)) game.state = STATE_TITLE;
            break;
        }

        case STATE_PLAY:
            if (IsKeyPressed(KEY_P)) game.state = STATE_PAUSE;
            else UpdatePlay(&game, dt);
            break;

        case STATE_PAUSE:
            if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE)) game.state = STATE_PLAY;
            if (IsKeyPressed(KEY_Q)) {
                BankProgress(&game, true);
                game.state = STATE_TITLE;
            }
            break;

        case STATE_REWARD: {
            int pick = -1;
            if (IsKeyPressed(KEY_ONE))   pick = 0;
            if (IsKeyPressed(KEY_TWO))   pick = 1;
            if (IsKeyPressed(KEY_THREE)) pick = 2;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                for (int i = 0; i < 3; i++)
                    if (CheckCollisionPointRec(GetMousePosition(), CardRect(i))) pick = i;
            if (pick >= 0) {
                ApplyReward(&game, game.options[pick]);
                game.round++;
                game.rankUp = -1;
                StartRound(&game);
                game.state = STATE_PLAY;
            }
            break;
        }

        case STATE_GAMEOVER:
            if (IsKeyPressed(KEY_R)) StartRun(&game);
            if (IsKeyPressed(KEY_M)) game.state = STATE_TITLE;
            if (IsKeyPressed(KEY_H)) { game.hangarSel = game.prof.selected; game.state = STATE_HANGAR; }
            break;
        }

        // ---------- Draw ----------
        BeginDrawing();
        DrawBackground(&game);

        bool inRun = (game.state == STATE_PLAY || game.state == STATE_PAUSE ||
                      game.state == STATE_REWARD || game.state == STATE_GAMEOVER);
        if (inRun) {
            Camera2D cam = { 0 };
            cam.zoom = 1.0f;
            if (game.shake > 0)
                cam.offset = V2(GetRandomValue(-100, 100) / 100.0f * game.shake,
                                GetRandomValue(-100, 100) / 100.0f * game.shake);
            BeginMode2D(cam);
            DrawWorld(&game);
            EndMode2D();
            DrawHUD(&game);

            if (game.state == STATE_PLAY) {
                if (game.banner > 0) {
                    if (game.bossRound) CenterText("BOSS INCOMING!", H / 2 - 30, 56, RED);
                    else CenterText(TextFormat("ROUND %d", game.round), H / 2 - 30, 56, WHITE);
                }
                if (game.clearT > 0)
                    CenterText(game.bossRound ? "BOSS DEFEATED!" : "ROUND CLEARED!", H / 2 - 30, 50, GOLD);
            }
        }

        switch (game.state) {
            case STATE_NAME:     DrawNameScreen(&game); break;
            case STATE_TITLE:    DrawTitle(&game); break;
            case STATE_HANGAR:   DrawHangar(&game); break;
            case STATE_PAUSE:    DrawPauseScreen(); break;
            case STATE_REWARD:   DrawRewardScreen(&game); break;
            case STATE_GAMEOVER: DrawGameOver(&game); break;
            default: break;
        }
        EndDrawing();
    }

    // closing the window mid-run still banks the progress
    if (game.state == STATE_PLAY || game.state == STATE_PAUSE || game.state == STATE_REWARD)
        BankProgress(&game, true);

    CloseWindow();
    return 0;
}
