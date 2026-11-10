/*
 * sprites.c - pixel art stored as text grids, one character per pixel.
 *
 * To edit an icon: change characters in its grid, rebuild. '.' is transparent;
 * the color key is in art_color(). Grids are scaled up by a whole number with
 * hard edges, so pixels stay crisp.
 *
 * Mochi and the backgrounds come from PNGs instead, converted to C arrays by
 * tools/make_assets.py (see assets.c).
 */
#include "sprites.h"
#include "assets.h"
#include <stdint.h>
#include <string.h>

#define MONSTER_SCALE 4

#define GRID(name, ...) static const char *const name[] = { __VA_ARGS__ }
#define ROWS(a) ((int)(sizeof(a) / sizeof((a)[0])))

GRID(G_TOOTH, ".kkkk..kkkk.","kwwwwkkwwwwk","kwwwwwwwwwwk","kwwwwwwwwwwk","kwwwwwwwwwwk",".kwwwwwwwwk.",
     ".kwwwwwwwwk.",".kwwwkkwwwk.",".kwwk..kwwk.",".kwwk..kwwk.","..kk....kk..","............");
GRID(G_BAG, "....kkkk....","...k....k...","..kkkkkkkk..",".kppppppppk.",".kppppppppk.",".kkkkkkkkkk.",
     ".kpkyyyykpk.",".kpkyyyykpk.",".kpkkkkkkpk.",".kppppppppk.","..kkkkkkkk..","............");
GRID(G_BOOK, "............",".kkkk..kkkk.","kbbbbkkbbbbk","kbwwbkkbwwbk","kbbbbkkbbbbk","kbwwbkkbwwbk",
     "kbbbbkkbbbbk","kbbbbkkbbbbk","kbbbbkkbbbbk",".kkkkkkkkkk.","............","............");
GRID(G_BOWL, "............","............","...tt.tt....","..tttttttt..",".kkkkkkkkkk.",".kbbbbbbbbk.",
     ".kbbbbbbbbk.","..kbbbbbbk..","..kbbbbbbk..","...kkkkkk...","............","............");
GRID(G_MOON, "....kkkk....","..kkyyyk....",".kyyyyk.....",".kyyyk......","kyyyyk......","kyyyyk......",
     "kyyyyyk....k","kyyyyyykkkyk",".kyyyyyyyyk.",".kyyyyyyyyk.","..kkyyyykk..","....kkkk....");
GRID(G_BALL, "...kkkkkk...","..kwwwwwwk..",".kwwkkkkwwk.","kwwkkkkkkwwk","kwwwkkkkwwwk","kkwwwwwwwwkk",
     "kkkwwwwwwkkk","kwwkkwwkkwwk",".kwkkkkkkwk.","..kwwkkwwk..","...kkkkkk...","............");
GRID(G_STAR, ".....kk.....","....kyyk....","....kyyk....","kkkkkyykkkkk","kyyyyyyyyyyk",".kyyyyyyyyk.",
     "..kyyyyyyk..","..kyyyyyyk..",".kyyykkyyyk.",".kyyk..kyyk.",".kkk....kkk.","............");
GRID(G_PLUS, "..kk..","..kk..","kkkkkk","kkkkkk","..kk..","..kk..");
GRID(G_HEART, ".kk.kk.","krrkrrk","krrrrrk",".krrrk.","..krk..","...k...");
GRID(G_CHECK, "..........k",".........kk","........kkk","k......kkk.","kk....kkk..","kkk..kkk...",
     ".kkkkkk....","..kkkk.....","...kk......");
GRID(G_MAIL, "kkkkkkkkkkkk","kwwwwwwwwwwk","kkwwwwwwwwkk","kwkkwwwwkkwk","kwwwkkkkwwwk","kwwwwwwwwwwk",
     "kwwwwwwwwwwk","kkkkkkkkkkkk");
GRID(G_ALERT, "..rrrrr..","..rrrrr..","..rrrrr..","..rrrrr..","...rrr...","...rrr...","...rrr...",
     ".........","...rrr...","...rrr...","...rrr...");
GRID(G_RIGHT, "k....","kk...",".kk..","..kk.",".kk..","kk...","k....");
GRID(G_PERCENT, "ww...w.","ww..w..","...w...","..w....",".w..ww.","w...ww.");   /* the Mico font has no % */
GRID(G_DOWN, "k.....k","kk...kk",".kk.kk.","..kkk..","...k...");
GRID(G_HOME, ".....kk.....","....kppk....","...kppppk...","..kppppppk..",".kppppppppk.","kkkkkkkkkkkk",
     ".kwwwwwwwwk.",".kwwkkkkwwk.",".kwwkbbkwwk.",".kwwkbbkwwk.",".kkkkkkkkkk.","............");
