/* "Last Night" - original first-person stealth survival game */
#include <math.h>
#include <string.h>
#include "game.h"
#define N 24
#define TS 64
#define MAXE 14
#define MAXI 16
#define PI 3.14159265f
enum { TITLE, PLAY, DEAD, CLEARED, WIN };
typedef struct { float x, y, a, alert, cool; int alive, chasing; } Enemy;
typedef struct { float x, y; int type; } Item; /* 1 med, 2 bottle, 3 fuse, 0 taken */

static const char *levels[3][N] = {
{"111111111111111111111111","1P.....1.......1.......1","1......1..M....1...F...1","1..22..1.......1.......1",
 "1..22..1...33..111..1111","1......1...33..........1","1..................E...1","1111..11.......222.....1",
 "1.........E....2.......1","1..B...........2...11111","1.......111............1","1..33...1F1.....E......1",
 "1..33...1.1............1","1.......1.....33...22..1","111..1111.....33...22..1","1.....................B1",
 "1..E.......1111........1","1..........1..1....E...1","1...222....1M.....111111","1...2......1111........1",
 "1...2..................1","1......B........222..F.1","1...............2.....X1","111111111111111111111111"},
{"111111111111111111111111","1P...2.......2........F1","1....2...E...2.........1","1....2.......2...3333..1",
 "1........3.......3..B..1","122..2222322222..3.....1","1.........3......3...E.1","1...E.....3...M..3.....1",
 "1.....11......2222..2221","1.....11...E...........1","1..B..............E....1","1111.11111..111111.....1",
 "1F...1.........1.......1","1....1....E....1...33..1","1.E..1.........1...33..1","1....1111..11111.......1",
 "1......................1","1..222......E....222...1","1..2M2...........2B2...1","1..2.2....3333...2.2...1",
 "1.........3F.......E...1","1....E....3............1","1......................X","111111111111111111111111"},
{"111111111111111111111111","1P.........1..........F1","1..33..33..1..E...22...1","1..33..33..1......22...1",
 "1.....E....1...........1","1..33..33..111..111..111","1..33..33......E.......1","1.........B........E...1",
 "111..111111..33333.....1","1..........1.3M..3.....1","1...E......1.3...3..1111","1..222.....1.........E.1",
 "1..2F2..E..1...........1","1..2.2.....1...222.....1","1..........1...2B2..E..1","1111..111111...........1",
 "1..................33..1","1...E....B....E....33..1","1.....222.........M....1","1..E..2M2....111.......1",
 "1.....2.2....1F1...E...1","1............1.1.......1","1....B.......E........X1","111111111111111111111111"}};

static uint8_t map[N][N];
static uint32_t tex[4][TS * TS];
static float zbuf[W];
static Enemy en[MAXE];
static Item it[MAXI];
static int ne, ni, state, level, hp = 100, bottles, fuses, need, light = 1, prev;
static float px, py, pa, btime, bx, by, bvx, bvy, noise_t, noise_x, noise_y, hurt, swing, tim, msg_t;
static const char *msg = "";

