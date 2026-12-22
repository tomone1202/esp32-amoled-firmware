/* 紙娃娃系統實作：見 hero.h。所有圖都是 16x16 字元格，字元是色盤代號，
 * A/C/W/M 等「主色」在繪製時依裝備家族/屬性/職業解析成實際顏色，暗面與亮面由主色推導。
 * 不用 transform，放大預覽就是每像素畫 2x2。 */
#include "hero.h"
#include "pix.h"
#include <stddef.h>

/* 屬性色（與規格第 2 節相同）：物 火 冰 雷 毒 暗 */
static const uint32_t EL_RGB[6] = { 0xC8D0E0, 0xF06030, 0x70C8F8, 0xF8E040, 0x7BD747, 0xA060E0 };
/* 稀有度色（與 game.c RA_COLOR 相同）：生鏽 優良 稀有 史詩 傳說 神話 永恆 */
static const uint32_t RA_RGB[7] = { 0xB8B8C0, 0x58C858, 0x4890F8, 0xB060F0, 0xF8A030, 0xF8D030, 0xFF9FF3 };

static uint32_t dk(uint32_t c) { return (c >> 1) & 0x7F7F7F; }
static uint32_t lt(uint32_t c)
{
    uint32_t r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    r += (255 - r) / 3; g += (255 - g) / 3; b += (255 - b) / 3;
    return (r << 16) | (g << 8) | b;
}
static uint32_t mix2(uint32_t a, uint32_t b)
{
    uint32_t r = (((a >> 16) & 0xFF) + ((b >> 16) & 0xFF)) / 2;
    uint32_t g = (((a >> 8) & 0xFF) + ((b >> 8) & 0xFF)) / 2;
    uint32_t bl = ((a & 0xFF) + (b & 0xFF)) / 2;
    return (r << 16) | (g << 8) | bl;
}

/* 解析後的色盤 */
typedef struct {
    uint32_t armor, armor_dk, armor_lt;
    uint32_t cloth, cloth_dk;
    uint32_t weap, weap_dk;
    uint32_t helm, helm_dk;
    uint32_t jewel, hair, cape, weap_lt;
} hpal_t;

static uint32_t pal_of(char ch, const hpal_t * p)
{
    switch(ch) {
        case 'k': return 0x283040;
        case 's': return 0xF2C894;
        case 'S': return 0xD89A62;
        case 'w': return 0xF4F6FF;
        case 'H': return p->hair;
        case 'A': return p->armor;
        case 'a': return p->armor_dk;
        case 'L': return p->armor_lt;
        case 'C': return p->cloth;
        case 'c': return p->cloth_dk;
        case 'W': return p->weap;
        case 'O': return p->weap_lt;
        case 'V': return p->weap_dk;
        case 'M': return p->helm;
        case 'm': return p->helm_dk;
        case 'J': return p->jewel;
        case 'R': return p->cape;
        case 'N': return 0xE8E0C8;   /* 骨白（角盔的角） */
        case 'G': return 0xF8D030;
        case 'g': return 0xC89818;
        case 'B': return 0x5A4028;
        case 'b': return 0x8A6134;
        default: return PIX_NONE;
    }
}

static void grid_draw(int x, int y, int sc, const char * const * rows, int n, const hpal_t * p)
{
    for(int r = 0; r < n; r++) {
        const char * row = rows[r];
        if(!row) continue;
        for(int c = 0; row[c]; c++) {
            uint32_t col = pal_of(row[c], p);
            if(col != PIX_NONE) pix_fill(x + c * sc, y + r * sc, sc, sc, col);
        }
    }
}
static void hpx(int x, int y, int sc, int cx, int cy, uint32_t col)
{
    pix_fill(x + cx * sc, y + cy * sc, sc, sc, col);
}

