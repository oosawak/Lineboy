#include "video.h"
#include "audio.h"

#define N(a) (sizeof(a)/sizeof((a)[0]))
#define Q 16
#define WIDTH 2048
#define RIGHT_EDGE 2036
#define GOAL 1968
#define ARENA 1648
#define BOSS_HP 3
#define PLATFORMS 16
#define ENEMIES 8
#define PARTICLES 8

typedef unsigned char u8;
typedef unsigned int u16;
typedef struct { u16 x, y, w; } Surface;
typedef struct { u16 x, y; u8 height, kind; } Tree;
typedef struct { u16 x, y; } Point;
typedef struct {
    const Surface *ground, *platform;
    const Tree *tree;
    const Point *enemy, *item;
    const u8 *item_index;
    const u16 *platform_mask;
    u8 ground_count, tree_count, item_count;
} World;
#include "data.h"

static const char *const names[] = {"FOREST","DESERT","CAVE","GHOST","VOLCANO"};
/* 0 border; 1 sky; 2 dim; 3 ground shade; 4 rim; 5 accent; 6 hero;
 * 7 star; 8 enemy; 9 boss; 10 gate; 11 white; 12 faint HUD; 13 pickup. */
static const u8 palettes[5][32] = {
    {0,0, 0x01,0, 0x12,1, 0x01,2, 0x12,7, 0x41,5, 0x67,7, 0x34,4,
     0x45,3, 0x24,7, 0x70,7, 0x77,7, 0x23,2, 0x71,7, 0x40,3, 0x01,1},
    {0,0, 0x11,0, 0x21,1, 0x30,1, 0x70,4, 0x70,7, 0x67,7, 0x60,4,
     0x74,2, 0x71,7, 0x47,7, 0x77,7, 0x32,2, 0x71,7, 0x41,3, 0x21,0},
    {0,0, 0x02,0, 0x13,1, 0x03,1, 0x05,7, 0x34,4, 0x67,7, 0x25,4,
     0x57,3, 0x07,7, 0x37,7, 0x77,7, 0x23,2, 0x71,7, 0x12,3, 0x02,1},
    {0,0, 0x12,0, 0x24,1, 0x23,1, 0x47,2, 0x75,3, 0x67,7, 0x34,3,
     0x76,3, 0x77,7, 0x47,7, 0x77,7, 0x33,2, 0x71,7, 0x34,2, 0x12,1},
    {0,0, 0x10,0, 0x21,0, 0x40,1, 0x70,2, 0x70,5, 0x67,7, 0x50,1,
     0x73,2, 0x70,3, 0x71,7, 0x77,7, 0x31,2, 0x71,7, 0x51,2, 0x20,0},
};
enum { TITLE, PLAY, OVER, CLEAR };
typedef struct { int x, y; signed char dx, dy; u8 life; } Particle;
static const World *stage;
u8 state, world;
static u8 facing, coyote, buffer, invuln, on_ground;
u8 boss_on, boss_hp;
static u8 flash, ticks, show_go, draw_tick;
static u8 digits[4];
static u16 previous_score;
static u8 enemy_live[ENEMIES], item_live[64];
int px, py;
static int vx, vy, bx, by;
static int enemy_x[ENEMIES];
static signed char enemy_v[ENEMIES];
static Particle particles[PARTICLES];
u16 camera, score, total, dropped, play_frames, render_frames;

#ifdef TEST_ROM
volatile u8 qa_command;
#endif

static int abs_i(int n) { return n < 0 ? -n : n; }
static int clamp_i(int n, int low, int high) {
    if (n < low) return low;
    return n > high ? high : n;
}
static int display_y(int y) { return (y * 3) >> 3; }

static u16 floor_y(u16 x) {
    u8 lo = 0, hi = stage->ground_count, mid;
    while (hi - lo > 1) {
        mid = (lo + hi) >> 1;
        if (x < stage->ground[mid].x) hi = mid;
        else lo = mid;
    }
    return stage->ground[lo].y;
}