static unsigned rnd(unsigned x) { x = (x ^ 61) ^ (x >> 16); x *= 9; x ^= x >> 4; x *= 0x27d4eb2d; return x ^ (x >> 15); }
static uint32_t rgb(int r, int g, int b) {
    r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
    return (r << 16) | (g << 8) | b;
}
static uint32_t shade(uint32_t c, int s) { /* s: 0..256, fog tint */
    int r = ((c >> 16 & 255) * s + 8 * (256 - s)) >> 8, g = ((c >> 8 & 255) * s + 11 * (256 - s)) >> 8,
        b = ((c & 255) * s + 18 * (256 - s)) >> 8;
    return rgb(r, g, b);
}
static void make_textures(void) {
    for (int y = 0; y < TS; y++) for (int x = 0; x < TS; x++) {
        int i = y * TS + x, n = (int)(rnd(i) & 31) - 16, m = (int)(rnd((y / 4) * 91 + x / 4) & 31);
        int row = y / 16, bxk = (x + (row & 1) * 16) % 32;
        int mortar = (y % 16 < 2) || bxk < 2;
        tex[0][i] = mortar ? rgb(120 + n, 115 + n, 105 + n) : rgb(140 + n + m, 70 + n + m / 2, 55 + n);
        int crack = (rnd((x / 2) * 7 + (y / 8) * 131) & 63) == 0;
        tex[1][i] = crack ? rgb(50, 50, 52) : rgb(120 + n / 2 + m, 122 + n / 2 + m, 118 + n / 2 + m);
        if (y > 44 && m > 14) tex[1][i] = rgb(60 + n, 95 + n + m, 50 + n); /* moss */
        int plank = x % 16 < 2 || y % 32 < 2;
        tex[2][i] = plank ? rgb(45, 30, 18) : rgb(125 + n + (int)(rnd(x) & 31), 85 + n, 45 + n / 2);
        tex[3][i] = rgb(70 + n / 2, 68 + n / 2, 64 + n / 2 + m / 3); /* floor */
    }
}
static int solid(float x, float y) {
    int i = (int)x, j = (int)y;
    return i < 0 || j < 0 || i >= N || j >= N || map[j][i];
}
static void move(float *x, float *y, float dx, float dy) {
    const float r = 0.22f;
    float nx = *x + dx;
    if (!solid(nx + (dx > 0 ? r : -r), *y - r) && !solid(nx + (dx > 0 ? r : -r), *y + r)) *x = nx;
    float ny = *y + dy;
    if (!solid(*x - r, ny + (dy > 0 ? r : -r)) && !solid(*x + r, ny + (dy > 0 ? r : -r))) *y = ny;
}
static int sees(float x0, float y0, float x1, float y1) {
    float dx = x1 - x0, dy = y1 - y0, d = sqrtf(dx * dx + dy * dy);
    for (float t = 0.2f; t < d; t += 0.2f) if (solid(x0 + dx * t / d, y0 + dy * t / d)) return 0;
    return 1;
}
static void say(const char *m) { msg = m; msg_t = 2.5f; }
static void load(int l) {
    ne = ni = need = fuses = 0; btime = noise_t = hurt = swing = 0; hp = 100; bottles = 2; light = 1;
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
        char c = levels[l][y][x];
        map[y][x] = c >= '1' && c <= '3' ? c - '0' : 0;
        if (c == 'X') map[y][x] = 3;
        if (c == 'P') { px = x + .5f; py = y + .5f; pa = 0.6f; }
        if (c == 'E' && ne < MAXE) { Enemy e = {x + .5f, y + .5f, (rnd(x * 31 + y) % 628) / 100.f, 0, 0, 1, 0}; en[ne++] = e; }
        if ((c == 'M' || c == 'B' || c == 'F') && ni < MAXI) {
            Item o = {x + .5f, y + .5f, c == 'M' ? 1 : c == 'B' ? 2 : 3};
            it[ni++] = o; if (c == 'F') need++;
        }
    }
    say("GET THE FUSES THEN FIND THE EXIT");
}
void game_init(void) { make_textures(); state = TITLE; level = 0; load(0); }