GRID(G_NONE, "kk........kk","kkk......kkk",".kkk....kkk.","..kkk..kkk..","...kkkkkk...","....kkkk....",
     "....kkkk....","...kkkkkk...","..kkk..kkk..",".kkk....kkk.","kkk......kkk","kk........kk");
GRID(G_SPARK, "..y..","..y..","yyWyy","..y..","..y..");
GRID(G_BRUSH, "..s.s.s.s.s.","..s.s.s.s.s.","..s.s.s.s.s.","bbbbbbbbbbbb","bbbbbbbbbbbb");
GRID(G_BATTERY_LOW, "kkkkkkkkkkkkk.","kwwwwwwwwwwwk.","krrwwwwwwwwwkk","krrwwwwwwwwwkk","krrwwwwwwwwwkk","kwwwwwwwwwwwk.","kkkkkkkkkkkkk.");
GRID(G_TAIL_PLAIN,  "WWWWWWWWWWW",".kWWWWWWWk.","..kWWWWWk..","...kWWWk...","....kWk....",".....k.....");
GRID(G_TAIL_TIMER,  "YYYYYYYYYYY",".kYYYYYYYk.","..kYYYYYk..","...kYYYk...","....kYk....",".....k.....");
GRID(G_TAIL_GUIDED, "UUUUUUUUUUU",".kUUUUUUUk.","..kUUUUUk..","...kUUUk...","....kUk....",".....k.....");

typedef struct { const char *const *art; int h; } icon_art_t;
static const icon_art_t ICONS[ICON_COUNT] = {
    [PET_ICON_TOOTH] = { G_TOOTH, ROWS(G_TOOTH) }, [PET_ICON_BAG]  = { G_BAG, ROWS(G_BAG) },
    [PET_ICON_BOOK]  = { G_BOOK, ROWS(G_BOOK) },   [PET_ICON_BOWL] = { G_BOWL, ROWS(G_BOWL) },
    [PET_ICON_MOON]  = { G_MOON, ROWS(G_MOON) },   [PET_ICON_BALL] = { G_BALL, ROWS(G_BALL) },
    [ICON_PLUS]  = { G_PLUS, ROWS(G_PLUS) },
    [ICON_STAR]  = { G_STAR, ROWS(G_STAR) },       [ICON_HEART] = { G_HEART, ROWS(G_HEART) },
    [ICON_CHECK] = { G_CHECK, ROWS(G_CHECK) },     [ICON_MAIL]  = { G_MAIL, ROWS(G_MAIL) },
    [ICON_ALERT] = { G_ALERT, ROWS(G_ALERT) },     [ICON_RIGHT] = { G_RIGHT, ROWS(G_RIGHT) },
    [ICON_NONE]  = { G_NONE, ROWS(G_NONE) },       [ICON_SPARK] = { G_SPARK, ROWS(G_SPARK) },
    [ICON_BRUSH] = { G_BRUSH, ROWS(G_BRUSH) },
    [ICON_TAIL_PLAIN]  = { G_TAIL_PLAIN, ROWS(G_TAIL_PLAIN) },
    [ICON_TAIL_TIMER]  = { G_TAIL_TIMER, ROWS(G_TAIL_TIMER) },
    [ICON_TAIL_GUIDED] = { G_TAIL_GUIDED, ROWS(G_TAIL_GUIDED) },
    [ICON_BATTERY_LOW] = { G_BATTERY_LOW, ROWS(G_BATTERY_LOW) },
    [ICON_DOWN] = { G_DOWN, ROWS(G_DOWN) },
    [ICON_HOME] = { G_HOME, ROWS(G_HOME) },
    [ICON_PERCENT] = { G_PERCENT, ROWS(G_PERCENT) },
};