/* ================= 本體（16x16，A 格與 B 格只有腿部不同） ================= */
static const char * const BODY_WAR_A[16] = {
    "................",
    ".....kkkkkk.....",
    "....khhhhhhk....",
    "....khsssshk....",
    "....kssssssk....",
    "....kskssksk....",
    "....kksssskk....",
    "..kkAAAAAAAAkk..",
    "..aAkAAAAAAkAa..",
    "..aAAAAAAAAAAa..",
    "..aAAALLLLAAAa..",
    "..ssBBBBBBBBss..",
    "....aa....aa....",
    "....aa....aa....",
    "....aa....aa....",
    "....BBB...BBB...",
};
static const char * const BODY_WAR_B[16] = {
    "................",
    ".....kkkkkk.....",
    "....khhhhhhk....",
    "....khsssshk....",
    "....kssssssk....",
    "....kskssksk....",
    "....kksssskk....",
    "..kkAAAAAAAAkk..",
    "..aAkAAAAAAkAa..",
    "..aAAAAAAAAAAa..",
    "..aAAALLLLAAAa..",
    "..ssBBBBBBBBss..",
    "....aa....aa....",
    "...aa......aa...",
    "...aa......aa...",
    "..BBB......BBB..",
};
static const char * const BODY_ROG_A[16] = {
    "................",
    ".....kkkkkk.....",
    "....kCCCCCCk....",
    "....kCssssCk....",
    "....kcssssck....",
    "....kskssksk....",
    "....kksssskk....",
    "...kkCCCCCCkk...",
    "...cCCCCCCCCc...",
    "...cCAAAAAACc...",
    "...cCAAAAAACc...",
    "...ssBBBBBBss...",
    ".....aa..aa.....",
    ".....aa..aa.....",
    ".....aa..aa.....",
    ".....BBB.BBB....",
};
static const char * const BODY_ROG_B[16] = {
    "................",
    ".....kkkkkk.....",
    "....kCCCCCCk....",
    "....kCssssCk....",
    "....kcssssck....",
    "....kskssksk....",
    "....kksssskk....",
    "...kkCCCCCCkk...",
    "...cCCCCCCCCc...",
    "...cCAAAAAACc...",
    "...cCAAAAAACc...",
    "...ssBBBBBBss...",
    ".....aa..aa.....",
    "....aa....aa....",
    "....aa....aa....",
    "....BBB...BBB...",
};
static const char * const BODY_MAG_A[16] = {
    "................",
    ".....kkkkkk.....",
    "....kHHHHHHk....",
    "....kHssssHk....",
    "....kssssssk....",
    "....kskssksk....",
    "....kksssskk....",
    "...kkCCCCCCkk...",
    "...cCCCCCCCCc...",
    "...cCAAAAAACc...",
    "..ccAAAAAAAAcc..",
    "..cAAAAAAAAAAc..",
    "..cAAAAAAAAAAc..",
    ".ccAAAAAAAAAAcc.",
    ".ccAAAAAAAAAAcc.",
    ".kkAAAAAAAAAAkk.",
};
static const char * const BODY_MAG_B[16] = {
    "................",
    ".....kkkkkk.....",
    "....kHHHHHHk....",
    "....kHssssHk....",
    "....kssssssk....",
    "....kskssksk....",
    "....kksssskk....",
    "...kkCCCCCCkk...",
    "...cCCCCCCCCc...",
    "...cCAAAAAACc...",
    "..ccAAAAAAAAcc..",
    "..cAAAAAAAAAAc..",
    "..cAAAAAAAAAAc..",
    ".ccAAAAAAAAAAcc.",
    "..ccAAAAAAAAAcc.",
    "..kkAAAAAAAAkk..",
};
/* 頭髮色：戰士棕、盜賊幾乎被兜帽蓋住、法師銀 */
static const uint32_t HAIR_RGB[3] = { 0x7A4A21, 0x3A3A44, 0xD8DCE8 };
/* 職業布料基本色（未轉職） */
static const uint32_t CLOTH_BASE[3] = { 0x707A8C, 0x4A7A4F, 0x5A4A9A };
/* 分支主色 [職業][分支]：戰士 紅狂戰/藍騎士、盜賊 紫刺客/綠遊俠、法師 橙焰法/青冰法 */
static const uint32_t BRANCH_RGB[3][2] = {
    { 0xC03A30, 0x3868C8 }, { 0x7A3AA0, 0x2E9A6A }, { 0xE06A28, 0x38B8D8 }
};
/* 披風（在二轉以上或穿披風飾品時畫在本體後面） */
static const char * const CAPE_GRID[16] = {
    "", "", "", "", "", "",
    "...cc......cc...",
    "...cc......cc...",
    "..cc........cc..",
    "..cc........cc..",
    "..cc........cc..",
    "..cc........cc..",
    "..cc........cc..",
    ".ccc........ccc.",
    ".ccc........ccc.",
    ".ccc........ccc.",
};

