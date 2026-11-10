#include "gear.h"
#include <string.h>

typedef struct { uint8_t x, y, w, h; uint32_t rgb; } gear_rect_t;
typedef struct {
    const char *name;
    int min_level;
    const gear_rect_t *rects;
    int rect_count;
} gear_item_t;

#define C_BLUE 0x2C6BE5
#define C_PINK 0xE0389B
#define SPECS(c) {10,11,5,1,c},{10,17,5,1,c},{10,11,1,7,c},{14,11,1,7,c},{17,11,5,1,c},\
                 {17,17,5,1,c},{17,11,1,7,c},{21,11,1,7,c},{15,13,2,1,c}
#define SCARF(c, e) {9,18,14,2,c},{17,20,4,4,c},{17,23,4,1,e}

static const gear_rect_t R_SPROUT[] = {{15,3,2,3,0x1E7C4B},{12,1,4,2,0x2FA866},{17,1,4,2,0x2FA866},{13,3,2,1,0x2FA866},{17,3,2,1,0x2FA866}};
static const gear_rect_t R_CAP[]    = {{12,3,8,3,0xE5566D},{12,6,11,1,0xB8344A}};
static const gear_rect_t R_BEANIE[] = {{12,3,8,4,0x6FB2F2},{15,1,2,2,0xFFFFFF},{12,6,8,1,0x2C6BE5}};
static const gear_rect_t R_CROWN[]  = {{12,4,8,3,0xF2C230},{12,2,1,2,0xF2C230},{15,2,2,2,0xF2C230},{19,2,1,2,0xF2C230},{15,5,2,1,0xE5566D}};
static const gear_rect_t R_ORANGE[] = {SCARF(0xF2994A, 0xC96F1E)};
static const gear_rect_t R_TEAL[]   = {SCARF(0x22A6A1, 0x157A76)};
static const gear_rect_t R_RED[]    = {SCARF(0xE5566D, 0xB8344A)};
static const gear_rect_t R_BLUE[]   = {SPECS(C_BLUE)};
static const gear_rect_t R_PINKG[]  = {SPECS(C_PINK)};
static const gear_rect_t R_SHADES[] = {{10,12,5,5,0x04193F},{17,12,5,5,0x04193F},{15,13,2,1,0x04193F}};

#define ITEM(n, lvl, r) { n, lvl, r, (int)(sizeof(r) / sizeof((r)[0])) }
#define MAX_ITEMS 4
static const gear_item_t ITEMS[GEAR_CAT_COUNT][MAX_ITEMS] = {
    [GEAR_HAT]     = { ITEM("Sprout", 1, R_SPROUT), ITEM("Cap", 1, R_CAP), ITEM("Beanie", 1, R_BEANIE), ITEM("Crown", 4, R_CROWN) },
    [GEAR_SCARF]   = { ITEM("Orange scarf", 1, R_ORANGE), ITEM("Teal scarf", 1, R_TEAL), ITEM("Red scarf", 1, R_RED) },
    [GEAR_GLASSES] = { ITEM("Blue glasses", 1, R_BLUE), ITEM("Pink glasses", 1, R_PINKG), ITEM("Sunglasses", 1, R_SHADES) },
};

int gear_item_count(gear_cat_t cat)
{
    int n = 0;
    while (n < MAX_ITEMS && ITEMS[cat][n].name) n++;
    return n;
}

const char *gear_item_name(gear_cat_t cat, int item) { return ITEMS[cat][item].name; }

bool gear_item_unlocked(const pet_state_t *pet, gear_cat_t cat, int item)
{
    return pet->level >= ITEMS[cat][item].min_level;
}

#define SCALES 2   /* scale 3 and scale 4 */
const lv_image_dsc_t *gear_image(gear_cat_t cat, int item, int scale, int32_t *x, int32_t *y)
{
    static lv_image_dsc_t dsc[GEAR_CAT_COUNT][MAX_ITEMS][SCALES];
    static int16_t ox[GEAR_CAT_COUNT][MAX_ITEMS], oy[GEAR_CAT_COUNT][MAX_ITEMS];
    const gear_item_t *it = &ITEMS[cat][item];
    lv_image_dsc_t *d = &dsc[cat][item][scale - 3];

    int x0 = 32, y0 = 32, x1 = 0, y1 = 0;
    for (int i = 0; i < it->rect_count; i++) {
        const gear_rect_t *r = &it->rects[i];
        if (r->x < x0) x0 = r->x;
        if (r->y < y0) y0 = r->y;
        if (r->x + r->w > x1) x1 = r->x + r->w;
        if (r->y + r->h > y1) y1 = r->y + r->h;
    }
    ox[cat][item] = x0; oy[cat][item] = y0;

    if (!d->data) {
        const int ow = (x1 - x0) * scale, oh = (y1 - y0) * scale;
        uint8_t *out = lv_malloc(ow * oh * 4);
        LV_ASSERT_MALLOC(out);
        memset(out, 0, ow * oh * 4);
        for (int i = 0; i < it->rect_count; i++) {
            const gear_rect_t *r = &it->rects[i];
            for (int py = (r->y - y0) * scale; py < (r->y - y0 + r->h) * scale; py++) {
                for (int px = (r->x - x0) * scale; px < (r->x - x0 + r->w) * scale; px++) {
                    uint8_t *p = &out[(py * ow + px) * 4];   /* B, G, R, A */
                    p[0] = r->rgb & 0xFF; p[1] = (r->rgb >> 8) & 0xFF;
                    p[2] = (r->rgb >> 16) & 0xFF; p[3] = 0xFF;
                }
            }
        }
        d->header.magic = LV_IMAGE_HEADER_MAGIC;
        d->header.cf = LV_COLOR_FORMAT_ARGB8888;
        d->header.w = ow; d->header.h = oh; d->header.stride = ow * 4;
        d->data_size = ow * oh * 4;
        d->data = out;
    }
    if (x) *x = ox[cat][item] * scale;
    if (y) *y = oy[cat][item] * scale;
    return d;
}