static void draw_column(u16 x) {
    u8 i, y, sy, sx = x, star = (u8)(x >> 3);
    u16 mid = x + 4, mask;
    const Surface *p;
    const Tree *t;
    int d;

    y = display_y(floor_y(mid));
    box(sx, 0, 8, y, 1);
    box(sx, y, 8, 212 - y, 3);
    box(sx, y, 8, 2, 4);
    if (!(star & 1)) {
        sy = 24 + ((u8)(star * 29) & 95);
        box(sx + 4, sy, 2, 1, 7);
    }
    if ((star & 3) == 0)
        box(sx, y + 11, 2, 25, 2);
    if ((star & 3) == 3)
        box(sx + 2, y + 26, 6, 1, 2);

    for (i = 0, t = stage->tree; i < stage->tree_count; ++i, ++t) {
        if (t->x > mid + 19) break;
        d = abs_i((int)mid - t->x);
        if (d > 19) continue;
        sy = display_y(t->y);
        if (d <= 4) box(sx + 4, sy - (t->height >> 2), 2, t->height >> 2, 5);
        box(sx + 2, sy - (t->height >> 2) + (t->kind ? d >> 1 : d >> 2),
            6, t->kind == 2 ? 3 : 2, 5);
    }
    for (mask = stage->platform_mask[star], p = stage->platform; mask; mask >>= 1, ++p) {
        if (!(mask & 1)) continue;
        sy = display_y(p->y);
        box(sx, sy, 8, 2, 5);
        box(sx, sy + 2, 8, 2, 2);
    }
}

static void start_level(void) {
    u8 i;
    camera = 0; ticks = draw_tick = 0; score = 0; previous_score = 0xFFFF; facing = 0; show_go = 0;
    vx = vy = 0;
    coyote = buffer = invuln = on_ground = boss_on = flash = 0;
    boss_hp = BOSS_HP;
    stage = worlds + world;
    px = 60 * Q;
    py = (stage->ground[0].y - 16) * Q;
    bx = 1848 * Q;
    by = (stage->ground[0].y - 80) * Q;
    for (i = 0; i < ENEMIES; ++i) {
        enemy_x[i] = stage->enemy[i].x;
        enemy_v[i] = i & 1 ? 1 : -1;
        enemy_live[i] = 1;
    }
    for (i = 0; i < stage->item_count; ++i) item_live[i] = 1;
    for (i = 0; i < PARTICLES; ++i) particles[i].life = 0;
    song = T_PLAY;
    vreg(25, 2); scroll(0);
    palette(palettes[world]);
    for (i = 0; i < 32; ++i) draw_column((u16)i << 3);
    state = PLAY;
}

static void panel(u8 new_state) {
    u8 i;
    state = new_state;
    vreg(25, 0); scroll(0); sprites_show();
    palette(palettes[world]);
    song = new_state == TITLE ? T_TITLE : new_state == CLEAR ? T_CLEAR : T_OVER;
    box(0, 0, 256, 212, 1);
    for (i = 0; i < 24; ++i) {
        box((i * 37) & 254, 8 + ((u8)(i * 31) & 191), 2, 1, 7);
    }
    box(20, 23, 216, 2, 4);
    box(20, 186, 216, 2, 4);
    box(20, 25, 2, 161, 5);
    box(234, 25, 2, 161, 5);
    if (new_state == TITLE) {
        text(center_x("LINE BOY", 4) - 4, 54, "LINE BOY", 4, 12);
        centered(50, "LINE BOY", 4, 6);
        centered(101, "MSX2 PLUS", 2, 5);
        centered(142, "PRESS SPACE", 2, 11);
        centered(161, "OR TRIGGER", 2, 7);
    } else if (new_state == OVER) {
        centered(58, "GAME OVER", 2, 11);
        centered(105, names[world], 2, 5);
        centered(151, "SPACE RETRY", 2, 6);
    } else if (world == 4) {
        centered(58, "ALL WORLDS", 2, 11);
        centered(82, "CLEAR", 2, 4);
        centered(150, "SPACE TITLE", 2, 6);
    } else {
        centered(55, names[world], 2, 11);
        centered(83, "CLEAR", 2, 4);
        centered(150, "SPACE NEXT", 2, 6);
    }
}