/* ================= 鎧甲疊圖（蓋在本體軀幹區） ================= */
static const char * const ARM_LEATHER[16] = {
    "", "", "", "", "", "", "",
    "",
    "..LL........LL..",
    "....aaaaaaaa....",
    "......G..G......",
    "", "", "", "", "",
};
static const char * const ARM_CHAIN[16] = {
    "", "", "", "", "", "", "",
    "",
    "..AAaAAaAAaAAA..",
    "..AaAAaAAaAAaA..",
    "..AAaAAaAAaAAA..",
    "", "", "", "", "",
};
static const char * const ARM_PLATE[16] = {
    "", "", "", "", "", "", "",
    "..kkLLLLLLLLkk..",
    "..aALLLLLLLAa...",
    "..aALLAAAALLAa..",
    "..aALLAAAALLAa..",
    "", "", "", "", "",
};
static const char * const ARM_ROBE[16] = {
    "", "", "", "", "", "", "", "",
    "", "",
    "..ccAAAAAAAAcc..",
    "..cAAAAAAAAAAc..",
    "..cAAAAAAAAAAc..",
    ".ccAAAAAAAAAAcc.",
    ".ccAAAAAAAAAAcc.",
    ".kkGGGGGGGGGGkk.",
};
/* 鎧甲材質色：布 皮 鎖 板 袍 */
static const uint32_t ARMOR_MAT[5] = { 0xB0A58E, 0x9A6A3C, 0x9AA4B4, 0xC8D2E2, 0x6A5AA8 };

/* ================= 頭盔疊圖 ================= */
static const char * const HELM_CAP[16] = {
    "",
    ".....kkkkkk.....",
    "....kMMMMMMk....",
    "...kMMMMMMMMk...",
    "", "", "", "", "", "", "", "", "", "", "", "",
};
static const char * const HELM_HOOD[16] = {
    "",
    ".....kkkkkk.....",
    "....kMMMMMMk....",
    "....kMssssMk....",
    "....kMssssMk....",
    "....kMssssMk....",
    "....kkMssMkk....",
    "", "", "", "", "", "", "", "", "",
};
static const char * const HELM_FULL[16] = {
    "",
    ".....kkkkkk.....",
    "....kMMMMMMk....",
    "....kMMMMMMk....",
    "....kMMMMMMk....",
    "....kMkkkkMk....",
    "....kkMMMMkk....",
    ".....kMMMMk.....",
    "", "", "", "", "", "", "", "",
};
static const char * const HELM_HORN[16] = {
    "",
    "..N..kkkkkk..N..",
    "..NN.kMMMMk.NN..",
    "....kMMMMMMk....",
    "....kMmmmmMk....",
    "", "", "", "", "", "", "", "", "", "", "",
};
static const char * const HELM_CROWN[16] = {
    "....G.G..G.G....",
    "....kGGGGGGk....",
    "....kGJGJGJk....",
    "....kkkkkkkk....",
    "", "", "", "", "", "", "", "", "", "", "", "",
};
static const char * const HELM_WIZ[16] = {
    ".......kk.......",
    "......kMMk......",
    "......kMMk......",
    ".....kMMMMk.....",
    ".....kMGGMk.....",
    "...kkMMMMMMkk...",
    "...kmmmmmmmmk...",
    "", "", "", "", "", "", "", "", "",
};

