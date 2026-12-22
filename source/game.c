/* "Wishah" - chapter 1. Top-down stealth story. Original game. */
#include <math.h>
#include "game.h"
#include "text.h"
#define MW 30
#define MH 18
#define T 32
#define MAXG 6
#define MAXI 6

typedef struct { float x0, y0, x1, y1, t, a, x, y; } Guard;
typedef struct { float x, y; int on; } Item;
enum { TITLE, STORY, PLAY, CHOICE, CAUGHT, END };

/* # wall  H house  S stall  T tree */
static const char *town[MH] = {
"##############################",
"#............#...............#",
"#.HHH....T...#....SS....SS...#",
"#.HHH........................#",
"#.HHH...HH...#....SS....SS...#",
"#.......HH...#...............#",
"#..T.........####...####...###",
"#............................#",
"###..####..........T.........#",
"#.........#...HHH.......HHH..#",
"#..SS.....#...HHH...#...HHH..#",
"#.........#.........#........#",
"#..SS.....#....T....#...T....#",
"#.........#.........#........#",
"#....T..............#####..###",
"#.HH.......HHH...............#",
"#.HH.......HHH........T......#",
"##############################"};

static int state, after, mission, scarf, torn, prev, nq, qi, nitems, nguards, gotbox;
static int queue[6];
static float px, py, face, walk, tim, age = 8;
static Guard g[MAXG];
static Item it[MAXI];

static int solid(float x, float y) {
    int i = (int)floorf(x / T), j = (int)floorf(y / T);
    if (i < 0 || j < 0 || i >= MW || j >= MH) return 1;
    return town[j][i] != '.';
}
static int box_free(float x, float y) {
    return !solid(x - 9, y - 9) && !solid(x + 9, y - 9) && !solid(x - 9, y + 9) && !solid(x + 9, y + 9);
}
static int sees(float x0, float y0, float x1, float y1) {
    float dx = x1 - x0, dy = y1 - y0, d = sqrtf(dx * dx + dy * dy);
    for (float s = 8; s < d; s += 8) if (solid(x0 + dx * s / d, y0 + dy * s / d)) return 0;
    return 1;
}
static void guard(float x0, float y0, float x1, float y1) {
    Guard q = { x0 * T, y0 * T, x1 * T, y1 * T, 0, 0, x0 * T, y0 * T };
    g[nguards++] = q;
}
static void item(float x, float y) { Item q = { x * T, y * T, 1 }; it[nitems++] = q; }

static void start_mission(int m) {
    mission = m; nguards = nitems = gotbox = 0; state = PLAY;
    px = 4.5f * T; py = 7.5f * T; face = 0;
    if (m == 0) { guard(16.5f, 3.5f, 27.5f, 3.5f); item(20, 3.3f); }
    if (m == 1) { item(14.5f, 13.5f); item(27.5f, 12.5f); item(2.5f, 13.5f); }
    if (m == 2) {
        guard(16.5f, 3.5f, 27.5f, 3.5f); guard(15.5f, 7.5f, 27.5f, 7.5f); guard(1.5f, 11.5f, 8.5f, 11.5f);
        item(21, 3); item(27.5f, 1.5f); item(16.5f, 5.5f); item(6.5f, 10.5f); item(2.5f, 12.5f);
    }
    if (m == 3) {
        guard(16.5f, 3.5f, 27.5f, 3.5f); guard(22.5f, 1.5f, 22.5f, 7.5f); guard(11.5f, 7.5f, 24.5f, 7.5f);
        guard(11.5f, 9.5f, 11.5f, 15.5f); item(25.5f, 1.6f);
    }
}
/* story: show a list of lines, then do "then" */
static void story(int then, int a, int b, int c) {
    queue[0] = a; queue[1] = b; queue[2] = c;
    nq = c >= 0 ? 3 : b >= 0 ? 2 : 1; qi = 0; after = then; state = STORY;
}
static void advance(void) {
    switch (after) {
    case 0: start_mission(0); break;
    case 1: start_mission(1); break;
    case 3: age = 13; story(4, T_R1, T_R2, -1); break;
    case 4: start_mission(2); break;
    case 6: start_mission(3); break;
    case 8: state = CHOICE; break;
    case 9: story(10, T_E1, T_E2, -1); break;
    case 10: state = END; break;
    }
}
void game_init(void) { state = TITLE; scarf = torn = 0; age = 8; prev = 0; start_mission(0); state = TITLE; }

