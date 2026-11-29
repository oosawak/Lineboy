/* V9958 SCREEN 5, page zero. The bitmap ends at 0x6A00. */
__sfr __at(0x98) VDATA;
__sfr __at(0x99) VCTRL;
__sfr __at(0x9A) VPAL;
__sfr __at(0x9B) VIND;

void screen5(void);
unsigned char stick(unsigned char id);
unsigned char trigger(unsigned char id);
void install_vblank(void);
void halt_frame(void);
void vram_out(const unsigned char *from, unsigned int bytes);

#define SAT 0x7600
#define SCT 0x7400
#define SPT 0x7800
#define VISIBLE_SPRITES 24

static unsigned char sat[VISIBLE_SPRITES * 4 + 1], colors[VISIBLE_SPRITES * 16];
static unsigned char sprites;

static void reg_raw(unsigned char reg, unsigned char v) {
    VCTRL = v; VCTRL = 0x80 | reg;
}

/* These functions are called from foreground only. H.TIMI touches no VDP
 * registers; guard the address latch against the BIOS ISR's status read. */
#define LOCK_VDP __asm di __endasm
#define UNLOCK_VDP __asm ei __endasm
static void vreg(unsigned char reg, unsigned char v) {
    LOCK_VDP;
    reg_raw(reg, v);
    UNLOCK_VDP;
}

static unsigned char busy(void) {
    unsigned char status;
    LOCK_VDP;
    reg_raw(15, 2);
    status = VCTRL;
    reg_raw(15, 0);
    UNLOCK_VDP;
    return status & 1;
}

static void hfill(unsigned char x, unsigned char y, unsigned int w,
                  unsigned char h, unsigned char color) {
    LOCK_VDP;
    reg_raw(17, 36);
    VIND = x; VIND = 0; VIND = y; VIND = 0;
    VIND = (unsigned char)w; VIND = (unsigned char)(w >> 8);
    VIND = h; VIND = 0; VIND = color * 17; VIND = 0; VIND = 0xC0;
    UNLOCK_VDP;
}

static void box(unsigned char x, unsigned char y, unsigned int w,
                unsigned char h, unsigned char color) {
    if (!w || !h) return;
    while (busy()) {}
    hfill(x, y, w, h, color);
}

static void vcopy(unsigned int addr, const unsigned char *from,
                  unsigned int bytes) {
    LOCK_VDP;
    reg_raw(14, addr >> 14);
    VCTRL = (unsigned char)addr;
    VCTRL = ((addr >> 8) & 63) | 64;
    vram_out(from, bytes);
    UNLOCK_VDP;
}

static void palette(const unsigned char *rgb) {
    unsigned char i;
    LOCK_VDP;
    reg_raw(16, 0);
    for (i = 0; i < 32; ++i) VPAL = *rgb++;
    UNLOCK_VDP;
}

static void sprite(int x, int y, unsigned char pat, unsigned char color) {
    unsigned char *p;
    if (sprites == VISIBLE_SPRITES || x < -15 || x > 255 || y < -15 || y > 207)
        return;
    if (x < 0) { x += 32; color |= 0x80; }
    p = sat + (sprites << 2);
    *p++ = (unsigned char)(y - 1);
    *p++ = (unsigned char)x;
    *p++ = pat << 2;
    *p = 0;
    p = colors + ((unsigned int)sprites << 4);
    *p++ = color; *p++ = color; *p++ = color; *p++ = color;
    *p++ = color; *p++ = color; *p++ = color; *p++ = color;
    *p++ = color; *p++ = color; *p++ = color; *p++ = color;
    *p++ = color; *p++ = color; *p++ = color; *p = color;
    ++sprites;
}

static void sprites_show(void) {
    unsigned int attr = (unsigned int)sprites << 2;
    sat[attr] = 216;
    while (busy()) {}
    if (sprites) vcopy(SCT, colors, (unsigned int)sprites << 4);
    vcopy(SAT, sat, attr + 1);
    sprites = 0;
}

static void scroll(unsigned int camera) {
    /* R26 moves left in eight-pixel units; R27 compensates to the right. */
    vreg(26, ((camera + 7) >> 3) & 31);
    vreg(27, (-camera) & 7);
}

static const unsigned char font[][7] = {
    {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30},
    {14,17,16,16,16,17,14}, {28,18,17,17,17,18,28},
    {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17},
    {14,4,4,4,4,4,14}, {7,2,2,2,2,18,12},
    {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17},
    {14,17,17,17,17,17,14}, {30,17,17,30,16,16,16},
    {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4},
    {17,17,17,17,17,17,14}, {17,17,17,17,17,10,4},
    {17,17,17,21,21,27,17}, {17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31},
    {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14},
    {14,17,1,2,4,8,31}, {30,1,1,14,1,1,30},
    {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8},
    {14,17,17,14,17,17,14}, {14,17,17,15,1,1,14}
};

static void text(unsigned char x, unsigned char y, const char *s,
                 unsigned char scale, unsigned char color) {
    unsigned char row, start, k, bits, ch;
    while ((ch = *s++)) {
        if (ch >= 'A' && ch <= 'Z') ch -= 'A';
        else if (ch >= '0' && ch <= '9') ch = ch - '0' + 26;
        else { x += scale * 6; continue; }
        for (row = 0; row < 7; ++row) {
            bits = font[ch][row];
            k = 0;
            while (k < 5) {
                if (!(bits & (16 >> k))) { ++k; continue; }
                start = k++;
                while (k < 5 && (bits & (16 >> k))) ++k;
                box(x + start * scale, y + row * scale, (k-start)*scale, scale, color);
            }
        }
        x += scale * 6;
    }
}

static unsigned char center_x(const char *s, unsigned char scale) {
    unsigned int width = 0;
    while (*s++) width += 6 * scale;
    if (width) width -= scale; /* No inter-letter gap after the last glyph. */
    return ((256 - width) >> 1) & 254;
}

static void centered(unsigned char y, const char *s, unsigned char scale,
                     unsigned char color) {
    text(center_x(s, scale), y, s, scale, color);
}