/* ================= 武器疊圖（右手，W=刃/主色 V=暗面 G=金 B=柄） ================= */
/* 每種兩格：idle（直立）與 attack（揮出） */
static const char * const WPN_SWORD_I[16] = {
    "", "", "",
    "............WV..",
    "............WV..",
    "............WV..",
    "............WV..",
    "............WV..",
    "...........GGGG.",
    "............BB..",
    "............BB..",
    "...........GG...",
    "", "", "", "",
};
static const char * const WPN_SWORD_A[16] = {
    "", "", "", "", "",
    "..............w.",
    "...........GG...",
    "...........GBWWW",
    "..............WV",
    "", "", "", "", "", "", "",
};
static const char * const WPN_AXE_I[16] = {
    "", "", "",
    "............WWWW",
    "...........BWWWV",
    "...........BWW..",
    "...........BB...",
    "...........B....",
    "...........B....",
    "...........B....",
    "...........B....",
    "...........B....",
    "", "", "", "",
};
static const char * const WPN_AXE_A[16] = {
    "", "", "", "", "", "", "",
    "...........B....",
    "...........BWWWW",
    "............WWWV",
    "............WW..",
    "", "", "", "", "",
};
static const char * const WPN_SPEAR_I[16] = {
    ".............W..",
    "............WWW.",
    ".............W..",
    ".............B..",
    ".............B..",
    ".............B..",
    ".............B..",
    ".............B..",
    ".............B..",
    ".............B..",
    ".............B..",
    ".............B..",
    ".............B..",
    ".............B..",
    "", "",
};
static const char * const WPN_SPEAR_A[16] = {
    "", "", "", "", "", "", "", "",
    "...........B....",
    "...........BBBBW",
    "..............V.",
    "", "", "", "", "",
};
static const char * const WPN_DAGGER_I[16] = {
    "", "", "", "", "", "", "",
    "............WV..",
    "............WV..",
    "...........GGG..",
    "............B...",
    "...........G....",
    "", "", "", "",
};
static const char * const WPN_DAGGER_A[16] = {
    "", "", "", "", "", "", "", "",
    "...........G....",
    "...........BWW..",
    ".............WV.",
    "", "", "", "", "",
};
static const char * const WPN_BOW_I[16] = {
    "", "", "",
    "...........WW...",
    "..........W..W..",
    "..........W...W.",
    "..........W...W.",
    ".........BWWWW..",
    "..........W...W.",
    "..........W...W.",
    "..........W..W..",
    "...........WW...",
    "", "", "", "",
};
static const char * const WPN_BOW_A[16] = {
    "", "", "",
    "...........WW...",
    "..........W..W..",
    "..........W...W.",
    "..........W...W.",
    ".........BWWWWWW",
    "..........W...W.",
    "..........W...W.",
    "..........W..W..",
    "...........WW...",
    "", "", "", "",
};
static const char * const WPN_STAFF_I[16] = {
    "",
    "...........kkk..",
    "..........kOOOk.",
    "...........kOk..",
    "...........B....",
    "...........B....",
    "...........B....",
    "...........B....",
    "...........B....",
    "...........B....",
    "...........B....",
    "...........B....",
    "...........B....",
    "...........B....",
    "", "",
};
static const char * const WPN_STAFF_A[16] = {
    "", "", "", "", "", "",
    ".............w..",
    "...........BkWW.",
    "...........B....",
    "...........B....",
    "", "", "", "", "", "",
};
static const char * const WPN_WAND_I[16] = {
    "", "", "", "",
    ".............W..",
    "............WwW.",
    ".............B..",
    ".............B..",
    ".............B..",
    "", "", "", "", "", "", "",
};
static const char * const WPN_WAND_A[16] = {
    "", "", "", "", "", "", "", "",
    "..............w.",
    "...........BBWW.",
    ".............w..",
    "", "", "", "", "",
};
static const char * const WPN_HAMMER_I[16] = {
    "", "", "",
    "..........WWWWW.",
    "..........WVVVW.",
    "..........WWWWW.",
    "............B...",
    "............B...",
    "............B...",
    "............B...",
    "............B...",
    "............B...",
    "............B...",
    "", "", "",
};
static const char * const WPN_HAMMER_A[16] = {
    "",
    "...........w....",
    "..........WWWWW.",
    "..........WWWWW.",
    "...........B....",
    "...........B....",
    "..........B.....",
    "", "", "", "", "", "", "", "", "",
};
static const char * const * const WPN_IDLE[8] = {
    WPN_SWORD_I, WPN_AXE_I, WPN_SPEAR_I, WPN_DAGGER_I, WPN_BOW_I, WPN_STAFF_I, WPN_WAND_I, WPN_HAMMER_I
};
static const char * const * const WPN_ATK[8] = {
    WPN_SWORD_A, WPN_AXE_A, WPN_SPEAR_A, WPN_DAGGER_A, WPN_BOW_A, WPN_STAFF_A, WPN_WAND_A, WPN_HAMMER_A
};