void game_update(const Input *in, float dt) {
    int keys = in->attack | in->throw_ << 1 | in->start << 2, hit = keys & ~prev;
    prev = keys; tim += dt;
    if (dt > 0.1f) dt = 0.1f;
    if (state == TITLE) { if (hit & 4) story(0, T_I1, T_I2, T_I3); return; }
    if (state == END) { if (hit & 4) game_init(); return; }
    if (state == STORY) { if (hit & 5) { if (++qi >= nq) advance(); } return; }
    if (state == CHOICE) {
        if (hit & 1) story(9, T_Y1, -1, -1);
        else if (hit & 2) { torn = 1; story(9, T_N1, -1, -1); }
        return;
    }
    if (state == CAUGHT) { if (hit & 5) start_mission(mission); return; }

    float sp = (in->sneak ? 60.f : 130.f) * dt, dx = in->lx, dy = -in->ly;
    float len = sqrtf(dx * dx + dy * dy);
    if (len > 1) { dx /= len; dy /= len; }
    if (box_free(px + dx * sp, py)) px += dx * sp;
    if (box_free(px, py + dy * sp)) py += dy * sp;
    if (len > 0.1f) { face = atan2f(dy, dx); walk += dt * (in->sneak ? 5 : 11); }

    for (int i = 0; i < nguards; i++) {
        Guard *q = &g[i];
        float ox = q->x, oy = q->y, L = hypotf(q->x1 - q->x0, q->y1 - q->y0);
        q->t += dt * 55 / L;
        float k = fmodf(q->t, 2); if (k > 1) k = 2 - k;
        q->x = q->x0 + (q->x1 - q->x0) * k; q->y = q->y0 + (q->y1 - q->y0) * k;
        if (q->x != ox || q->y != oy) q->a = atan2f(q->y - oy, q->x - ox);
        float ex = px - q->x, ey = py - q->y, d = hypotf(ex, ey);
        float look = (ex * cosf(q->a) + ey * sinf(q->a)) / (d + .001f);
        /* before stealing anything, walking around is innocent in mission 1 */
        int guilty = mission != 1;
        if (guilty && ((d < 120 && look > 0.8f) || d < 22) && sees(q->x, q->y, px, py)) state = CAUGHT;
    }
    int left = 0;
    for (int i = 0; i < nitems; i++) {
        if (it[i].on && hypotf(it[i].x - px, it[i].y - py) < 28) it[i].on = 0;
        left += it[i].on;
    }
    if (state != PLAY || left) return;
    if (mission == 0) story(1, T_A1, T_A2, T_A3);
    else if (mission == 1) { scarf = 1; story(3, T_S1, T_S2, -1); }
    else if (mission == 2) story(6, T_C1, T_C2, -1);
    else if (hypotf(px - 4.5f * T, py - 7.5f * T) < 30) story(8, T_D1, T_D2, -1);
    else gotbox = 1;
}