static void burst(int x, int y) {
    u8 i;
    for (i = 0; i < PARTICLES; ++i) {
        particles[i].life = 12 + (i & 3) * 3;
        particles[i].x = x;
        particles[i].y = y;
        particles[i].dx = (i & 3) - 2;
        particles[i].dy = -(1 + (i >> 1));
    }
}

static void hurt(void) {
    effect = FX_HIT;
    panel(OVER);
}

static void update_player(u8 direction, u8 fire, u8 edge) {
    u8 i, was_ground;
    int foot, best, x, sy;
    const Surface *p;

    if (invuln) --invuln;
    if (coyote) --coyote;
    if (buffer) --buffer;
    if (direction >= 2 && direction <= 4) {
        vx += 19; facing = 0;
    } else if (direction >= 6 && direction <= 8) {
        vx -= 19; facing = 2;
    } else {
        vx = vx < 0 ? -(((-vx) * 13) >> 4) : (vx * 13) >> 4;
    }
    vx = clamp_i(vx, -51, 51);
    vy += (fire && vy < 0) ? 5 : 9;
    if (vy > 192) vy = 192;
    if (edge) buffer = 5;
    if (buffer && coyote) {
        vy = -152; coyote = 0; buffer = 0;
        effect = FX_JUMP;
        burst(px / Q + 6, py / Q + 14);
    }
    /* Use bounds before addition: Q4's upper edge is close to INT_MAX. */
    if (vx > 0 && px > RIGHT_EDGE * Q - vx) px = RIGHT_EDGE * Q;
    else if (px < -vx) px = 0;
    else px += vx;
    py += vy;
    x = (px >> 4) + 6;
    foot = (py >> 4) + 14;
    was_ground = on_ground; on_ground = 0;
    if (vy >= 0) {
        best = floor_y(x);
        if (foot < best - 2) best = 1024;
        for (i = 0, p = stage->platform; i < PLATFORMS; ++i, ++p) {
            sy = p->y;
            if (x >= (int)p->x - 2 && x <= p->x + p->w + 2 &&
                foot >= sy - 2 && foot <= sy + 18 && sy < best)
                best = sy;
        }
        if (best < 1024) {
            py = (best - 14) * Q; vy = 0; on_ground = 1; coyote = 6;
            if (!was_ground) burst(x, best);
        }
    }
}

static void interact(void) {
    u8 i;
    const Point *item;
    int x = (px >> 4) + 6, y = (py >> 4) + 7, dx, dy, ex, ey;
    i = stage->item_index[clamp_i(x - 11, 0, RIGHT_EDGE) >> 6];
    for (item = stage->item + i; i < stage->item_count && item->x < x + 12; ++i, ++item) {
        if (item_live[i] && abs_i(x-item->x) < 12 && abs_i(y-item->y) < 12) {
            score += 10; item_live[i] = 0; effect = FX_ITEM;
            burst(item->x, item->y);
        }
    }
    for (i = 0; i < ENEMIES; ++i) {
        if (!enemy_live[i]) continue;
        ex = enemy_x[i];
        if (abs_i(ex-x) > 180) continue;
        ex += enemy_v[i];
        if (abs_i(ex-stage->enemy[i].x) >= 16) enemy_v[i] = -enemy_v[i];
        enemy_x[i] = ex;
        ey = floor_y(ex) - 7;
        if (!invuln && abs_i(x-ex) < 13 && abs_i(y-ey) < 14) {
            if (vy <= Q || y > ey) { hurt(); return; }
            enemy_live[i] = 0; score += 100; vy = -96;
            effect = FX_STOMP; burst(ex, ey);
        }
    }
    if (!boss_on && x >= ARENA) { boss_on = 1; song = T_BOSS; }
    if (boss_on && boss_hp) {
        dx = x - (bx >> 4);
        dy = y - (by >> 4);
        /* Axis-weighted pursuit avoids a square root per frame. */
        if (dx != 0) bx = clamp_i(bx + (dx < 0 ? -19 : 19), 0, RIGHT_EDGE * Q);
        if (dy != 0) by += dy < 0 ? -9 : 9;
        if (flash) --flash;
        if (!invuln && abs_i(dx) < 24 && abs_i(dy) < 24) {
            if (vy <= Q) { hurt(); return; }
            --boss_hp; flash = 8; invuln = 18; vy = -128;
            effect = FX_STOMP; burst(bx >> 4, by >> 4);
            if (!boss_hp) { show_go = 1; song = T_PLAY; score += 500; }
        }
    }
    if (boss_on && !boss_hp && x >= GOAL) {
        total += score; panel(CLEAR);
    }
}