/* ================= 外觀解析與主繪圖 ================= */
static void hero_draw_sc(int x, int y, int sc, int frame, bool attacking, const hero_look_t * L)
{
    int cls = L->cls < 3 ? L->cls : 0;
    int tier = L->tier > 3 ? 3 : L->tier;
    int branch = L->branch > 1 ? 1 : L->branch;
    hpal_t p;
    /* 布料：一轉以上用分支主色 */
    p.cloth = tier >= 1 ? BRANCH_RGB[cls][branch] : CLOTH_BASE[cls];
    p.cloth_dk = dk(p.cloth);
    p.hair = HAIR_RGB[cls];
    /* 鎧甲：沒穿用職業預設（戰士鎖甲灰、盜賊皮甲、法師長袍） */
    int a_fam = L->a_icon >= IA_CLOTH && L->a_icon <= IA_ROBE ? L->a_icon - IA_CLOTH : -1;
    uint32_t mat;
    if(a_fam >= 0) {
        mat = ARMOR_MAT[a_fam];
        if(L->a_elem >= 1 && L->a_elem < 6) mat = mix2(mat, EL_RGB[L->a_elem]);   /* 屬性鎧甲帶屬性色 */
    } else {
        a_fam = cls == 0 ? 2 : (cls == 1 ? 1 : 4);   /* 預設 CHAIN/LEATHER/ROBE */
        mat = cls == 2 ? p.cloth : ARMOR_MAT[a_fam];
    }
    p.armor = mat; p.armor_dk = dk(mat); p.armor_lt = lt(mat);
    /* 武器：屬性色；物理用鋼色 */
    p.weap = (L->w_elem >= 1 && L->w_elem < 6) ? EL_RGB[L->w_elem] : 0xD8E2F0;
    p.weap_dk = dk(p.weap); p.weap_lt = lt(p.weap);
    /* 頭盔：屬性色優先，否則材質色（皮帽棕、兜帽布色、全罩/角盔鋼、王冠金、法師帽布色） */
    int h_fam = L->h_icon >= IH_CAP && L->h_icon <= IH_WIZARD ? L->h_icon - IH_CAP : -1;
    uint32_t hm = 0xB8C2D2;
    if(h_fam == 0) hm = 0x9A6A3C;
    else if(h_fam == 1 || h_fam == 5) hm = p.cloth;
    else if(h_fam == 4) hm = 0xF8D030;
    if(L->h_elem >= 1 && L->h_elem < 6 && h_fam != 4) hm = EL_RGB[L->h_elem];
    p.helm = hm; p.helm_dk = dk(hm);
    p.jewel = (L->c_elem >= 1 && L->c_elem < 6) ? EL_RGB[L->c_elem] : 0xF4F6FF;
    p.cape = p.cloth_dk;

    bool has_cape = tier >= 2 || L->c_icon == IC_CAPE;
    /* 飾品光環（腳下）：先畫，角色站在環上 */
    if(L->c_icon == IC_HALO) {
        uint32_t rc = RA_RGB[L->c_rar < 7 ? L->c_rar : 0];
        for(int i = 2; i <= 13; i++) hpx(x, y, sc, i, 15, rc);
        hpx(x, y, sc, 1, 14, rc); hpx(x, y, sc, 14, 14, rc);
        hpx(x, y, sc, 2, 14, dk(rc)); hpx(x, y, sc, 13, 14, dk(rc));
    }
    if(has_cape) grid_draw(x, y, sc, CAPE_GRID, 16, &p);
    /* 本體 */
    const char * const * body = cls == 0 ? (frame ? BODY_WAR_B : BODY_WAR_A)
                              : cls == 1 ? (frame ? BODY_ROG_B : BODY_ROG_A)
                                         : (frame ? BODY_MAG_B : BODY_MAG_A);
    grid_draw(x, y, sc, body, 16, &p);
    /* 二轉以上：肩部金邊 */
    if(tier >= 2) {
        hpx(x, y, sc, 3, 7, 0xF8D030); hpx(x, y, sc, 12, 7, 0xF8D030);
        hpx(x, y, sc, 4, 7, 0xF8D030); hpx(x, y, sc, 11, 7, 0xF8D030);
    }
    /* 鎧甲疊圖（布衣無疊圖，靠顏色區分） */
    const char * const * ag = NULL;
    if(a_fam == 1) ag = ARM_LEATHER;
    else if(a_fam == 2) ag = ARM_CHAIN;
    else if(a_fam == 3) ag = ARM_PLATE;
    else if(a_fam == 4) ag = ARM_ROBE;
    if(ag) grid_draw(x, y, sc, ag, 16, &p);
    /* 頭盔疊圖 */
    const char * const * hg = NULL;
    if(h_fam == 0) hg = HELM_CAP;
    else if(h_fam == 1) hg = HELM_HOOD;
    else if(h_fam == 2) hg = HELM_FULL;
    else if(h_fam == 3) hg = HELM_HORN;
    else if(h_fam == 4) hg = HELM_CROWN;
    else if(h_fam == 5) hg = HELM_WIZ;
    if(hg) grid_draw(x, y, sc, hg, 16, &p);
    /* 武器疊圖 */
    if(L->w_icon <= IW_HAMMER) {
        grid_draw(x, y, sc, attacking ? WPN_ATK[L->w_icon] : WPN_IDLE[L->w_icon], 16, &p);
        if(L->w_rar >= 3 || L->w_plus >= 7) {   /* 史詩以上或強化 +7 以上：刃上閃光（隨步態換位置） */
            if(frame) { hpx(x, y, sc, 15, 3, 0xFFFFFF); hpx(x, y, sc, 13, 1, 0xF8D030); }
            else { hpx(x, y, sc, 14, 2, 0xFFFFFF); hpx(x, y, sc, 15, 4, 0xF8D030); }
        }
    }
    /* 飾品效果：戒指（手上金點）、護符（胸前墜飾） */
    if(L->c_icon == IC_RING) {
        hpx(x, y, sc, 2, 11, 0xF8D030); hpx(x, y, sc, 13, 11, 0xF8D030);
    } else if(L->c_icon == IC_AMULET) {
        hpx(x, y, sc, 7, 8, 0xF8D030); hpx(x, y, sc, 8, 8, 0xF8D030);
        hpx(x, y, sc, 7, 9, p.jewel); hpx(x, y, sc, 8, 9, p.jewel);
    }
    /* 覺醒：頭上光環 */
    if(tier >= 3) {
        uint32_t hc = lt(BRANCH_RGB[cls][branch]);
        for(int i = 4; i <= 11; i++) hpx(x, y, sc, i, 0, i == 4 || i == 11 ? dk(hc) : hc);
    }
}