static void find_exit(float *ex, float *ey) {
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++)
        if (levels[level][y][x] == 'X') { *ex = x + .5f; *ey = y + .5f; }
}
void game_update(const Input *in, float dt) {
    int keys = in->attack | in->throw_ << 1 | in->light << 2 | in->start << 3, hit = keys & ~prev;
    prev = keys; tim += dt;
    if (state != PLAY) {
        if (hit & 8) {
            if (state == CLEARED) level++;
            else if (state == WIN) { state = TITLE; level = 0; return; }
            load(level); state = PLAY;
        }
        return;
    }
    if (dt > 0.1f) dt = 0.1f;
    msg_t -= dt; hurt -= dt; swing -= dt; noise_t -= dt;
    if (hit & 4) light = !light;
    pa += in->rx * 2.8f * dt;
    float sp = (in->sneak ? 1.3f : 2.9f) * dt, c = cosf(pa), s = sinf(pa);
    move(&px, &py, (c * in->ly - s * in->lx) * sp, (s * in->ly + c * in->lx) * sp);
    float moving = fabsf(in->lx) + fabsf(in->ly);

    if ((hit & 2) && btime <= 0) {
        if (bottles) { bottles--; btime = 1.0f; bx = px; by = py; bvx = c * 6; bvy = s * 6; }
        else say("NO BOTTLES");
    }
    if (btime > 0) {
        btime -= dt;
        float nx = bx + bvx * dt, ny = by + bvy * dt;
        if (solid(nx, ny)) btime = 0; else { bx = nx; by = ny; }
        if (btime <= 0) { noise_x = bx; noise_y = by; noise_t = 5; say("THEY HEARD THE BOTTLE"); }
    }
    if ((hit & 1) && swing <= 0) {
        swing = 0.5f;
        for (int i = 0; i < ne; i++) {
            Enemy *e = &en[i];
            float dx = e->x - px, dy = e->y - py, d = sqrtf(dx * dx + dy * dy);
            if (!e->alive || d > 1.4f || (dx * c + dy * s) / (d + .001f) < 0.7f || !sees(px, py, e->x, e->y)) continue;
            if (!e->chasing) { e->alive = 0; say("SILENT TAKEDOWN"); }
            else { move(&e->x, &e->y, c * .8f, s * .8f); e->cool = 1.2f; say("PUSHED BACK - RUN"); }
            break;
        }
    }
    for (int i = 0; i < ne; i++) {
        Enemy *e = &en[i];
        if (!e->alive) continue;
        float dx = px - e->x, dy = py - e->y, d = sqrtf(dx * dx + dy * dy);
        float facing = (dx * cosf(e->a) + dy * sinf(e->a)) / (d + .001f);
        float range = (light ? 7.0f : 4.0f) * (in->sneak ? 0.6f : 1.0f);
        int seen = d < range && facing > 0.45f && sees(e->x, e->y, px, py);
        int heard = d < 3.5f && moving > 0.3f && !in->sneak && sees(e->x, e->y, px, py);
        if (seen || heard) e->alert += dt * (d < 2.5f ? 3 : 1.2f); else e->alert -= dt * 0.35f;
        if (e->alert > 2) e->alert = 2;
        if (e->alert < 0) { e->alert = 0; e->chasing = 0; }
        if (e->alert >= 1) e->chasing = 1;
        float v = 0.6f, ta = e->a;
        if (e->chasing) { ta = atan2f(dy, dx); v = 2.0f + level * 0.2f; }
        else if (noise_t > 0 && hypotf(noise_x - e->x, noise_y - e->y) < 9) {
            ta = atan2f(noise_y - e->y, noise_x - e->x);
            v = hypotf(noise_x - e->x, noise_y - e->y) < 0.5f ? 0 : 1.2f;
        }
        e->a = ta;
        float ox = e->x, oy = e->y;
        e->cool -= dt;
        if (e->cool < 0.6f && d > 0.6f) move(&e->x, &e->y, cosf(ta) * v * dt, sinf(ta) * v * dt);
        if (v > 0 && !e->chasing && fabsf(e->x - ox) + fabsf(e->y - oy) < v * dt * 0.5f) e->a += 1.7f;
        if (d < 0.8f && e->cool <= 0 && sees(e->x, e->y, px, py)) { hp -= 25; hurt = 0.4f; e->cool = 1.2f; e->alert = 2; }
    }
    for (int i = 0; i < ni; i++) {
        Item *o = &it[i];
        if (!o->type || hypotf(o->x - px, o->y - py) > 0.6f) continue;
        if (o->type == 1) { if (hp >= 100) continue; hp += 50; if (hp > 100) hp = 100; say("MEDKIT"); }
        else if (o->type == 2) { bottles++; say("BOTTLE"); }
        else { fuses++; say("FUSE FOUND"); }
        o->type = 0;
    }
    float ex = 0, ey = 0; find_exit(&ex, &ey);
    if (hypotf(ex - px, ey - py) < 1.1f) {
        if (fuses >= need) state = level == 2 ? WIN : CLEARED; else if (msg_t <= 0) say("THE DOOR NEEDS MORE FUSES");
    }
    if (hp <= 0) state = DEAD;
}