static void camera_update(void) {
    u8 i;
    u16 wanted = clamp_i((px >> 4) - 108, 0, WIDTH - 256);
    u16 loaded = (camera + 7) & 0xFFF8;
    u16 next = (wanted + 7) & 0xFFF8;
    if (wanted == camera) return;
    if (abs_i((int)next - loaded) > 24) {
        for (i = 0; i < 32; ++i) draw_column(next + (i << 3));
    } else {
        while (loaded < next) {
            draw_column(loaded + 256);
            loaded += 8;
        }
        while (loaded > next) {
            loaded -= 8;
            draw_column(loaded);
        }
    }
    camera = wanted;
    scroll(camera);
}

static void draw_play(void) {
    u8 i, col, pat;
    const Point *point;
    int x, y, sx, sy;
    camera_update();
    if (!invuln || (ticks & 2))
        sprite((px >> 4) - camera - 2, display_y((py >> 4) + 14) - 15,
               facing + ((vx && (ticks & 8)) ? 1 : 0), 6);

    if (boss_on && boss_hp) {
        x = (bx >> 4) - camera - 16; y = display_y(by >> 4) - 16;
        pat = 9 + (world << 2);
        col = (flash & 1) ? 11 : 9;
        sprite(x, y, pat, col); sprite(x+16, y, pat+1, col);
        sprite(x, y+16, pat+2, col); sprite(x+16, y+16, pat+3, col);
        if (world == 4) {
            sx = ((bx >> 4) < (px >> 4)) ? -12 : 24; /* segmented wake */
            for (i = 1; i < 4; ++i)
                sprite(x + (sx < 0 ? -(i << 3) : 24 + (i << 3)),
                       y + 10 + ((ticks + (i << 2)) & 7), 8, 5);
        }
        for (i = 0; i < BOSS_HP; ++i)
            sprite(200 + i * 13, 24, 7, i < boss_hp ? 9 : 12);
    }
    if ((int)GOAL - camera < 256) {
        sx = (int)GOAL - camera - 8;
        sy = display_y(floor_y(GOAL));
        sprite(sx, sy-31, 6, show_go ? 10 : 12);
        sprite(sx, sy-15, 6, show_go ? 10 : 12);
    }
    /* Rotating priority keeps a group of pickups from hiding an enemy. */
    for (i = 0; i < ENEMIES; ++i) {
        if (!enemy_live[i]) continue;
        x = enemy_x[i] - camera;
        if (x >= -8 && x < 256)
            sprite(x-8, display_y(floor_y(enemy_x[i]))-14, 4, 8);
    }
    i = stage->item_index[camera >> 6];
    for (point = stage->item + i; i < stage->item_count && point->x < camera + 256; ++i, ++point) {
        x = point->x - camera;
        if (item_live[i] && x >= -8)
            sprite(x-8, display_y(point->y)-13-((ticks >> 3) & 3), 5, 13);
    }
    for (i = 0; i < PARTICLES; ++i) {
        Particle *p = particles + i;
        if (!p->life) continue;
        sprite(p->x-camera-7, display_y(p->y)-7, 8, p->life > 7 ? 5 : 4);
        p->x += p->dx; p->y += p->dy;
        if (!(ticks & 3)) ++p->dy;
        --p->life;
    }
    /* World number, then collected score (decimal) at the top left. */
    sprite(9, 7, 30 + world, 5);
    if (previous_score != score) {
        previous_score = score;
        digits[0] = score / 1000; digits[1] = (score / 100) % 10;
        digits[2] = (score / 10) % 10; digits[3] = score % 10;
    }
    for (i = 0; i < 4; ++i) sprite(35 + i * 11, 7, 29 + digits[i], 11);
    sprites_show();
}