void hero_draw_look(int x, int y, int frame, bool attacking, const hero_look_t * look)
{
    hero_draw_sc(x, y, 1, frame & 1, attacking, look);
}
void hero_draw_look_big(int x, int y, const hero_look_t * look)
{
    hero_draw_sc(x, y, 2, 0, false, look);
}

/* ================= 8x8 家族圖示 ================= */
static const char * const IC8_SWORD[8] = { "....XX..", "....XX..", "....XX..", "....XX..", "..GGGG..", "...BB...", "...BB...", "...GG..." };
static const char * const IC8_AXE[8] = { "..XXXX..", ".XXXXXx.", "XXBBB...", "..BB....", "..BB....", "..BB....", "..BB....", "........" };
static const char * const IC8_SPEAR[8] = { "....X...", "...XXX..", "....X...", "....B...", "....B...", "....B...", "....B...", "....B..." };
static const char * const IC8_DAGGER[8] = { "....XX..", "....XX..", "....XX..", "...GG...", "...BB...", "...BB...", "..GG....", "........" };
static const char * const IC8_BOW[8] = { "...XX...", "..X..X..", ".X....X.", "X......X", "X......X", ".X....X.", "..X..X..", "...XX..." };
static const char * const IC8_STAFF[8] = { "..XXX...", ".XXXXX..", "..XXX...", "...B....", "...B....", "...B....", "...B....", "...B...." };
static const char * const IC8_WAND[8] = { "....X.X.", "..X.XX..", "....BB..", "...BB...", "...BB...", "..BB....", ".BB.....", "........" };
static const char * const IC8_HAMMER[8] = { ".XXXXX..", "XXXXXXX.", "XXXXXXX.", "..BBB...", "..BB....", "..BB....", "..BB....", "........" };
static const char * const IC8_CAP[8] = { "........", "..XXXX..", ".XXXXXX.", "XXXXXXXX", "........", "........", "........", "........" };
static const char * const IC8_HOOD[8] = { "..XXXX..", ".XXXXXX.", "XXkXXkXX", "XXxxxxXX", ".XxxxxX.", "..XXXX..", "........", "........" };
static const char * const IC8_FULLHELM[8] = { "..XXXX..", ".XXXXXX.", "XXXXXXXX", "XXkkkkXX", "XXXXXXXX", ".XXXXXX.", "..XXXX..", "........" };
static const char * const IC8_HORN[8] = { "X..XX..X", "XX.XX.XX", ".XXXXXX.", "XXXXXXXX", ".XXXXXX.", "........", "........", "........" };
static const char * const IC8_CROWN[8] = { "........", "X.X..X.X", "XXXXXXXX", "XGXGXGXX", "XXXXXXXX", ".XXXXXX.", "........", "........" };
static const char * const IC8_WIZARD[8] = { "....X...", "...XXX..", "...XXX..", "...XXX..", "..XXXXX.", "XXXXXXXX", "........", "........" };
static const char * const IC8_CLOTH[8] = { ".XX..XX.", "XXXXXXXX", "XXXXXXXX", ".XXXXXX.", ".XXXXXX.", "..XXXX..", "..XXXX..", "........" };
static const char * const IC8_LEATHER[8] = { ".XX..XX.", "XXXXXXXX", "XXxxxxXX", ".XXXXXX.", ".XXGGXX.", "..XXXX..", "..XXXX..", "........" };
static const char * const IC8_CHAIN[8] = { ".XX..XX.", "XxXxXxXx", "xXxXxXxX", "XxXxXxXx", "xXxXxXxX", ".XxXxX..", "..XxX...", "........" };
static const char * const IC8_PLATE[8] = { ".XX..XX.", "XXXXXXXX", "XXLLLLXX", "XXLLLLXX", ".XXXXXX.", "..XXXX..", "..XXXX..", "........" };
static const char * const IC8_ROBE[8] = { ".XX..XX.", "XXXXXXXX", "XXXXXXXX", "XXXXXXXX", "XXXXXXXX", "XX.XX.XX", "XX.XX.XX", "........" };
static const char * const IC8_RING[8] = { "........", "...GG...", "..G..G..", "..G..G..", "...GG...", "....J...", "........", "........" };
static const char * const IC8_AMULET[8] = { "...G....", "....G...", "...XXX..", "..XJJJX.", "..XJJJX.", "...XXX..", "........", "........" };
static const char * const IC8_CAPE[8] = { ".XXX....", "XXXX....", "XXXXX...", "XXXXX...", "XXXX....", "XXXX....", "XXX.....", "........" };
static const char * const IC8_HALO[8] = { "........", ".GGGGG..", "G.....G.", ".GGGGG..", "........", "........", "........", "........" };
static const char * const * const ICON8[ICON_KINDS] = {
    IC8_SWORD, IC8_AXE, IC8_SPEAR, IC8_DAGGER, IC8_BOW, IC8_STAFF, IC8_WAND, IC8_HAMMER,
    IC8_CAP, IC8_HOOD, IC8_FULLHELM, IC8_HORN, IC8_CROWN, IC8_WIZARD,
    IC8_CLOTH, IC8_LEATHER, IC8_CHAIN, IC8_PLATE, IC8_ROBE,
    IC8_RING, IC8_AMULET, IC8_CAPE, IC8_HALO
};