/* ---------- drawing ---------- */
static void rect(uint32_t *fb, int x, int y, int w, int h, uint32_t c) {
    for (int j = y < 0 ? 0 : y; j < y + h && j < H; j++)
        for (int i = x < 0 ? 0 : x; i < x + w && i < W; i++) fb[j * W + i] = c;
}
static void oval(uint32_t *fb, int cx, int cy, int rx, int ry, uint32_t c) {
    for (int y = -ry; y <= ry; y++) {
        int w = (int)(rx * sqrtf(1.f - (float)y * y / (ry * ry + .5f)));
        rect(fb, cx - w, cy + y, 2 * w + 1, 1, c);
    }
}
static void text(uint32_t *fb, int id, int y, uint32_t col) {
    const Txt *t = &texts[id];
    int x0 = (W - t->w) / 2, stride = (t->w + 1) / 2;
    for (int j = 0; j < t->h; j++) for (int i = 0; i < t->w; i++) {
        int a = t->a[j * stride + i / 2]; a = (i & 1) ? a & 15 : a >> 4;
        int X = x0 + i, Y = y + j;
        if (!a || X < 0 || X >= W || Y < 0 || Y >= H) continue;
        uint32_t d = fb[Y * W + X], r = 0;
        for (int s = 0; s < 24; s += 8)
            r |= ((((col >> s & 255) * a + (d >> s & 255) * (15 - a)) / 15) << s);
        fb[Y * W + X] = r;
    }
}
/* s = size; feet at (x,y) */
static void fox(uint32_t *fb, int x, int y, float s, int fr, float phase, int crouch) {
#define R(v) ((int)((v) * s + .5f))
    int step_ = (int)(sinf(phase) * 3 * s), d = fr >= 0 ? 1 : -1, c = crouch ? R(4) : 0;
    oval(fb, x, y, R(11), R(3), 0x202018);
    oval(fb, x - d * R(12), y - R(12) + c, R(9), R(5), 0xd86818);   /* tail */
    oval(fb, x - d * R(19), y - R(13) + c, R(4), R(3), 0xf4f0e8);
    rect(fb, x - R(6), y - R(10) + step_ / 2, R(5), R(10) - step_ / 2, 0x39507a); /* pants */
    rect(fb, x + R(1), y - R(10) - step_ / 2, R(5), R(10) + step_ / 2, 0x2f4468);
    rect(fb, x - R(7), y - R(23) + c, R(14), R(14), 0xe8e0c8);          /* shirt */
    oval(fb, x, y - R(31) + c, R(10), R(9), 0xe87820);              /* head */
    for (int k = 0; k < R(8); k++) {                                /* ears */
        rect(fb, x - R(9) + k / 3, y - R(38) + c - k, R(6) - k * 2 / 3, 1, k > R(5) ? 0x402010 : 0xe87820);
        rect(fb, x + R(3) + k / 3, y - R(38) + c - k, R(6) - k * 2 / 3, 1, k > R(5) ? 0x402010 : 0xe87820);
    }
    oval(fb, x + d * R(4), y - R(27) + c, R(8), R(4), 0xf4f0e8);    /* muzzle */
    oval(fb, x + d * R(12), y - R(28) + c, R(2), R(2), 0x181010);
    rect(fb, x + d * R(3) - 1, y - R(34) + c, R(2), R(3), 0x181010);
    rect(fb, x - d * R(4) - 1, y - R(34) + c, R(2), R(3), 0x181010);
    if (scarf) {
        rect(fb, x - R(8), y - R(23) + c, R(16), R(4), 0xc81828);
        int len = torn ? R(6) : R(13);
        rect(fb, d > 0 ? x - R(8) - len : x + R(8), y - R(22) + c + (int)(sinf(phase) * 2), len, R(3), 0xc81828);
    }
#undef R
}
static void person(uint32_t *fb, int x, int y, uint32_t body) { /* bear guard */
    oval(fb, x, y, 12, 3, 0x202018);
    rect(fb, x - 8, y - 9, 6, 9, 0x403028); rect(fb, x + 2, y - 9, 6, 9, 0x403028);
    rect(fb, x - 10, y - 26, 20, 18, body);
    oval(fb, x - 8, y - 40, 4, 4, 0x805030); oval(fb, x + 8, y - 40, 4, 4, 0x805030);
    oval(fb, x, y - 33, 11, 9, 0x8c5a34); oval(fb, x, y - 30, 5, 4, 0xc89868);
    rect(fb, x - 5, y - 36, 2, 3, 0x100800); rect(fb, x + 3, y - 36, 2, 3, 0x100800);
}
static void world(uint32_t *fb, int sneak) {
    int cx = (int)px - W / 2, cy = (int)py - H / 2;
    cx = cx < 0 ? 0 : cx > MW * T - W ? MW * T - W : cx;
    cy = cy < 0 ? 0 : cy > MH * T - H ? MH * T - H : cy;
    int night = mission == 3;
    for (int j = cy / T; j <= (cy + H) / T && j < MH; j++) for (int i = cx / T; i <= (cx + W) / T && i < MW; i++) {
        int x = i * T - cx, y = j * T - cy; char c = town[j][i];
        rect(fb, x, y, T, T, ((i + j) & 1) ? 0xb89868 : 0xb09060);
        rect(fb, x + (i * 7 + j * 3) % 26, y + (i * 5 + j * 11) % 26, 3, 2, 0x98784c);
        if (c == '#') { rect(fb, x, y, T, T, 0x8a5a44); for (int k = 0; k < 4; k++) {
            rect(fb, x, y + k * 8, T, 1, 0xc0a890); rect(fb, x + ((k & 1) ? 8 : 24), y + k * 8, 1, 8, 0xc0a890); } }
        if (c == 'H') { rect(fb, x, y, T, T, 0xa83c30); for (int k = 4; k < T; k += 8) rect(fb, x, y + k, T, 2, 0x842c24); }
        if (c == 'S') { rect(fb, x + 2, y + 12, T - 4, 18, 0x6c4424); for (int k = 0; k < T; k += 8)
            rect(fb, x + k, y + 2, 8, 11, (k & 8) ? 0xf0e8d8 : 0x2878a8); }
        if (c == 'T') { rect(fb, x + 13, y + 18, 6, 12, 0x5c3c1c); oval(fb, x + 16, y + 13, 14, 13, 0x3c7830); oval(fb, x + 12, y + 9, 6, 5, 0x58983c); }
    }
    for (int i = 0; i < nguards && mission != 1; i++) /* vision cones */
        for (float a = -0.6f; a <= 0.6f; a += 0.035f)
            for (float r = 16; r < 120; r += 6) {
                float x = g[i].x + cosf(g[i].a + a) * r, y = g[i].y + sinf(g[i].a + a) * r;
                if (solid(x, y)) break;
                rect(fb, (int)x - cx, (int)y - cy, 2, 2, 0xf8e040);
            }
    for (int i = 0; i < nitems; i++) if (it[i].on) {
        int x = (int)it[i].x - cx, y = (int)it[i].y - cy + (int)(sinf(tim * 4) * 2);
        if (mission == 0) { oval(fb, x, y, 10, 6, 0xd89838); rect(fb, x - 4, y - 3, 2, 5, 0xf8d080); rect(fb, x + 2, y - 3, 2, 5, 0xf8d080); }
        else if (mission == 1) { rect(fb, x - 8, y - 10, 16, 18, 0xf0ead8); rect(fb, x - 4, y - 13, 8, 4, 0xa89878); }
        else if (mission == 2) { oval(fb, x, y, 7, 7, 0xd02020); rect(fb, x, y - 11, 2, 5, 0x308020); }
        else { rect(fb, x - 11, y - 8, 22, 15, 0x70481c); rect(fb, x - 11, y - 3, 22, 3, 0xf0c030); }
    }
    if (mission == 3 && gotbox) oval(fb, (int)(4.5f * T) - cx, (int)(7.5f * T) - cy, 18, 8, 0x30d060);
    for (int i = 0; i < nguards; i++) person(fb, (int)g[i].x - cx, (int)g[i].y - cy + 10, mission >= 2 ? 0x304870 : 0xe0d8c8);
    fox(fb, (int)px - cx, (int)py - cy + 10, age < 10 ? 0.85f : 1.05f, cosf(face) >= 0 ? 1 : -1, walk, sneak);
    if (night) for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        uint32_t c = fb[y * W + x];
        fb[y * W + x] = ((c >> 1 & 0x7f0000) | (c >> 1 & 0x007f00) | (c & 0xff));
    }
    rect(fb, 0, 0, W, 30, 0x181420);
    text(fb, mission == 0 ? T_G1 : mission == 1 ? T_G2 : mission == 2 ? T_G3 : T_G4, 3, 0xffe8a0);
}
void game_render(uint32_t *fb) {
    if (state == PLAY || state == CAUGHT) {
        world(fb, 0);
        if (state == CAUGHT) { rect(fb, 0, 140, W, 90, 0x401018); text(fb, T_CAUGHT, 155, 0xffffff); text(fb, T_NEXT, 200, 0xffd060); }
        return;
    }
    for (int y = 0; y < H; y++) rect(fb, 0, y, W, 1, ((20 + y / 8) << 16) | ((14 + y / 14) << 8) | (36 + y / 10));
    fox(fb, state == TITLE ? 320 : 110, state == TITLE ? 245 : 270, 3.0f, 1, tim * 2, 0);
    if (state == TITLE) { text(fb, T_TITLE, 4, 0xe83040); text(fb, T_SUB, 262, 0xf0e0c0); text(fb, T_START, 300, 0xffd060); text(fb, T_HELP, 334, 0xa0a0b8); }
    else if (state == STORY) { rect(fb, 0, 286, W, 74, 0x100c18); text(fb, queue[qi], 296, 0xffffff); text(fb, T_NEXT, 334, 0xffd060); }
    else if (state == CHOICE) { text(fb, T_D2, 80, 0xffffff); rect(fb, 0, 290, W, 60, 0x100c18); text(fb, T_CH, 305, 0xffd060); }
    else { text(fb, T_E1, 40, 0xffffff); text(fb, T_E2, 300, 0xffd060); }
}
