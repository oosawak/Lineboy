/* Original PSG score. One row is a note triplet, A/B/C, in semitones
   above C2. 255 rests. C is borrowed by a sound effect while needed. */
__sfr __at(0xA0) PSG_REG;
__sfr __at(0xA1) PSG_WRITE;
__sfr __at(0xA2) PSG_READ;
enum { T_TITLE, T_PLAY, T_BOSS, T_CLEAR, T_OVER };
enum { FX_NONE, FX_JUMP, FX_HIT, FX_ITEM, FX_STOMP };
#define R 255
static const unsigned char title_notes[][3] = {
    {36,12,24},{43,R,28},{46,19,31},{43,R,28},{38,14,26},{45,R,29},{48,21,33},{45,R,29},
    {34,10,22},{41,R,26},{45,17,29},{41,R,26},{36,12,24},{39,R,31},{43,19,28},{R,R,R},
    {36,12,24},{43,R,28},{48,19,31},{46,R,28},{38,14,26},{45,R,29},{50,21,33},{48,R,29},
    {41,17,29},{45,R,33},{48,24,36},{45,R,33},{39,15,27},{41,R,31},{36,12,24},{R,R,R}
};
static const unsigned char play_notes[][3] = {
    {36,12,24},{R,R,R},{43,12,27},{39,19,R},{36,12,31},{R,R,R},{46,19,27},{43,R,R},
    {38,14,26},{R,R,R},{45,14,29},{41,21,R},{38,14,33},{R,R,R},{48,21,29},{45,R,R},
    {34,10,22},{R,R,R},{41,10,26},{38,17,R},{34,10,29},{R,R,R},{45,17,26},{41,R,R},
    {39,15,27},{R,R,R},{46,15,31},{43,22,R},{41,17,29},{38,R,R},{36,12,24},{R,R,R}
};
static const unsigned char boss_notes[][3] = {
    {36,12,24},{37,12,30},{36,12,R},{42,18,24},{36,12,27},{39,15,30},{37,13,R},{R,R,R},
    {34,10,22},{35,10,28},{34,10,R},{40,16,22},{34,10,25},{37,13,28},{35,11,R},{R,R,R},
    {36,12,24},{42,12,30},{43,12,31},{42,18,30},{39,12,27},{37,15,30},{36,13,R},{R,R,R},
    {44,20,32},{43,19,R},{42,18,30},{41,17,R},{39,15,27},{37,13,R},{36,12,24},{R,R,R}
};
static const unsigned char clear_notes[][3] = {
    {36,12,24},{40,12,28},{43,19,31},{48,24,36},{52,24,40},{55,24,43},{48,24,36},{R,R,R}
};
static const unsigned char over_notes[][3] = {
    {39,15,27},{38,14,26},{36,12,24},{34,10,22},{31,7,19},{24,0,12},{R,R,R}
};
static const unsigned char (*const tunes[])[3] = {
    title_notes, play_notes, boss_notes, clear_notes, over_notes
};
static const unsigned char lengths[] = {32,32,32,8,7};
static const unsigned char cadence[] = {9,7,6,10,12};
/* 1.7897725 MHz / (16 * frequency), rounded; C2 through B6. */
static const unsigned int tones[] = {
    1710,1614,1524,1438,1357,1281,1209,1141,1077,1017,960,906,
    855,807,762,719,679,641,605,571,539,508,480,453,
    428,404,381,360,339,320,302,285,269,254,240,226,
    214,202,190,180,170,160,151,143,135,127,120,113,
    107,101,95,90,85,80,76,71,67,64,60,57
};
/* Pyxel's a3/c4, c3/a2, e4/g4/a4 and c2/a1/f1, adjusted for AY low range. */
static const unsigned char effects[][3] = {{0,0,0},{21,24,R},{12,9,R},{28,31,33},{12,9,5}};
static const unsigned char effect_speed[] = {0,6,5,4,10};

volatile unsigned char song, effect, vblank;
static unsigned char last_song, step, clock, effect_frame;
unsigned char effect_id;

static void psg(unsigned char r, unsigned char v) {
    PSG_REG = r; PSG_WRITE = v;
}

void audio_tick(void) {
    unsigned char c, note, vol, div, mixer = 0x38, j;
    unsigned int period;
    const unsigned char *row;
    ++vblank;
    if (song != last_song) {
        last_song = song; step = 0; clock = 0;
    }
    if (effect) { effect_id = effect; effect = 0; effect_frame = 0; }
    row = (step < lengths[song]) ? tunes[song][step] : 0;
    for (c = 0; c < 3; ++c) {
        note = row ? row[c] : R;
        vol = c ? 5 : 9;
        if (c == 2 && effect_id) {
            div = effect_speed[effect_id];
            j = effect_frame / div;
            note = effects[effect_id][j];
            vol = 13 - (effect_frame % div);
            if (effect_id == FX_HIT || effect_id == FX_STOMP) {
                mixer = 0x18;
                psg(6, 4 + effect_frame);
            }
        }
        if (note != R) {
            period = tones[note];
            psg(c * 2, (unsigned char)period);
            psg(c * 2 + 1, period >> 8);
        } else vol = 0;
        psg(8+c, vol);
    }
    PSG_REG = 7;
    psg(7, (PSG_READ & 0xC0) | mixer);
    if (effect_id && ++effect_frame >= effect_speed[effect_id] * 3) effect_id = 0;
    if (++clock >= cadence[song]) {
        clock = 0;
        if (step < lengths[song]) ++step;
        if (step == lengths[song] && song < T_CLEAR) step = 0;
    }
}
#undef R