#ifdef TEST_ROM
static void test_action(void) {
    u8 c = qa_command;
    if (!c) return;
    qa_command = 0;
    if (c == 1) { px = 1730 * Q; py = (floor_y(1730)-14)*Q; invuln = 60; }
    if (c == 2 && boss_hp) {
        /* Place the contact above platforms so a staged hit is never a landing. */
        by = 200 * Q;
        px = bx - 6 * Q;
        py = by - 18 * Q;
        vx = 0; vy = 64; invuln = 0;
    }
    if (c == 3) {
        px = GOAL * Q; py = (floor_y(GOAL)-14)*Q; invuln = 30;
    }
    if (c == 4 && boss_hp) {
        by = 200 * Q;
        px = bx - 6 * Q; py = by - 7 * Q;
        vx = 0; vy = 0; invuln = 0;
    }
}
#endif

void main(void) {
    u8 dir, fire, edge, prev_fire = 0, last_tick, d, i, row;
    u8 glyph[32];
    screen5();
    vreg(0, 6); vreg(1, 0x62); vreg(2, 0x1F); vreg(7, 0);
    vreg(5, 0xEF); vreg(6, 15); vreg(11, 0);
    vreg(8, 0x20); vreg(9, 0x80); vreg(23, 0); vreg(25, 2);
    vcopy(SPT, (const u8 *)patterns, sizeof(patterns));
    for (i = 0; i < 32; ++i) glyph[i] = 0;
    for (d = 0; d < 10; ++d) {
        for (row = 0; row < 7; ++row) glyph[row+3] = font[d+26][row] << 1;
        vcopy(SPT + ((29 + (u16)d) << 5), glyph, 32);
    }
    install_vblank();
    panel(TITLE);
    last_tick = vblank;
    for (;;) {
        while (last_tick == vblank) halt_frame();
        d = vblank - last_tick;
        last_tick = vblank;
        dir = stick(0);
        if (!dir) dir = stick(1);
        fire = trigger(0) || trigger(1);
        edge = fire && !prev_fire;
        prev_fire = fire;
        if (state != PLAY) {
            if (!edge) continue;
            if (state == CLEAR && world == 4) {
                world = 0; total = 0; panel(TITLE);
            } else {
                if (state == CLEAR) ++world;
                start_level();
            }
            last_tick = vblank;
            continue;
        }
        /* Simulate at 60 Hz. Cap rendering to every other VBlank so the
         * bitmap and sprite copies do not change the physics clock. */
        if (d > 4) { dropped += d - 4; d = 4; }
        while (d-- && state == PLAY) {
            ++play_frames; ++ticks;
#ifdef TEST_ROM
            test_action();
#endif
            update_player(dir, fire, edge);
            edge = 0;
            interact();
        }
        if (state == PLAY && (u8)(ticks - draw_tick) >= 2) {
            if ((u8)(ticks - draw_tick) > 4) draw_tick = ticks;
            else draw_tick += 2;
            ++render_frames;
            draw_play();
        }
    }
}