/* Character -> RGB. Anything not listed is transparent. */
static uint32_t art_color(char c, int *opaque)
{
    *opaque = 1;
    switch (c) {
    case 'k': return 0x04193F; /* ink       */
    case 'p': return 0xF489F6; /* pink      */
    case 'w': return 0xFFFFFF; /* white     */
    case 'W': return 0xFFFFFF; /* white     */
    case 'b': return 0x6FB2F2; /* blue      */
    case 'y': return 0xF9DC7A; /* yellow    */
    case 'Y': return 0xFFE27A; /* timer bubble  */
    case 'U': return 0xB98CFF; /* guided bubble */
    case 'g': return 0x2FA866; /* green     */
    case 'r': return 0xE5566D; /* red       */
    case 't': return 0xC99A5B; /* tan       */
    case 's': return 0xBFD4EA; /* bristles  */
    default:  *opaque = 0; return 0;
    }
}

static void init_dsc(lv_image_dsc_t *dsc, lv_color_format_t cf, int w, int h, int bpp,
                     const uint8_t *data)
{
    memset(dsc, 0, sizeof(*dsc));
    dsc->header.magic  = LV_IMAGE_HEADER_MAGIC;
    dsc->header.cf     = cf;
    dsc->header.w      = w;
    dsc->header.h      = h;
    dsc->header.stride = w * bpp;
    dsc->data_size     = w * h * bpp;
    dsc->data          = data;
}

const lv_image_dsc_t *sprite_icon(int icon, int scale)
{
    static lv_image_dsc_t dsc[ICON_COUNT][ICON_MAX_SCALE];
    lv_image_dsc_t *d = &dsc[icon][scale - 1];
    if (d->data) return d;

    const icon_art_t *a = &ICONS[icon];
    const int w = (int)strlen(a->art[0]), ow = w * scale, oh = a->h * scale;
    uint8_t *out = lv_malloc(ow * oh * 4);
    LV_ASSERT_MALLOC(out);
    for (int y = 0; y < oh; y++) {
        for (int x = 0; x < ow; x++) {
            int opaque;
            uint32_t rgb = art_color(a->art[y / scale][x / scale], &opaque);
            uint8_t *px = &out[(y * ow + x) * 4];   /* LVGL order: B, G, R, A */
            px[0] = rgb & 0xFF;
            px[1] = (rgb >> 8) & 0xFF;
            px[2] = (rgb >> 16) & 0xFF;
            px[3] = opaque ? 0xFF : 0x00;
        }
    }
    init_dsc(d, LV_COLOR_FORMAT_ARGB8888, ow, oh, 4, out);
    return d;
}

/* ---------- PNG-based images (assets.c) ---------- */

int sprite_mochi_frame_count(mochi_pose_t pose)
{
    switch (pose) {
    case POSE_IDLE: return ASSET_MONSTER_IDLE_FRAMES;
    case POSE_JUMP: return ASSET_MONSTER_JUMP_FRAMES;
    default:        return 1;
    }
}

const lv_image_dsc_t *sprite_mochi(mochi_pose_t pose, int frame)
{
    static const uint8_t *const *const src[POSE_COUNT] = {
        [POSE_IDLE] = asset_monster_idle_f, [POSE_HAPPY] = asset_monster_happy,
        [POSE_SLEEP] = asset_monster_sleep, [POSE_SLEEPY] = asset_monster_sleepy,
        [POSE_JUMP] = asset_monster_jump_r,
    };
    static lv_image_dsc_t dsc[POSE_COUNT][ASSET_MONSTER_JUMP_FRAMES];

    lv_image_dsc_t *d = &dsc[pose][frame];
    if (!d->data) {
        /* Scaled once on first use; on the pendant the copy lands in PSRAM. */
        const int s = MONSTER_SCALE, w = ASSET_MONSTER_W, h = ASSET_MONSTER_H, ow = w * s, oh = h * s;
        const uint8_t *in = src[pose][frame];
        uint8_t *out = lv_malloc(ow * oh * 4);
        LV_ASSERT_MALLOC(out);
        for (int y = 0; y < oh; y++)
            for (int x = 0; x < ow; x++)
                memcpy(&out[(y * ow + x) * 4], &in[((y / s) * w + x / s) * 4], 4);
        init_dsc(d, LV_COLOR_FORMAT_ARGB8888, ow, oh, 4, out);
    }
    return d;
}

/* Shown at 1:1 straight from flash; no copy needed. */
const lv_image_dsc_t *sprite_background(sprite_bg_t bg)
{
    static lv_image_dsc_t dsc[3];
    static const uint8_t *const data[3] = { asset_bg_day, asset_bg_dusk, asset_bg_night };
    if (!dsc[bg].data)
        init_dsc(&dsc[bg], LV_COLOR_FORMAT_RGB565, ASSET_BG_W, ASSET_BG_H, 2, data[bg]);
    return &dsc[bg];
}