void gear_icon_draw(int x, int y, int icon, int elem, int rarity)
{
    if(icon < 0 || icon >= ICON_KINDS) return;
    uint32_t main;
    if(icon <= IW_HAMMER) main = (elem >= 1 && elem < 6) ? EL_RGB[elem] : 0xD8E2F0;         /* 武器：屬性色/鋼色 */
    else if(icon <= IH_WIZARD) {                                                              /* 頭盔 */
        if(icon == IH_CROWN) main = 0xF8D030;
        else if(icon == IH_CAP) main = 0x9A6A3C;
        else if(icon == IH_HOOD) main = 0x4A7A4F;
        else if(icon == IH_WIZARD) main = 0x5A4A9A;
        else main = 0xB8C2D2;
        if(elem >= 1 && elem < 6 && icon != IH_CROWN) main = EL_RGB[elem];
    }
    else if(icon <= IA_ROBE) main = ARMOR_MAT[icon - IA_CLOTH];                               /* 鎧甲：材質色 */
    else if(icon == IC_CAPE) main = 0x7A3A4A;                                                 /* 飾品 */
    else main = 0xF8D030;
    hpal_t p;
    p.armor = main; p.armor_dk = dk(main); p.armor_lt = lt(main);
    p.cloth = main; p.cloth_dk = dk(main);
    p.weap = main; p.weap_dk = dk(main);
    p.helm = main; p.helm_dk = dk(main);
    p.jewel = (elem >= 1 && elem < 6) ? EL_RGB[elem] : 0xF4F6FF;
    p.hair = main; p.cape = dk(main);
    /* 圖示字元借用 hpal：X=主色 x=暗 L=亮，其餘同 pal_of */
    for(int r = 0; r < 8; r++) {
        const char * row = ICON8[icon][r];
        for(int c = 0; row[c]; c++) {
            char ch = row[c];
            uint32_t col;
            if(ch == 'X') col = main;
            else if(ch == 'x') col = dk(main);
            else if(ch == 'L') col = lt(main);
            else col = pal_of(ch, &p);
            if(col != PIX_NONE) pix_px(x + c, y + r, col);
        }
    }
    if(rarity >= 3) {   /* 史詩以上閃光 */
        pix_px(x + 7, y + 1, 0xFFFFFF);
        pix_px(x + 6, y + 3, 0xF8D030);
    }
}