/* 5x7 font */
static const char *glyphs = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-:/.";
static const uint8_t font[40][7] = {
{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},
{31,16,16,30,16,16,16},{14,17,16,23,17,17,14},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{7,2,2,2,2,18,12},
{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},{17,17,10,4,4,4,4},
{31,1,2,4,8,16,31},{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{31,2,4,2,1,17,14},{2,6,10,18,31,2,2},
{31,16,30,1,1,17,14},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,2,12},
{0,0,0,31,0,0,0},{0,4,0,0,0,4,0},{1,1,2,4,8,16,16},{0,0,0,0,0,0,4}};
static void rect(uint32_t *fb, int x, int y, int w, int h, uint32_t c) {
    for (int j = y < 0 ? 0 : y; j < y + h && j < H; j++)
        for (int i = x < 0 ? 0 : x; i < x + w && i < W; i++) fb[j * W + i] = c;
}
static void text(uint32_t *fb, int cx, int y, int sc, uint32_t c, const char *t) {
    int x = cx - (int)strlen(t) * 6 * sc / 2;
    for (; *t; t++, x += 6 * sc) {
        const char *p = strchr(glyphs, *t);
        if (!p) continue;
        for (int j = 0; j < 7; j++) for (int i = 0; i < 5; i++)
            if (font[p - glyphs][j] >> (4 - i) & 1) rect(fb, x + i * sc, y + j * sc, sc, sc, c);
    }
}
static int lightat(float d, int col) {
    float l = 90.f / (1 + d * d * 0.08f);
    if (light) { float u = (col - W / 2) / (W * 0.33f), k = 1 - u * u; if (k > 0) l += 230 * k / (1 + d * d * 0.05f); }
    return l > 256 ? 256 : (int)l;
}
/* procedural sprites; u,v in 0..1; returns 0 for transparent */
static uint32_t sprite(int type, float u, float v) {
    float x = u - .5f;
    int n = (rnd((int)(u * 32) + (int)(v * 48) * 57) & 31) - 16;
    if (type == 0) { /* infected */
        if (x * x + (v - .2f) * (v - .2f) * 1.6f < .014f) {
            if (fabsf(fabsf(x) - .045f) < .02f && fabsf(v - .18f) < .018f) return 0xff3010;
            if (fabsf(x) < .05f && fabsf(v - .25f) < .012f) return 0x200808;
            return rgb(130 + n, 150 + n, 110 + n);
        }
        if (v > .29f && v < .64f && fabsf(x) < .17f - (v - .29f) * .1f)
            return (v > .4f && x > .02f && x < .1f && v < .52f) ? rgb(120 + n, 20, 20) : rgb(70 + n, 72 + n, 88 + n);
        if (v > .3f && v < .68f && fabsf(fabsf(x) - .2f - (v - .3f) * .15f) < .035f) return rgb(120 + n, 135 + n, 100 + n);
        if (v >= .64f && v < .98f && fabsf(fabsf(x) - .07f) < .045f) return rgb(48 + n, 40 + n, 34 + n);
        return 0;
    }
    if (type == 1) { /* medkit */
        if (v < .72f || fabsf(x) > .18f) return 0;
        return (fabsf(x) < .035f && v > .76f && v < .94f) || (fabsf(x) < .1f && fabsf(v - .85f) < .035f) ? 0xd01818 : 0xe8e8e8;
    }
    if (type == 2) { /* bottle */
        if ((v > .62f && v < .74f && fabsf(x) < .025f) || (v >= .74f && v < .98f && fabsf(x) < .07f))
            return x < -.02f ? 0x80e0a0 : 0x2f8a50;
        return 0;
    }
    if (type == 3 && v > .66f && v < .96f && fabsf(x) < .08f) return (v < .72f || v > .9f) ? 0x909090 : 0xffd030;
    return 0;
}
static void draw_sprite(uint32_t *fb, float sx, float sy, int type, float c, float s, int glow) {
    float dx = sx - px, dy = sy - py;
    float z = dx * c + dy * s, side = -dx * s + dy * c;
    if (z < 0.2f) return;
    const float f = W / 1.32f;
    int h = (int)(f / z), w = h * 3 / 4, cx = W / 2 + (int)(side / z * f), top = H / 2 - h / 2;
    for (int x = cx - w / 2; x < cx + w / 2; x++) {
        if (x < 0 || x >= W || z >= zbuf[x]) continue;
        int li = glow ? 256 : lightat(z, x);
        for (int y = top < 0 ? 0 : top; y < top + h && y < H; y++) {
            uint32_t col = sprite(type, (float)(x - cx + w / 2) / w, (float)(y - top) / h);
            if (col) fb[y * W + x] = col == 0xff3010 ? col : shade(col, li);
        }
    }
}
void game_render(uint32_t *fb) {
    float c = cosf(pa), s = sinf(pa);
    const float plane = 0.66f, f = W / 1.32f;
    /* floor and sky */
    for (int y = H / 2; y < H; y++) {
        float d = 0.5f * f / (y - H / 2 + 0.5f);
        float x = px + d * (c + s * plane), yy = py + d * (s - c * plane);
        float sx = -2 * d * s * plane / W, sy = 2 * d * c * plane / W;
        for (int i = 0; i < W; i++, x += sx, yy += sy) {
            int tx = (int)(x * TS) & (TS - 1), ty = (int)(yy * TS) & (TS - 1);
            fb[y * W + i] = shade(tex[3][ty * TS + tx], lightat(d, i));
            int sky = (rnd((H - y) * 977 + ((i + (int)(pa * f)) & 2047)) & 1023) == 0;
            fb[(H - 1 - y) * W + i] = sky ? 0xb0b8c8 : rgb(6 + (y - H / 2) / 16, 9 + (y - H / 2) / 14, 18 + (y - H / 2) / 8);
        }
    }
    for (int i = 0; i < W; i++) { /* walls (DDA) */
        float cam = 2.f * i / W - 1, rx = c - s * plane * cam, ry = s + c * plane * cam;
        int mx = (int)px, my = (int)py, stx = rx < 0 ? -1 : 1, sty = ry < 0 ? -1 : 1, side = 0;
        float ddx = fabsf(1 / (rx + 1e-6f)), ddy = fabsf(1 / (ry + 1e-6f));
        float sdx = (rx < 0 ? px - mx : mx + 1 - px) * ddx, sdy = (ry < 0 ? py - my : my + 1 - py) * ddy;
        for (int k = 0; k < 64; k++) {
            if (sdx < sdy) { sdx += ddx; mx += stx; side = 0; } else { sdy += ddy; my += sty; side = 1; }
            if (solid(mx, my)) break;
        }
        float d = side ? sdy - ddy : sdx - ddx;
        if (d < 0.05f) d = 0.05f;
        zbuf[i] = d;
        float u = side ? px + d * rx : py + d * ry; u -= floorf(u);
        int h = (int)(f / d), top = H / 2 - h / 2, t = solid(mx, my) && mx >= 0 && mx < N && my >= 0 && my < N ? map[my][mx] : 1;
        int ex = mx >= 0 && my >= 0 && mx < N && my < N && levels[level][my][mx] == 'X';
        int li = lightat(d, i) * (side ? 200 : 256) >> 8;
        for (int y = top < 0 ? 0 : top; y < top + h && y < H; y++) {
            int ty = (int)((long long)(y - top) * TS / h) & (TS - 1);
            uint32_t col = shade(tex[(t ? t : 1) - 1][ty * TS + ((int)(u * TS) & (TS - 1))], li);
            if (ex && u > .15f && u < .85f && ty > 10) col = (u > .18f && u < .82f && ty > 13) ? 0x107838 : 0x30ff80;
            fb[y * W + i] = col;
        }
    }
    /* sprites, far to near */
    struct { float d, x, y; int t; } sp[MAXE + MAXI + 1];
    int n = 0;
    for (int i = 0; i < ne; i++) if (en[i].alive) { sp[n].x = en[i].x; sp[n].y = en[i].y; sp[n++].t = 0; }
    for (int i = 0; i < ni; i++) if (it[i].type) { sp[n].x = it[i].x; sp[n].y = it[i].y; sp[n++].t = it[i].type; }
    if (btime > 0) { sp[n].x = bx; sp[n].y = by; sp[n++].t = 2; }
    for (int i = 0; i < n; i++) sp[i].d = hypotf(sp[i].x - px, sp[i].y - py);
    for (int i = 0; i < n; i++) {
        int m = i;
        for (int j = i + 1; j < n; j++) if (sp[j].d > sp[m].d) m = j;
        float d = sp[m].d, x = sp[m].x, y = sp[m].y; int t = sp[m].t;
        sp[m] = sp[i];
        draw_sprite(fb, x, y, t, c, s, t == 3);
        (void)d;
    }
    if (swing > 0.3f) for (int i = 0; i < 90; i++) rect(fb, 470 - i * 2, H - 40 - i, 10, 10, i < 55 ? 0xb8c0c8 : 0x503018);
    if (hurt > 0) { rect(fb, 0, 0, W, 12, 0xc00000); rect(fb, 0, H - 12, W, 12, 0xc00000);
                    rect(fb, 0, 0, 12, H, 0xc00000); rect(fb, W - 12, 0, 12, H, 0xc00000); }
    /* HUD */
    float alert = 0; for (int i = 0; i < ne; i++) if (en[i].alive && en[i].alert > alert) alert = en[i].alert;
    rect(fb, 20, H - 30, 104, 12, 0x202020); rect(fb, 22, H - 28, hp > 0 ? hp : 0, 8, hp > 35 ? 0x30c050 : 0xd03020);
    char b[] = "FUSE 0/0  BOTTLE 0"; b[5] = '0' + fuses; b[7] = '0' + need; b[17] = '0' + (bottles > 9 ? 9 : bottles);
    text(fb, 240, H - 30, 2, 0xe0e0e0, b);
    if (alert >= 1) text(fb, W / 2, 16, 3, 0xff3020, "SPOTTED");
    else if (alert > 0.05f) text(fb, W / 2, 16, 2, 0xffd030, "SOMETHING NOTICED YOU");
    if (msg_t > 0) text(fb, W / 2, 60, 2, 0xffffff, msg);
    rect(fb, W / 2 - 1, H / 2 - 1, 2, 2, 0xffffff);
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) { /* minimap */
        if (map[y][x]) rect(fb, W - 108 + x * 4, 12 + y * 4, 4, 4, levels[level][y][x] == 'X' ? 0x30ff80 : 0x606878);
    }
    for (int i = 0; i < ni; i++) if (it[i].type == 3) rect(fb, W - 108 + (int)(it[i].x * 4) - 2, 12 + (int)(it[i].y * 4) - 2, 4, 4, 0xffd030);
    rect(fb, W - 108 + (int)(px * 4) - 2, 12 + (int)(py * 4) - 2, 5, 5, 0xffffff);
    rect(fb, W - 108 + (int)((px + c) * 4) - 1, 12 + (int)((py + s) * 4) - 1, 3, 3, 0xffffff);
    if (state != PLAY) {
        for (int i = 0; i < W * H; i++) fb[i] = (fb[i] >> 2) & 0x3f3f3f;
        if (state == TITLE) {
            text(fb, W / 2, 50, 7, 0xe8e0c8, "LAST NIGHT");
            text(fb, W / 2, 140, 2, 0xffffff, "LEFT STICK: MOVE   RIGHT STICK: TURN");
            text(fb, W / 2, 168, 2, 0xffffff, "A: STRIKE   X: THROW BOTTLE");
            text(fb, W / 2, 196, 2, 0xffffff, "LB: SNEAK   Y: FLASHLIGHT");
            text(fb, W / 2, 250, 2, 0xffd030, "STRIKE UNSEEN ENEMIES FOR A TAKEDOWN");
        } else text(fb, W / 2, 120, 5, state == DEAD ? 0xff3020 : 0x30ff80,
                    state == DEAD ? "YOU DIED" : state == WIN ? "YOU SURVIVED" : "LEVEL CLEAR");
        text(fb, W / 2, 310, 3, 0xffffff, "PRESS START");
    }
}