/* ================= 104 件 icon 暫存對照（依 GEAR_BASE 現行順序） ================= */
static const uint8_t GEAR_ICON_ASSIGN[104] = {
    /* 武器 0-25：木劍 短匕首 鐵劍 獵風弓 長槍 戰斧 木杖 巨鎚 火焰劍 寒冰刃 雷光弓 劇毒匕首 暗影匕首 騎士槍 龍骨斧 聖光杖 破曉之弓 烈焰巨斧 極冰魔杖 天雷戰鎚 瘟疫之觸 虛空魔杖 永恆法杖 星隕鎚 斬龍槍 滅世之劍 */
    IW_SWORD, IW_DAGGER, IW_SWORD, IW_BOW, IW_SPEAR, IW_AXE, IW_STAFF, IW_HAMMER,
    IW_SWORD, IW_SWORD, IW_BOW, IW_DAGGER, IW_DAGGER, IW_SPEAR, IW_AXE, IW_STAFF,
    IW_BOW, IW_AXE, IW_WAND, IW_HAMMER, IW_WAND, IW_WAND, IW_STAFF, IW_HAMMER,
    IW_SPEAR, IW_SWORD,
    /* 頭盔 26-51：布帽 皮帽 鐵盔 銅盔 戰盔 火焰頭冠 寒冰兜帽 雷電頭環 劇毒面具 暗影兜帽 騎士頭盔 龍鱗盔 聖者冠冕 破曉頭冠 烈焰戰盔 極冰王冠 天雷之冠 瘟疫兜帽 虛空面具 永恆冠冕 星辰頭冠 斬龍頭盔 滅世王冠 守護頭盔 賢者之帽 勇者頭盔 */
    IH_CAP, IH_CAP, IH_FULLHELM, IH_FULLHELM, IH_FULLHELM, IH_CROWN, IH_HOOD, IH_CROWN,
    IH_FULLHELM, IH_HOOD, IH_FULLHELM, IH_HORN, IH_CROWN, IH_CROWN, IH_FULLHELM, IH_CROWN,
    IH_CROWN, IH_HOOD, IH_FULLHELM, IH_CROWN, IH_CROWN, IH_HORN, IH_CROWN, IH_FULLHELM,
    IH_WIZARD, IH_FULLHELM,
    /* 鎧甲 52-77：布衣 皮甲 鎖子甲 鐵鎧 板甲 火焰鎧甲 寒冰鎧甲 雷電鎧甲 劇毒鎧甲 暗影鎧甲 騎士鎧甲 龍鱗鎧甲 聖光鎧甲 破曉鎧甲 烈焰重鎧 極冰重鎧 天雷鎧甲 瘟疫鎧甲 虛空鎧甲 永恆鎧甲 星辰鎧甲 斬龍鎧甲 滅世鎧甲 守護鎧甲 賢者長袍 勇者鎧甲 */
    IA_CLOTH, IA_LEATHER, IA_CHAIN, IA_PLATE, IA_PLATE, IA_PLATE, IA_PLATE, IA_PLATE,
    IA_LEATHER, IA_LEATHER, IA_PLATE, IA_CHAIN, IA_PLATE, IA_PLATE, IA_PLATE, IA_PLATE,
    IA_PLATE, IA_LEATHER, IA_CHAIN, IA_PLATE, IA_CHAIN, IA_PLATE, IA_PLATE, IA_PLATE,
    IA_ROBE, IA_PLATE,
    /* 飾品 78-103：木戒指 銅戒指 銀項鍊 金耳環 火焰護符 寒冰吊墜 雷電寶珠 劇毒指環 暗影墜飾 騎士勳章 龍眼寶石 聖光護符 破曉墜飾 烈焰指環 極冰指環 天雷護符 瘟疫寶珠 虛空指環 永恆護符 星辰墜飾 斬龍勳章 滅世寶珠 守護護符 賢者指環 勇者勳章 幸運金幣 */
    IC_RING, IC_RING, IC_AMULET, IC_CAPE, IC_AMULET, IC_AMULET, IC_AMULET, IC_RING,
    IC_AMULET, IC_AMULET, IC_HALO, IC_AMULET, IC_AMULET, IC_RING, IC_RING, IC_AMULET,
    IC_AMULET, IC_RING, IC_AMULET, IC_AMULET, IC_HALO, IC_AMULET, IC_AMULET, IC_RING,
    IC_AMULET, IC_CAPE
};
uint8_t hero_gear_icon_for(int base)
{
    if(base < 0 || base >= 104) return ICON_NONE;
    return GEAR_ICON_ASSIGN[base];
}
