/* 搜打撤＋掉寶（放置型像素遊戲）v2 — 長期養成版
 * 核心循環照 HANDOFF 第 5 節；v2 加上：職業（戰士／盜賊／法師）、等級與經驗、
 * 技能樹（每職 15 技能）、轉職（一轉／二轉／覺醒）、輪迴（星塵永久加成）、
 * 無限深度分區與 BOSS、存檔（模擬器寫 save.dat，板子之後換 NVS）。
 * 畫布 120x120（pix 庫），200ms 一格、每 5 格走一步。
 */
#include <string.h>
#include <stdio.h>
#include <time.h>
#include "lvgl/lvgl.h"
#include "pix.h"
#include "game.h"
#include "hero.h"
#ifdef ESP_PLATFORM
#include "esp_log.h"
#include "nvs.h"
#endif




static const char * const MERCHANT[16] = {   /* 商人：寬帽、長袍、背包 */
    "................",
    "......kkkk......",
    ".....kOOOOk.....",
    "...kkkOOOOkkk...",
    "..kOOOOOOOOOOk..",
    "....kssssssk....",
    "....ksksskssk...",
    ".....ksssssk....",
    "..kkkooooookk...",
    ".kOOkooYYoooosk.",
    ".kOOkoooooook...",
    ".kOOkoYYYYook...",
    "..kkkooooooook..",
    "....kooooooook..",
    "....kkkkkkkkk...",
    ".....kk...kk....",
};
static const char * const CHEST[16] = {
    "................",
    "................",
    "................",
    "..kkkkkkkkkkkk..",
    ".koooooooooyoOk.",
    ".koOOooooOOoyok.",
    ".kkkkkkyykkkkkk.",
    ".koooooyyyoOook.",
    ".koOOooykyoOook.",
    ".koooooyyyoOook.",
    "..kkkkkkkkkkkk..",
    "................",
    "................",
    "................",
    "................",
    "................",
};

static const char * const TORCH[16] = {   /* 8 寬，靠左半邊畫 */
    "...ff...",
    "..fyyf..",
    "..yyyy..",
    "...ff...",
    "...oo...",
    "...oo...",
    "...OO...",
    "...kk...",
    "........",
    "........",
    "........",
    "........",
    "........",
    "........",
    "........",
    "........",
};

static const char * const FIRE1[16] = {   /* 營火 16 寬，兩幀交替 */
    ".......f........",
    "......fyf.......",
    "......yyy.......",
    ".....fyyyf......",
    ".....yyyyy......",
    "....fyyyyyf.....",
    "....yyyyyyy.....",
    "...fyyyyyyyf....",
    "..OOyyyyyyyOO...",
    ".OoOOoooooOOoO..",
    "..OOoooooooOO...",
    "....kkkkkkkk....",
    "................",
    "................",
    "................",
    "................",
};

static const char * const FIRE2[16] = {
    "......f.........",
    ".....fyf....f...",
    ".....yyy...fyf..",
    "....fyyyf..yyy..",
    "....yyyyyf.yyy..",
    "...fyyyyyyyyyf..",
    "...yyyyyyyyyy...",
    "..fyyyyyyyyyf...",
    "..OOyyyyyyyOO...",
    ".OoOOoooooOOoO..",
    "..OOoooooooOO...",
    "....kkkkkkkk....",
    "................",
    "................",
    "................",
    "................",
};

/* ---------------- 8x8 圖示 ---------------- */
static const char * const IC_HEART[8] = {
    ".rr..rr.",
    "rrrrrrrr",
    "rrprrrrr",
    "rrrrrrrr",
    ".rrrrrr.",
    "..rrrr..",
    "...rr...",
    "........",
};

static const char * const IC_COIN[8] = {
    "..yyyy..",
    ".yYYYYy.",
    ".YYyyYY.",
    ".YYyyYY.",
    ".YYyyYY.",
    ".yYYYYy.",
    "..yyyy..",
    "........",
};

static const char * const IC_SWORD[8] = {
    ".......h",
    "......hh",
    ".....hh.",
    "....hh..",
    "k..hh...",
    ".kkY....",
    "k.k.....",
    "o.......",
};

static const char * const IC_SHIELD[8] = {
    ".bbbbbb.",
    "bBbbbbBb",
    "bBbbbbBb",
    "bBbbbbBb",
    ".bbbbbb.",
    "..bbbb..",
    "...bb...",
    "........",
};

static const char * const IC_GEM[8] = {
    "..cccc..",
    ".cbbbbc.",
    "cbbccbbc",
    "cbbbbbbc",
    ".bbbbbb.",
    "..bbbb..",
    "...bb...",
    "........",
};

static const char * const IC_POTION[8] = {
    "...kk...",
    "...ww...",
    "..kwwk..",
    "..rrrr..",
    ".rrrrrr.",
    ".rrwrrr.",
    ".rrrrrr.",
    "..kkkk..",
};

static const char * const IC_CROWN[8] = {
    "y..yy..y",
    "yy.yyyy.",
    "yyyyyyyy",
    "yYyyyyYy",
    "yyyyyyyy",
    ".YyyyyY.",
    "..yyyy..",
    "........",
};

/* ---------------- 職業／轉職 ---------------- */
enum { CL_WAR, CL_ROG, CL_MAG, CL_KINDS };
static const char * const CL_NAME[CL_KINDS] = { "戰士", "盜賊", "法師" };
static const int CL_HP[CL_KINDS] = { 26, 20, 17 };        /* 初始血量 */
static const int CL_ATK[CL_KINDS] = { 4, 3, 5 };          /* 初始攻擊 */
static const int CL_GHP[CL_KINDS] = { 5, 4, 3 };          /* 每級血量成長 */
static const char * const JOB_T1[CL_KINDS][2] = {         /* 一轉（等級 10） */
    { "騎士", "狂戰士" }, { "刺客", "遊俠" }, { "元素使", "賢者" } };
static const char * const JOB_T2[CL_KINDS][2] = {         /* 二轉（等級 30） */
    { "聖騎士", "戰神" }, { "影主", "寶藏王" }, { "大魔導", "時空賢者" } };

/* ---------------- 技能樹 ---------------- */
enum { E_ATK, E_HP, E_CRIT, E_DODGE, E_LEECH, E_SHIELD, E_LUCK, E_GREED, E_EXP,
       E_POTHEAL, E_FIRST, E_SMOKE, E_DOUBLE, E_POISON, E_TREASURE, E_TRAPRES,
       E_FIREBALL, E_FREEZE, E_REVIVE, E_EXEC, E_MASTERY, E_METEOR, E_PSTIGE };
/* tier: 0 基礎 / 1 一轉（branch 0 或 1）/ 2 二轉（同 branch）/ 3 覺醒 */
typedef struct { uint8_t cls, tier; int8_t branch; const char * name; uint8_t eff; int8_t per; } skilldef_t;
static const skilldef_t SKILLS[] = {
    { CL_WAR, 0, -1, "力量", E_ATK, 1 }, { CL_WAR, 0, -1, "體魄", E_HP, 4 }, { CL_WAR, 0, -1, "重擊", E_CRIT, 4 },
    { CL_WAR, 1, 0, "盾牆", E_SHIELD, 4 }, { CL_WAR, 1, 0, "聖光", E_POTHEAL, 15 }, { CL_WAR, 1, 0, "守護", E_HP, 6 },
    { CL_WAR, 1, 1, "吸血", E_LEECH, 1 }, { CL_WAR, 1, 1, "狂怒", E_ATK, 2 }, { CL_WAR, 1, 1, "處刑", E_EXEC, 8 },
    { CL_WAR, 2, 0, "不死", E_REVIVE, 6 }, { CL_WAR, 2, 1, "戰神怒", E_MASTERY, 3 },
    { CL_WAR, 3, -1, "戰神之心", E_MASTERY, 4 }, { CL_WAR, 3, -1, "輪迴悟", E_PSTIGE, 8 },
    { CL_ROG, 0, -1, "疾風", E_DODGE, 4 }, { CL_ROG, 0, -1, "致命", E_CRIT, 5 }, { CL_ROG, 0, -1, "貪婪", E_GREED, 3 /* 使用者裁定 4→3：盜賊太強 */ },
    { CL_ROG, 1, 0, "影襲", E_FIRST, 8 }, { CL_ROG, 1, 0, "毒藥", E_POISON, 3 }, { CL_ROG, 1, 0, "連擊", E_DOUBLE, 4 },
    { CL_ROG, 1, 1, "開鎖", E_LUCK, 1 }, { CL_ROG, 1, 1, "煙霧", E_SMOKE, 5 }, { CL_ROG, 1, 1, "寶藏", E_TREASURE, 3 },
    { CL_ROG, 2, 0, "影之令", E_DOUBLE, 3 }, { CL_ROG, 2, 1, "黃金鄉", E_GREED, 4 /* 使用者裁定 6→4 */ },
    { CL_ROG, 3, -1, "影之主宰", E_MASTERY, 4 }, { CL_ROG, 3, -1, "輪迴悟", E_PSTIGE, 8 },
    { CL_MAG, 0, -1, "魔力", E_ATK, 1 }, { CL_MAG, 0, -1, "冥想", E_EXP, 3 /* 原 6 */ }, { CL_MAG, 0, -1, "元素盾", E_TRAPRES, 10 },
    { CL_MAG, 1, 0, "火球", E_FIREBALL, 10 /* 原 6 */ }, { CL_MAG, 1, 0, "冰凍", E_FREEZE, 5 }, { CL_MAG, 1, 0, "隕石", E_METEOR, 6 /* 原 10：元素使深度遠超其他職業 */ },
    { CL_MAG, 1, 1, "賢者心", E_EXP, 4 /* 原 8 */ }, { CL_MAG, 1, 1, "活血", E_POTHEAL, 12 }, { CL_MAG, 1, 1, "時光盾", E_SMOKE, 4 },
    { CL_MAG, 2, 0, "烈焰", E_FIREBALL, 10 /* 原 6 */ }, { CL_MAG, 2, 1, "時空流", E_EXP, 5 /* 原 10 */ },
    { CL_MAG, 3, -1, "魔導極致", E_MASTERY, 4 }, { CL_MAG, 3, -1, "輪迴悟", E_PSTIGE, 8 },
};
#define SKILL_N (int)(sizeof(SKILLS) / sizeof(SKILLS[0]))
#define SKILL_MAXRANK 5

/* 輪迴永久加成（星塵商店） */
enum { P_ATK, P_HP, P_GOLD, P_EXP, P_LUCK, P_KINDS };
static const char * const PERM_NAME[P_KINDS] = { "永恆之力", "永恆之軀", "點金手", "賢者祝福", "命運之輪" };
static const int PERM_PER[P_KINDS] = { 2, 2, 3, 3, 2 };   /* 每級 % */
#define PERM_MAX 50

/* ---------------- 物品 ---------------- */
enum { IT_SWORD, IT_SHIELD, IT_GEM, IT_POTION, IT_COIN, IT_CROWN, IT_KINDS };
enum { RA_RUSTY, RA_FINE, RA_RARE, RA_EPIC, RA_LEGEND, RA_MYTHIC, RA_ETERNAL, RA_KINDS };
static const char * const KIND_NAME[IT_KINDS] = { "劍", "盾", "寶石", "藥水", "金幣", "王冠" };
static const int KIND_BASE[IT_KINDS] = { 8, 8, 15, 4, 10, 30 };
static const char * const * const KIND_ICON[IT_KINDS] = { IC_SWORD, IC_SHIELD, IC_GEM, IC_POTION, IC_COIN, IC_CROWN };
static const char * const RA_NAME[RA_KINDS] = { "生鏽", "優良", "稀有", "史詩", "傳說", "神話", "永恆" };
static const int RA_MULT[RA_KINDS] = { 1, 2, 5, 12, 30, 60, 200 };
static const uint32_t RA_COLOR[RA_KINDS] = { 0xB8B8C0, 0x58C858, 0x4890F8, 0xB060F0, 0xF8A030, 0xF8D030, 0xFF9FF3 };
typedef struct { uint8_t kind, rarity; int value; } item_t;

/* ---------------- 屬性 ---------------- */
enum { EL_PHYS, EL_FIRE, EL_ICE, EL_BOLT, EL_POIS, EL_DARK, EL_KINDS };
static const uint32_t EL_COLOR[EL_KINDS] = { 0xC8D0E0, 0xF06030, 0x70C8F8, 0xF8E040, 0x7BD747, 0xA060E0 };
static const char * const EL_NAME[EL_KINDS] = { "物理", "火", "冰", "雷", "毒", "暗" };
/* 剋制循環：火>冰>雷>毒>暗>火（物理不參與）；beats(a,b) = a 剋 b */
static bool el_beats(int a, int b)
{
    if(a == EL_PHYS || b == EL_PHYS || a == b) return false;
    static const int8_t nxt[EL_KINDS] = { -1, EL_ICE, EL_BOLT, EL_POIS, EL_DARK, EL_FIRE };
    return nxt[a] == b;
}
/* 怪物對攻擊屬性 atk_el 的抗性（規則推導，規格第 3 節）：
 * 物理怪：物理 +20、其他 0。同屬性 +50；被剋（atk 剋怪）-30；怪剋 atk +20；物理武器只看物理抗性。 */
static int mon_resist(int mon_el, int atk_el)
{
    if(mon_el == EL_PHYS) return atk_el == EL_PHYS ? 20 : 0;
    if(atk_el == EL_PHYS) return 0;
    if(atk_el == mon_el) return 50;
    if(el_beats(atk_el, mon_el)) return -30;
    if(el_beats(mon_el, atk_el)) return 20;
    return 0;
}

/* ---------------- 裝備 ---------------- */
enum { SL_WEAPON, SL_HELM, SL_ARMOR, SL_ACC, SL_KINDS };
typedef struct {
    const char * name;
    uint8_t slot, elem, req_depth, icon;
    uint16_t atk, hp, def;
    uint8_t res_elem, res_val;
} gear_base_t;
static const gear_base_t GEAR_BASE[] = {
    { "木劍", SL_WEAPON, EL_PHYS, 1, 0, 2, 0, 0, EL_PHYS, 0 },
    { "短匕首", SL_WEAPON, EL_PHYS, 4, 0, 3, 0, 0, EL_PHYS, 0 },
    { "鐵劍", SL_WEAPON, EL_PHYS, 8, 0, 4, 0, 0, EL_PHYS, 0 },
    { "獵風弓", SL_WEAPON, EL_FIRE, 12, 0, 6, 0, 0, EL_PHYS, 0 },
    { "長槍", SL_WEAPON, EL_ICE, 16, 0, 8, 0, 0, EL_PHYS, 0 },
    { "戰斧", SL_WEAPON, EL_BOLT, 20, 0, 10, 0, 0, EL_PHYS, 0 },
    { "木杖", SL_WEAPON, EL_POIS, 24, 0, 12, 0, 0, EL_PHYS, 0 },
    { "巨鎚", SL_WEAPON, EL_DARK, 28, 0, 15, 0, 0, EL_PHYS, 0 },
    { "火焰劍", SL_WEAPON, EL_FIRE, 32, 0, 18, 0, 0, EL_PHYS, 0 },
    { "寒冰刃", SL_WEAPON, EL_ICE, 36, 0, 21, 0, 0, EL_PHYS, 0 },
    { "雷光弓", SL_WEAPON, EL_BOLT, 40, 0, 24, 0, 0, EL_PHYS, 0 },
    { "劇毒匕首", SL_WEAPON, EL_POIS, 44, 0, 28, 0, 0, EL_PHYS, 0 },
    { "暗影匕首", SL_WEAPON, EL_DARK, 48, 0, 32, 0, 0, EL_PHYS, 0 },
    { "騎士槍", SL_WEAPON, EL_DARK, 52, 0, 36, 0, 0, EL_PHYS, 0 },
    { "龍骨斧", SL_WEAPON, EL_FIRE, 56, 0, 40, 0, 0, EL_PHYS, 0 },
    { "聖光杖", SL_WEAPON, EL_ICE, 60, 0, 45, 0, 0, EL_PHYS, 0 },
    { "破曉之弓", SL_WEAPON, EL_BOLT, 64, 0, 50, 0, 0, EL_PHYS, 0 },
    { "烈焰巨斧", SL_WEAPON, EL_FIRE, 68, 0, 55, 0, 0, EL_PHYS, 0 },
    { "極冰魔杖", SL_WEAPON, EL_ICE, 72, 0, 60, 0, 0, EL_PHYS, 0 },
    { "天雷戰鎚", SL_WEAPON, EL_BOLT, 76, 0, 66, 0, 0, EL_PHYS, 0 },
    { "瘟疫之觸", SL_WEAPON, EL_POIS, 80, 0, 72, 0, 0, EL_PHYS, 0 },
    { "虛空魔杖", SL_WEAPON, EL_DARK, 84, 0, 78, 0, 0, EL_PHYS, 0 },
    { "永恆法杖", SL_WEAPON, EL_BOLT, 88, 0, 84, 0, 0, EL_PHYS, 0 },
    { "星隕鎚", SL_WEAPON, EL_DARK, 92, 0, 91, 0, 0, EL_PHYS, 0 },
    { "斬龍槍", SL_WEAPON, EL_POIS, 96, 0, 98, 0, 0, EL_PHYS, 0 },
    { "滅世之劍", SL_WEAPON, EL_PHYS, 100, 0, 105, 0, 0, EL_PHYS, 0 },
    { "布帽", SL_HELM, EL_PHYS, 1, 1, 0, 4, 0, EL_FIRE, 5 },
    { "皮帽", SL_HELM, EL_PHYS, 4, 1, 0, 7, 0, EL_ICE, 5 },
    { "鐵盔", SL_HELM, EL_PHYS, 8, 1, 0, 10, 0, EL_BOLT, 6 },
    { "銅盔", SL_HELM, EL_PHYS, 12, 1, 0, 13, 0, EL_POIS, 6 },
    { "戰盔", SL_HELM, EL_PHYS, 16, 1, 0, 16, 0, EL_DARK, 7 },
    { "火焰頭冠", SL_HELM, EL_PHYS, 20, 1, 0, 19, 0, EL_FIRE, 8 },
    { "寒冰兜帽", SL_HELM, EL_PHYS, 24, 1, 0, 22, 0, EL_ICE, 8 },
    { "雷電頭環", SL_HELM, EL_PHYS, 28, 1, 0, 25, 0, EL_BOLT, 9 },
    { "劇毒面具", SL_HELM, EL_PHYS, 32, 1, 0, 28, 0, EL_POIS, 9 },
    { "暗影兜帽", SL_HELM, EL_PHYS, 36, 1, 0, 31, 0, EL_DARK, 10 },
    { "騎士頭盔", SL_HELM, EL_PHYS, 40, 1, 0, 34, 0, EL_DARK, 11 },
    { "龍鱗盔", SL_HELM, EL_PHYS, 44, 1, 0, 37, 0, EL_PHYS, 11 },
    { "聖者冠冕", SL_HELM, EL_PHYS, 48, 1, 0, 40, 0, EL_FIRE, 12 },
    { "破曉頭冠", SL_HELM, EL_PHYS, 52, 1, 0, 43, 0, EL_ICE, 12 },
    { "烈焰戰盔", SL_HELM, EL_PHYS, 56, 1, 0, 46, 0, EL_FIRE, 13 },
    { "極冰王冠", SL_HELM, EL_PHYS, 60, 1, 0, 49, 0, EL_ICE, 14 },
    { "天雷之冠", SL_HELM, EL_PHYS, 64, 1, 0, 52, 0, EL_BOLT, 14 },
    { "瘟疫兜帽", SL_HELM, EL_PHYS, 68, 1, 0, 55, 0, EL_POIS, 15 },
    { "虛空面具", SL_HELM, EL_PHYS, 72, 1, 0, 58, 0, EL_DARK, 15 },
    { "永恆冠冕", SL_HELM, EL_PHYS, 76, 1, 0, 61, 0, EL_ICE, 16 },
    { "星辰頭冠", SL_HELM, EL_PHYS, 80, 1, 0, 64, 0, EL_BOLT, 17 },
    { "斬龍頭盔", SL_HELM, EL_PHYS, 84, 1, 0, 67, 0, EL_POIS, 17 },
    { "滅世王冠", SL_HELM, EL_PHYS, 88, 1, 0, 70, 0, EL_DARK, 18 },
    { "守護頭盔", SL_HELM, EL_PHYS, 92, 1, 0, 73, 0, EL_PHYS, 18 },
    { "賢者之帽", SL_HELM, EL_PHYS, 96, 1, 0, 76, 0, EL_FIRE, 19 },
    { "勇者頭盔", SL_HELM, EL_PHYS, 100, 1, 0, 79, 0, EL_ICE, 20 },
    { "布衣", SL_ARMOR, EL_PHYS, 1, 2, 0, 8, 3, EL_BOLT, 10 },
    { "皮甲", SL_ARMOR, EL_PHYS, 4, 2, 0, 13, 3, EL_POIS, 10 },
    { "鎖子甲", SL_ARMOR, EL_PHYS, 8, 2, 0, 18, 3, EL_DARK, 11 },
    { "鐵鎧", SL_ARMOR, EL_PHYS, 12, 2, 0, 23, 4, EL_PHYS, 11 },
    { "板甲", SL_ARMOR, EL_PHYS, 16, 2, 0, 28, 4, EL_FIRE, 12 },
    { "火焰鎧甲", SL_ARMOR, EL_PHYS, 20, 2, 0, 33, 5, EL_FIRE, 13 },
    { "寒冰鎧甲", SL_ARMOR, EL_PHYS, 24, 2, 0, 38, 5, EL_ICE, 13 },
    { "雷電鎧甲", SL_ARMOR, EL_PHYS, 28, 2, 0, 43, 6, EL_BOLT, 14 },
    { "劇毒鎧甲", SL_ARMOR, EL_PHYS, 32, 2, 0, 48, 6, EL_POIS, 14 },
    { "暗影鎧甲", SL_ARMOR, EL_PHYS, 36, 2, 0, 53, 7, EL_DARK, 15 },
    { "騎士鎧甲", SL_ARMOR, EL_PHYS, 40, 2, 0, 58, 7, EL_FIRE, 16 },
    { "龍鱗鎧甲", SL_ARMOR, EL_PHYS, 44, 2, 0, 63, 8, EL_ICE, 16 },
    { "聖光鎧甲", SL_ARMOR, EL_PHYS, 48, 2, 0, 68, 8, EL_BOLT, 17 },
    { "破曉鎧甲", SL_ARMOR, EL_PHYS, 52, 2, 0, 73, 9, EL_POIS, 17 },
    { "烈焰重鎧", SL_ARMOR, EL_PHYS, 56, 2, 0, 78, 9, EL_FIRE, 18 },
    { "極冰重鎧", SL_ARMOR, EL_PHYS, 60, 2, 0, 83, 10, EL_ICE, 19 },
    { "天雷鎧甲", SL_ARMOR, EL_PHYS, 64, 2, 0, 88, 10, EL_BOLT, 19 },
    { "瘟疫鎧甲", SL_ARMOR, EL_PHYS, 68, 2, 0, 93, 11, EL_POIS, 20 },
    { "虛空鎧甲", SL_ARMOR, EL_PHYS, 72, 2, 0, 98, 11, EL_DARK, 20 },
    { "永恆鎧甲", SL_ARMOR, EL_PHYS, 76, 2, 0, 103, 12, EL_POIS, 21 },
    { "星辰鎧甲", SL_ARMOR, EL_PHYS, 80, 2, 0, 108, 12, EL_DARK, 22 },
    { "斬龍鎧甲", SL_ARMOR, EL_PHYS, 84, 2, 0, 113, 13, EL_PHYS, 22 },
    { "滅世鎧甲", SL_ARMOR, EL_PHYS, 88, 2, 0, 118, 13, EL_FIRE, 23 },
    { "守護鎧甲", SL_ARMOR, EL_PHYS, 92, 2, 0, 123, 14, EL_ICE, 23 },
    { "賢者長袍", SL_ARMOR, EL_PHYS, 96, 2, 0, 128, 14, EL_BOLT, 24 },
    { "勇者鎧甲", SL_ARMOR, EL_PHYS, 100, 2, 0, 133, 15, EL_POIS, 25 },
    { "木戒指", SL_ACC, EL_PHYS, 1, 3, 0, 0, 0, EL_FIRE, 5 },
    { "銅戒指", SL_ACC, EL_PHYS, 4, 3, 0, 0, 0, EL_ICE, 5 },
    { "銀項鍊", SL_ACC, EL_PHYS, 8, 3, 0, 0, 0, EL_BOLT, 5 },
    { "風之翼", SL_ACC, EL_PHYS, 12, 3, 0, 1, 0, EL_POIS, 5 },
    { "火焰護符", SL_ACC, EL_PHYS, 16, 3, 0, 1, 0, EL_FIRE, 6 },
    { "寒冰吊墜", SL_ACC, EL_PHYS, 20, 3, 0, 1, 0, EL_ICE, 6 },
    { "雷電寶珠", SL_ACC, EL_PHYS, 24, 3, 0, 2, 0, EL_BOLT, 6 },
    { "劇毒指環", SL_ACC, EL_PHYS, 28, 3, 0, 2, 0, EL_POIS, 6 },
    { "暗影墜飾", SL_ACC, EL_PHYS, 32, 3, 0, 2, 0, EL_DARK, 7 },
    { "騎士勳章", SL_ACC, EL_PHYS, 36, 3, 0, 3, 0, EL_DARK, 7 },
    { "龍眼光環", SL_ACC, EL_PHYS, 40, 3, 0, 3, 0, EL_FIRE, 7 },
    { "聖光護符", SL_ACC, EL_PHYS, 44, 3, 0, 3, 0, EL_ICE, 8 },
    { "破曉墜飾", SL_ACC, EL_PHYS, 48, 3, 0, 4, 0, EL_BOLT, 8 },
    { "烈焰指環", SL_ACC, EL_PHYS, 52, 3, 0, 4, 0, EL_FIRE, 8 },
    { "極冰指環", SL_ACC, EL_PHYS, 56, 3, 0, 4, 0, EL_ICE, 8 },
    { "天雷護符", SL_ACC, EL_PHYS, 60, 3, 0, 5, 0, EL_BOLT, 9 },
    { "瘟疫寶珠", SL_ACC, EL_PHYS, 64, 3, 0, 5, 0, EL_POIS, 9 },
    { "虛空指環", SL_ACC, EL_PHYS, 68, 3, 0, 5, 0, EL_DARK, 9 },
    { "永恆護符", SL_ACC, EL_PHYS, 72, 3, 0, 6, 0, EL_POIS, 10 },
    { "星辰光環", SL_ACC, EL_PHYS, 76, 3, 0, 6, 0, EL_DARK, 10 },
    { "斬龍勳章", SL_ACC, EL_PHYS, 80, 3, 0, 6, 0, EL_FIRE, 10 },
    { "滅世寶珠", SL_ACC, EL_PHYS, 84, 3, 0, 7, 0, EL_ICE, 10 },
    { "守護護符", SL_ACC, EL_PHYS, 88, 3, 0, 7, 0, EL_BOLT, 11 },
    { "賢者指環", SL_ACC, EL_PHYS, 92, 3, 0, 7, 0, EL_POIS, 11 },
    { "勇者勳章", SL_ACC, EL_PHYS, 96, 3, 0, 8, 0, EL_DARK, 11 },
    { "幸運之翼", SL_ACC, EL_PHYS, 100, 3, 0, 8, 0, EL_FIRE, 12 },
};
#define GEAR_N (int)(sizeof(GEAR_BASE) / sizeof(GEAR_BASE[0]))

/* 稀有度套在基礎數值上的倍率（%）與詞綴數 */
static const int RA_GEAR_MULT[RA_KINDS] = { 100, 115, 135, 160, 190, 230, 300 };
static const int RA_AFFIX_N[RA_KINDS] = { 0, 1, 1, 2, 2, 3, 3 };
/* 詞綴種類 */
enum { AF_NONE, AF_RES_FIRE, AF_RES_ICE, AF_RES_BOLT, AF_RES_POIS, AF_RES_DARK, AF_RES_PHYS,
       AF_CRIT, AF_DODGE, AF_GOLD, AF_EXP, AF_LEECH, AF_ATK, AF_HP, AF_THORN, AF_KINDS };
static const char * const AF_NAME[AF_KINDS] = { "", "火抗", "冰抗", "雷抗", "毒抗", "暗抗", "物抗",
    "爆擊", "閃避", "金幣", "經驗", "吸血", "攻擊", "血量", "荊棘" };
typedef struct {
    uint16_t base;              /* GEAR_BASE 索引；0xFFFF = 空 */
    uint8_t rarity;
    uint8_t affix_type[3];
    uint8_t affix_val[3];
    uint8_t plus;            /* 鐵匠強化 0-10 */
} gear_t;
#define GEAR_EMPTY 0xFFFF
static bool gear_valid(const gear_t * g)
{
    if(!g || g->base >= GEAR_N || g->rarity >= RA_KINDS) return false;
    for(int a = 0; a < 3; a++) if(g->affix_type[a] >= AF_KINDS) return false;
    return true;
}
/* 有沒有「吃強化的基礎值」（屬性抗性的 res_val 不吃強化） */
static bool gear_has_base(const gear_t * g)
{
    const gear_base_t * b = &GEAR_BASE[g->base];
    return b->atk > 0 || b->hp > 0 || b->def > 0 || (b->res_elem == EL_PHYS && b->res_val > 0);
}
/* 強化有沒有作用：沒基礎值又沒詞綴的裝備（例如生鏽戒指）不給強化，免得白花錢 */
static bool gear_can_enhance(const gear_t * g)
{
    return gear_valid(g) && (gear_has_base(g) || g->affix_type[0] != AF_NONE);
}
/* 基礎值強化：每 +1 放大 8%，且每級至少 +1 */
static int enhance_base(int v0, int plus)
{
    if(v0 <= 0) return 0;
    int v = v0 * (100 + 8 * plus) / 100;
    return v < v0 + plus ? v0 + plus : v;
}
/* 詞綴強化後的值：每 +1 放大 8%；沒基礎值的裝備，第一條詞綴保證每級至少 +1 */
static int affix_eff(const gear_t * g, int a)
{
    int raw = g->affix_val[a];
    int v = raw * (100 + 8 * g->plus) / 100;
    if(a == 0 && !gear_has_base(g) && v < raw + g->plus) v = raw + g->plus;
    return v;
}
/* 單件裝備的某屬性抗性（基礎抗性×稀有倍率 + 詞綴） */
static int gear_piece_resist(const gear_t * g, int el)
{
    if(!gear_valid(g)) return 0;
    const gear_base_t * b = &GEAR_BASE[g->base];
    int v = 0;
    if(el == EL_PHYS) v += enhance_base(b->def * RA_GEAR_MULT[g->rarity] / 100, g->plus);   /* 物抗基礎值也吃強化（總上限仍 60%） */
    if(b->res_elem == el) {
        int rv = b->res_val * RA_GEAR_MULT[g->rarity] / 100;
        if(el == EL_PHYS) rv = enhance_base(rv, g->plus);   /* 物抗基礎值吃強化 */
        v += rv;
    }
    for(int a = 0; a < 3; a++) {
        int t = g->affix_type[a];
        if(t == AF_RES_PHYS && el == EL_PHYS) v += affix_eff(g, a);
        else if(t >= AF_RES_FIRE && t <= AF_RES_DARK && el == EL_FIRE + (t - AF_RES_FIRE)) v += affix_eff(g, a);
    }
    return v;
}
static int gear_piece_atk(const gear_t * g)
{
    if(!gear_valid(g)) return 0;
    int v = GEAR_BASE[g->base].atk * RA_GEAR_MULT[g->rarity] / 100;
    v = enhance_base(v, g->plus);
    for(int a = 0; a < 3; a++) if(g->affix_type[a] == AF_ATK) v += affix_eff(g, a);
    return v;
}
static int gear_piece_hp(const gear_t * g)
{
    if(!gear_valid(g)) return 0;
    int v = GEAR_BASE[g->base].hp * RA_GEAR_MULT[g->rarity] / 100;
    v = enhance_base(v, g->plus);
    for(int a = 0; a < 3; a++) if(g->affix_type[a] == AF_HP) v += affix_eff(g, a);
    return v;
}
/* 基礎賣價：(10 + 攻 + 血/2 + 物抗×2 + 抗性值) × 稀有倍率 × (3+需要深度)/3 ÷ 2（未含強化加成） */
static int gear_sell_base(const gear_t * g)
{
    if(!gear_valid(g)) return 0;
    const gear_base_t * b = &GEAR_BASE[g->base];
    int base = 10 + b->atk + b->hp / 2 + b->def * 2 + b->res_val;
    return base * RA_GEAR_MULT[g->rarity] / 100 * (3 + b->req_depth) / 3 / 2;
}
/* 賣價 = 基礎賣價 × (1 + plus/2) */
static int gear_sell(const gear_t * g)
{
    if(!gear_valid(g)) return 0;
    return gear_sell_base(g) * (2 + g->plus) / 2;
}
/* 鐵匠強化：費用 = 基礎賣價 × 2^plus（最少 50G）；深層裝 +10 要幾十萬到上百萬，給離線收入出口 */
static int enhance_cost(const gear_t * g) { int c = gear_sell_base(g) * (1 << g->plus); return c < 50 ? 50 : c; }
/* 成功率（目標等級）：+1~+3 必成，+4 起 90/80/70/60/50/40/30。失敗只扣錢，不掉級不爆裝 */
static int enhance_rate(int target)
{
    static const int8_t R[10] = { 100, 100, 100, 90, 80, 70, 60, 50, 40, 30 };
    return (target >= 1 && target <= 10) ? R[target - 1] : 0;
}
/* 顯示名：有強化就帶 +N，如「+3 火焰劍」 */
static void gear_name(const gear_t * g, char * buf, int bufsz)
{
    if(!gear_valid(g)) { lv_snprintf(buf, bufsz, "裝備"); return; }
    if(g->plus > 0) lv_snprintf(buf, bufsz, "+%d %s", g->plus, GEAR_BASE[g->base].name);
    else lv_snprintf(buf, bufsz, "%s", GEAR_BASE[g->base].name);
}

/* ---------------- 藥水 ---------------- */
/* PT_RES_FIRE..PT_RES_DARK 連續排列，PT_RES_PHYS 在後面 */
enum { PT_NONE, PT_HEAL_S, PT_HEAL_M, PT_HEAL_L, PT_RES_FIRE, PT_RES_ICE, PT_RES_BOLT, PT_RES_POIS, PT_RES_DARK,
       PT_RES_PHYS, PT_RAGE, PT_ANTIDOTE, PT_KINDS };
static const char * const PT_NAME[PT_KINDS] = { "", "小回復藥", "中回復藥", "大回復藥", "抗火藥", "抗冰藥", "抗雷藥",
    "抗毒藥", "抗暗藥", "鐵膚藥", "狂暴藥", "解毒藥" };
static const int PT_PRICE[PT_KINDS] = { 0, 5, 12, 25, 10, 10, 10, 10, 10, 15, 20, 8 };
static const int PT_HEAL[PT_KINDS] = { 0, 30, 50, 80, 0, 0, 0, 0, 0, 0, 0, 0 };
static int roll_potion_type(void)
{
    static const int w[PT_KINDS] = { 0, 40, 20, 8, 4, 4, 4, 4, 4, 4, 4, 4 };
    int roll = lv_rand(0, 99), t = 1;
    while(roll >= w[t]) { roll -= w[t]; t++; }
    return t;
}

/* ---------------- 倉庫 ---------------- */
enum { WH_EMPTY, WH_GEAR, WH_POTION };
typedef struct { uint8_t type; gear_t gr; uint8_t potion; } wh_t;
#define WH_MAX 30
#define BELT_MAX 3

/* 分區（每 10 深度換一區，顏色與名稱） */
static const char * const ZONE_NAME[5] = { "地城", "深淵", "煉獄", "虛空", "永恆境" };
static const uint32_t ZONE_WALL[5] = { 0x3A4058, 0x2E2A4A, 0x4A2A32, 0x232038, 0x3A3450 };

/* ---------------- 怪物圖鑑 ---------------- */
/* 模板：A 主色、B 暗色、C 亮色（每隻怪自帶配色）；k/w/r 為固定色 */
static const char * const TPL_SLIME[16] = {
    "................",
    "................",
    ".....CCCCCC.....",
    "...CCCCCCCCCC...",
    "..CCCCCCCCCCCC..",
    "..CCAACCCCAACC..",
    ".CCCAACCCCAACCC.",
    ".CCCCCCCCCCCCCC.",
    ".CCBCCCCCCCCBCC.",
    ".CCCCCCCCCCCCCC.",
    "..CCCCCCCCCCCC..",
    "..BBCCCCCCCCBB..",
    "...BBBBBBBBBB...",
    "................",
    "................",
    "................",
};
static const char * const TPL_BAT[16] = {
    "................",
    "..AA........AA..",
    ".AAAA......AAAA.",
    ".AABBAAAAAABBAA.",
    "..AAAABBBBAAAA..",
    "....AAkBBkAA....",
    "....AAAAAAAA....",
    ".....ABAABA.....",
    "......AAAA......",
    ".......AA.......",
    "................",
    "................",
    "................",
    "................",
    "................",
    "................",
};
static const char * const TPL_MUSHROOM[16] = {
    "................",
    ".....AAAAAA.....",
    "...AAAAAAAAAA...",
    "..AAwAAAAwAAA...",
    "..AAAAAAAAAAAA..",
    "...AAwAAAAAAAA..",
    "....AAAAAAAA....",
    ".....CCCCCC.....",
    "....CCCCCCCC....",
    "....CkCCCCkC....",
    "....CCCCCCCC....",
    ".....CCCCCC.....",
    "....CCC..CCC....",
    "....CCC..CCC....",
    "...CCCC..CCCC...",
    "................",
};
static const char * const TPL_SKELETON[16] = {
    "................",
    "....wwwwwwww....",
    "...wwwwwwwwww...",
    "...wkwwwwkww....",
    "...wwwwwwwwww...",
    "....wwrrrrww....",
    ".....wwwwww.....",
    ".......ww.......",
    "....wwwwwwww....",
    "...ww.wwww.ww...",
    "...ww.wwww.ww...",
    "....wwwwwwww....",
    ".....w.ww.w.....",
    ".....w....w.....",
    "....ww....ww....",
    "................",
};
static const char * const TPL_SPIDER[16] = {
    "................",
    "..B..........B..",
    "...B..AAAA..B...",
    "....BAAAAAAB....",
    "..B.AAAAAAAA.B..",
    "....AAkAAkAA....",
    ".B..AArrrAA...B.",
    "....AAAAAAAA....",
    "..B.AAAAAAAA.B..",
    "....AAACCCAA....",
    "...B..AAAA..B...",
    "..B....AA....B..",
    ".B.....AA.....B.",
    "................",
    "................",
    "................",
};
static const char * const TPL_GHOST[16] = {
    "................",
    ".....AAAAAA.....",
    "...AAAAAAAAAA...",
    "..AAAAAAAAAAAA..",
    "..AAkkAAAAkkAA..",
    "..AAAAAAAAAAAA..",
    "..AAAAArrAAAAA..",
    "..AAAAAAAAAAAA..",
    "..AAAAAAAAAAAA..",
    "..AAAAAAAAAAAA..",
    "..AAAAAAAAAAAA..",
    "..AAAAAAAAAAAA..",
    "..AA.AA..AA.AA..",
    "..A...AA...A....",
    "................",
    "................",
};
static const char * const TPL_SNAKE[16] = {
    "................",
    ".........AAAA...",
    "........AAAAAA..",
    "........AkAAAA..",
    "........AAAAA...",
    ".........AAAr...",
    ".........AAA....",
    "........AAA.....",
    "...AAAAAAAAA....",
    "..AAAAAAAAAAA...",
    ".AAAAAAAAAAAAA..",
    ".AAAAAAAAAAAA...",
    "..AAAAAAAAAA....",
    "................",
    "................",
    "................",
};
static const char * const TPL_GOLEM[16] = {
    "................",
    "....BBBBBBBB....",
    "...BAAAAAAAB....",
    "...BAkAAAkAB....",
    "...BAAAAAAAB....",
    "....BBBBBBBB....",
    "..BBBBBBBBBBBB..",
    ".BBBAAACCAAABBB.",
    ".BBBAACCCCAAABB.",
    ".BBBAAACCAABBB..",
    "..BB.BBBBBB.BB..",
    ".....BB..BB.....",
    ".....BB..BB.....",
    "....BBB..BBB....",
    "....BBB..BBB....",
    "................",
};
static const char * const TPL_DRAGON[16] = {
    "................",
    ".ww......BBBB...",
    "..ww....BBBBBB..",
    "...AA..BBBBBBB..",
    "..AAAAABBBBBB...",
    "..AkAAAAAAAA....",
    "...AAAAAAAAAA...",
    "....ACCCCCCAA...",
    "....ACCCCCCAA...",
    ".....AAAAAAA....",
    ".....AA..AA.....",
    "....AAA...AAA...",
    "................",
    "................",
    "................",
    "................",
};
static const char * const TPL_EYE[16] = {
    "................",
    ".....wwwwww.....",
    "...wwwwwwwwww...",
    "..wwwAAAAAAwww..",
    "..wwAAAAAAAAww..",
    ".wwAAAkkkkAAAww.",
    ".wwAAAkkkkAAAww.",
    ".wwAAAAAAAAAAww.",
    "..wwAAAAAAAAww..",
    "...wwwwwwwwww...",
    "....wwwwwwww....",
    ".....r.rr.r.....",
    "................",
    "................",
    "................",
    "................",
};
static const char * const TPL_IMP[16] = {
    "................",
    "..ww........ww..",
    "...ww......ww...",
    "....AAAAAAAA....",
    "...AAAAAAAAAA...",
    "...AkrAAAArkA...",
    "....AAAAAAAA....",
    "..BBAAAAAAAABB..",
    ".BBBBAAAAAABBBB.",
    ".....AAAAAA.....",
    ".....AA..AA.....",
    "....AAA..AAA....",
    "....AA....AA....",
    "...AA......AA...",
    "................",
    "................",
};
static const char * const TPL_WOLF[16] = {
    "................",
    "................",
    "..A.........A...",
    "..AA.......AA...",
    "..AAA.....AA....",
    "..AkAAAAAAAAAA..",
    ".AAAAAAAAAAAA...",
    "..AAAAAAAAAA....",
    "....ACCCCCCC....",
    "....AA.....AA...",
    "....AA.....AA...",
    "...AAA.....AAA..",
    "................",
    "................",
    "................",
    "................",
};
static const char * const * const TPLS[] = { TPL_SLIME, TPL_BAT, TPL_MUSHROOM, TPL_SKELETON, TPL_SPIDER, TPL_GHOST, TPL_SNAKE, TPL_GOLEM, TPL_DRAGON, TPL_EYE, TPL_IMP, TPL_WOLF };
enum { TP_SLIME, TP_BAT, TP_MUSH, TP_SKEL, TP_SPIDER, TP_GHOST, TP_SNAKE, TP_GOLEM, TP_DRAGON, TP_EYE, TP_IMP, TP_WOLF };
enum { TR_NONE, TR_POISON, TR_REGEN, TR_ARMOR, TR_SWIFT, TR_SPIKE, TR_VAMP, TR_BOOM, TR_GOLD };
#define FL_FLEE 1
typedef struct { const char * name; uint8_t tpl, trait, elem, flags; uint32_t cA; uint16_t hp; uint8_t atk, dmin, dmax; } mon_t;
typedef struct { const char * name; uint8_t tpl, trait, elem; uint32_t cA; uint16_t hp; uint8_t atk; } boss_t;
static const mon_t MONS[] = {
    { "綠史萊姆", TP_SLIME, TR_NONE, EL_PHYS, 0, 0x58C858, 6, 1, 1, 10 },
    { "藍史萊姆", TP_SLIME, TR_NONE, EL_ICE, 0, 0x4890F8, 7, 1, 2, 12 },
    { "劇毒史萊姆", TP_SLIME, TR_POISON, EL_POIS, 0, 0x7BD747, 8, 2, 4, 16 },
    { "火焰史萊姆", TP_SLIME, TR_BOOM, EL_FIRE, 0, 0xF87830, 9, 2, 6, 18 },
    { "金屬史萊姆", TP_SLIME, TR_ARMOR, EL_ICE, 0, 0xB8C8D8, 16, 1, 8, 22 },
    { "影子史萊姆", TP_SLIME, TR_SWIFT, EL_DARK, 0, 0x4A4460, 10, 3, 10, 24 },
    { "熔岩史萊姆", TP_SLIME, TR_BOOM, EL_FIRE, 0, 0xE04848, 13, 3, 14, 30 },
    { "彩虹史萊姆", TP_SLIME, TR_GOLD, EL_PHYS, 0, 0xF8A0D8, 12, 2, 12, 28 },
    { "虛空史萊姆", TP_SLIME, TR_VAMP, EL_DARK, 0, 0x6A3AB0, 16, 4, 24, 99 },
    { "黃金史萊姆", TP_SLIME, TR_GOLD, EL_PHYS, FL_FLEE, 0xF8D030, 5, 1, 3, 99 },
    { "洞穴蝙蝠", TP_BAT, TR_NONE, EL_PHYS, 0, 0x8A6AB0, 4, 2, 1, 10 },
    { "吸血蝙蝠", TP_BAT, TR_VAMP, EL_DARK, 0, 0xB03A5B, 6, 2, 5, 16 },
    { "劇毒蝙蝠", TP_BAT, TR_POISON, EL_POIS, 0, 0x5BA03A, 6, 3, 6, 18 },
    { "火焰蝙蝠", TP_BAT, TR_BOOM, EL_FIRE, 0, 0xF87830, 7, 3, 10, 22 },
    { "影翼蝙蝠", TP_BAT, TR_SWIFT, EL_DARK, 0, 0x3A3A55, 8, 3, 12, 26 },
    { "冰霜蝙蝠", TP_BAT, TR_NONE, EL_ICE, 0, 0x9ADBE8, 9, 3, 14, 28 },
    { "雷電蝙蝠", TP_BAT, TR_SWIFT, EL_BOLT, 0, 0xF8D030, 10, 4, 18, 34 },
    { "夢魘蝙蝠", TP_BAT, TR_VAMP, EL_DARK, 0, 0x5B2A86, 13, 5, 26, 99 },
    { "黃金蝙蝠", TP_BAT, TR_GOLD, EL_PHYS, FL_FLEE, 0xF8D030, 4, 1, 5, 99 },
    { "小蘑菇", TP_MUSH, TR_NONE, EL_PHYS, 0, 0xE8A0A0, 5, 1, 1, 8 },
    { "毒蘑菇", TP_MUSH, TR_POISON, EL_POIS, 0, 0x9A5BB0, 6, 1, 3, 12 },
    { "眠蘑菇", TP_MUSH, TR_POISON, EL_ICE, 0, 0x8AB0E8, 7, 1, 5, 14 },
    { "紅帽蘑菇", TP_MUSH, TR_NONE, EL_PHYS, 0, 0xE04848, 8, 2, 6, 16 },
    { "發光蘑菇", TP_MUSH, TR_REGEN, EL_PHYS, 0, 0x6AE8D8, 9, 2, 10, 22 },
    { "爆裂蘑菇", TP_MUSH, TR_BOOM, EL_PHYS, 0, 0xF8A030, 10, 2, 12, 24 },
    { "石化蘑菇", TP_MUSH, TR_ARMOR, EL_PHYS, 0, 0x9A9AA5, 15, 2, 16, 30 },
    { "瘟疫蘑菇", TP_MUSH, TR_POISON, EL_POIS, 0, 0x6A8B3A, 13, 3, 20, 40 },
    { "黃金蘑菇", TP_MUSH, TR_GOLD, EL_PHYS, 0, 0xF8D030, 6, 1, 8, 99 },
    { "小骷髏", TP_SKEL, TR_NONE, EL_DARK, 0, 0xE8E8E0, 6, 2, 3, 10 },
    { "骷髏兵", TP_SKEL, TR_NONE, EL_DARK, 0, 0xD8D8C8, 8, 2, 6, 14 },
    { "骷髏弓手", TP_SKEL, TR_SWIFT, EL_DARK, 0, 0xC8D8B0, 8, 3, 8, 18 },
    { "骷髏法師", TP_SKEL, TR_NONE, EL_DARK, 0, 0xB0A8D8, 10, 4, 12, 22 },
    { "死亡騎士", TP_SKEL, TR_ARMOR, EL_DARK, 0, 0x8A8A9A, 16, 4, 18, 32 },
    { "巫妖", TP_SKEL, TR_VAMP, EL_DARK, 0, 0x7A5BA0, 14, 5, 24, 50 },
    { "骨龍幼體", TP_SKEL, TR_NONE, EL_FIRE, 0, 0xD0C8B8, 20, 5, 28, 60 },
    { "黃金骷髏", TP_SKEL, TR_GOLD, EL_DARK, 0, 0xF8D030, 8, 2, 10, 99 },
    { "虛空巫妖", TP_SKEL, TR_VAMP, EL_DARK, 0, 0x4A3A6A, 18, 6, 40, 99 },
    { "小蜘蛛", TP_SPIDER, TR_NONE, EL_PHYS, 0, 0x7A5A3A, 5, 2, 2, 8 },
    { "毒蜘蛛", TP_SPIDER, TR_POISON, EL_POIS, 0, 0x5BA03A, 6, 2, 4, 12 },
    { "狼蛛", TP_SPIDER, TR_SPIKE, EL_PHYS, 0, 0x8A6A4A, 8, 3, 6, 16 },
    { "跳蛛", TP_SPIDER, TR_SWIFT, EL_PHYS, 0, 0xA08A5A, 7, 3, 8, 18 },
    { "織網者", TP_SPIDER, TR_SPIKE, EL_ICE, 0, 0x6A6A8A, 11, 2, 10, 20 },
    { "劇毒母蛛", TP_SPIDER, TR_POISON, EL_POIS, 0, 0x4A7A2A, 12, 3, 14, 26 },
    { "影織者", TP_SPIDER, TR_SWIFT, EL_DARK, 0, 0x3A3A4A, 13, 4, 20, 36 },
    { "水晶蜘蛛", TP_SPIDER, TR_ARMOR, EL_ICE, 0, 0x9ADBE8, 15, 4, 24, 44 },
    { "黃金蜘蛛", TP_SPIDER, TR_GOLD, EL_POIS, 0, 0xF8D030, 6, 2, 12, 99 },
    { "小幽靈", TP_GHOST, TR_NONE, EL_DARK, 0, 0xD8E8F0, 5, 2, 4, 12 },
    { "哭泣幽靈", TP_GHOST, TR_NONE, EL_DARK, 0, 0xA8C8E8, 7, 2, 6, 14 },
    { "怨靈", TP_GHOST, TR_VAMP, EL_DARK, 0, 0x8A7AB0, 9, 3, 10, 20 },
    { "影幽靈", TP_GHOST, TR_SWIFT, EL_DARK, 0, 0x4A4A6A, 10, 3, 12, 24 },
    { "瘟疫幽靈", TP_GHOST, TR_POISON, EL_POIS, 0, 0x7A9A5A, 12, 3, 16, 28 },
    { "虛空幽靈", TP_GHOST, TR_REGEN, EL_DARK, 0, 0x5A3A8A, 15, 4, 24, 44 },
    { "夢魘", TP_GHOST, TR_VAMP, EL_DARK, 0, 0xB03A6B, 17, 5, 30, 60 },
    { "黃金幽靈", TP_GHOST, TR_GOLD, EL_ICE, 0, 0xF8D030, 6, 2, 14, 99 },
    { "永恆怨靈", TP_GHOST, TR_NONE, EL_ICE, 0, 0xE8E8F8, 20, 6, 44, 99 },
    { "草蛇", TP_SNAKE, TR_NONE, EL_PHYS, 0, 0x58C858, 5, 2, 1, 8 },
    { "毒蛇", TP_SNAKE, TR_POISON, EL_POIS, 0, 0x7BD747, 6, 2, 3, 10 },
    { "蟒蛇", TP_SNAKE, TR_NONE, EL_PHYS, 0, 0x8A7A4A, 12, 2, 6, 16 },
    { "眼鏡蛇", TP_SNAKE, TR_POISON, EL_PHYS, 0, 0xC8B060, 8, 3, 8, 18 },
    { "火焰蛇", TP_SNAKE, TR_BOOM, EL_FIRE, 0, 0xF87830, 10, 3, 12, 22 },
    { "冰霜蛇", TP_SNAKE, TR_NONE, EL_ICE, 0, 0x9ADBE8, 12, 3, 16, 28 },
    { "雷蛇", TP_SNAKE, TR_SWIFT, EL_BOLT, 0, 0xF8D030, 12, 4, 20, 36 },
    { "虛空蛇", TP_SNAKE, TR_VAMP, EL_DARK, 0, 0x5A3A8A, 16, 5, 30, 60 },
    { "黃金蛇", TP_SNAKE, TR_GOLD, EL_PHYS, FL_FLEE, 0xF8D030, 5, 1, 10, 99 },
    { "小石像", TP_GOLEM, TR_ARMOR, EL_PHYS, 0, 0x9A9AA5, 12, 1, 5, 12 },
    { "泥魔像", TP_GOLEM, TR_NONE, EL_PHYS, 0, 0x8A6A4A, 14, 2, 8, 16 },
    { "石魔像", TP_GOLEM, TR_ARMOR, EL_FIRE, 0, 0x7A7A8A, 18, 2, 12, 22 },
    { "鐵魔像", TP_GOLEM, TR_ARMOR, EL_FIRE, 0, 0x6A7A8A, 22, 3, 18, 30 },
    { "熔岩魔像", TP_GOLEM, TR_BOOM, EL_FIRE, 0, 0xC85030, 24, 4, 22, 38 },
    { "水晶魔像", TP_GOLEM, TR_REGEN, EL_ICE, 0, 0x9ADBE8, 26, 4, 28, 48 },
    { "虛空魔像", TP_GOLEM, TR_NONE, EL_DARK, 0, 0x4A3A6A, 32, 5, 40, 70 },
    { "黃金魔像", TP_GOLEM, TR_GOLD, EL_PHYS, 0, 0xF8D030, 16, 3, 16, 99 },
    { "永恆魔像", TP_GOLEM, TR_ARMOR, EL_PHYS, 0, 0xD8D8E8, 40, 6, 55, 99 },
    { "幼龍", TP_DRAGON, TR_NONE, EL_PHYS, 0, 0x58C858, 12, 3, 8, 18 },
    { "綠龍", TP_DRAGON, TR_POISON, EL_PHYS, 0, 0x3E8B3E, 16, 4, 12, 24 },
    { "火龍", TP_DRAGON, TR_BOOM, EL_FIRE, 0, 0xE04848, 18, 5, 16, 30 },
    { "冰龍", TP_DRAGON, TR_NONE, EL_ICE, 0, 0x9ADBE8, 20, 5, 22, 38 },
    { "雷龍", TP_DRAGON, TR_SWIFT, EL_BOLT, 0, 0xF8D030, 22, 6, 28, 48 },
    { "影龍", TP_DRAGON, TR_VAMP, EL_DARK, 0, 0x3A3A55, 26, 6, 36, 60 },
    { "虛空龍", TP_DRAGON, TR_NONE, EL_DARK, 0, 0x6A3AB0, 32, 7, 48, 80 },
    { "黃金龍", TP_DRAGON, TR_GOLD, EL_FIRE, 0, 0xF8D030, 18, 4, 20, 99 },
    { "永恆龍", TP_DRAGON, TR_NONE, EL_FIRE, 0, 0xF0E8D8, 40, 8, 65, 99 },
    { "小魔眼", TP_EYE, TR_NONE, EL_PHYS, 0, 0x4890F8, 6, 2, 5, 12 },
    { "血眼", TP_EYE, TR_VAMP, EL_PHYS, 0, 0xE04848, 8, 3, 8, 18 },
    { "毒眼", TP_EYE, TR_POISON, EL_POIS, 0, 0x58C858, 9, 3, 10, 20 },
    { "火眼", TP_EYE, TR_BOOM, EL_FIRE, 0, 0xF87830, 11, 4, 14, 26 },
    { "冰眼", TP_EYE, TR_NONE, EL_ICE, 0, 0x9ADBE8, 13, 4, 18, 32 },
    { "雷眼", TP_EYE, TR_SWIFT, EL_BOLT, 0, 0xF8D030, 15, 5, 24, 40 },
    { "虛空之眼", TP_EYE, TR_NONE, EL_DARK, 0, 0x6A3AB0, 20, 6, 36, 60 },
    { "黃金之眼", TP_EYE, TR_GOLD, EL_BOLT, 0, 0xF8D030, 9, 3, 16, 99 },
    { "永恆之眼", TP_EYE, TR_NONE, EL_BOLT, 0, 0xE8E8F8, 26, 7, 55, 99 },
    { "小惡魔", TP_IMP, TR_NONE, EL_PHYS, 0, 0xB05A3A, 6, 2, 3, 10 },
    { "火焰小惡魔", TP_IMP, TR_BOOM, EL_FIRE, 0, 0xF87830, 8, 3, 6, 14 },
    { "毒小惡魔", TP_IMP, TR_POISON, EL_POIS, 0, 0x7BD747, 9, 3, 8, 16 },
    { "影小惡魔", TP_IMP, TR_SWIFT, EL_DARK, 0, 0x4A4460, 11, 4, 12, 22 },
    { "吸血小惡魔", TP_IMP, TR_VAMP, EL_DARK, 0, 0xB03A5B, 13, 4, 16, 28 },
    { "虛空小惡魔", TP_IMP, TR_NONE, EL_DARK, 0, 0x6A3AB0, 17, 5, 26, 44 },
    { "夢魘小惡魔", TP_IMP, TR_NONE, EL_DARK, 0, 0x5B2A86, 20, 6, 34, 56 },
    { "黃金小惡魔", TP_IMP, TR_GOLD, EL_PHYS, FL_FLEE, 0xF8D030, 7, 2, 12, 99 },
    { "永恆小惡魔", TP_IMP, TR_NONE, EL_POIS, 0, 0xD8B8E8, 26, 7, 50, 99 },
    { "野狼", TP_WOLF, TR_NONE, EL_PHYS, 0, 0x8A8A9A, 7, 2, 2, 8 },
    { "灰狼", TP_WOLF, TR_NONE, EL_PHYS, 0, 0x6A6A7A, 9, 3, 4, 12 },
    { "疾風狼", TP_WOLF, TR_SWIFT, EL_BOLT, 0, 0xA8B8C8, 10, 3, 8, 18 },
    { "影狼", TP_WOLF, TR_NONE, EL_DARK, 0, 0x3A3A4A, 13, 4, 12, 22 },
    { "火焰狼", TP_WOLF, TR_NONE, EL_FIRE, 0, 0xF87830, 15, 4, 16, 28 },
    { "冰原狼", TP_WOLF, TR_NONE, EL_ICE, 0, 0xD8E8F0, 17, 5, 20, 34 },
    { "雷狼", TP_WOLF, TR_SWIFT, EL_BOLT, 0, 0xF8D030, 19, 5, 26, 44 },
    { "虛空狼", TP_WOLF, TR_VAMP, EL_DARK, 0, 0x5A3A8A, 24, 6, 38, 64 },
    { "黃金狼", TP_WOLF, TR_GOLD, EL_PHYS, 0, 0xF8D030, 10, 3, 14, 99 },
};
#define MON_N (int)(sizeof(MONS) / sizeof(MONS[0]))
static const boss_t BOSSES[] = {
    { "史萊姆王", TP_SLIME, TR_NONE, EL_PHYS, 0x7BD747, 30, 3 },
    { "蝙蝠君主", TP_BAT, TR_VAMP, EL_POIS, 0x5B2A86, 26, 4 },
    { "蘑菇長老", TP_MUSH, TR_POISON, EL_ICE, 0xE04848, 34, 4 },
    { "骷髏將軍", TP_SKEL, TR_ARMOR, EL_DARK, 0xE8D8A0, 40, 5 },
    { "蜘蛛女王", TP_SPIDER, TR_POISON, EL_FIRE, 0xB060F0, 38, 6 },
    { "幽靈船長", TP_GHOST, TR_SWIFT, EL_FIRE, 0xA8C8E8, 36, 6 },
    { "世界蛇", TP_SNAKE, TR_POISON, EL_BOLT, 0x3E8B3E, 48, 6 },
    { "大地魔像", TP_GOLEM, TR_ARMOR, EL_PHYS, 0x8A6A4A, 60, 6 },
    { "焰龍王", TP_DRAGON, TR_BOOM, EL_FIRE, 0xE04848, 55, 8 },
    { "虛空之眼", TP_EYE, TR_VAMP, EL_DARK, 0x6A3AB0, 50, 8 },
    { "地獄三頭狼", TP_WOLF, TR_SWIFT, EL_FIRE, 0x8A2A3A, 58, 9 },
    { "夢魘之王", TP_IMP, TR_VAMP, EL_DARK, 0x5B2A86, 60, 9 },
    { "瘟疫巫妖", TP_SKEL, TR_POISON, EL_POIS, 0x6A8B3A, 62, 10 },
    { "熔岩巨像", TP_GOLEM, TR_BOOM, EL_FIRE, 0xC85030, 80, 10 },
    { "雷霆龍皇", TP_DRAGON, TR_SWIFT, EL_BOLT, 0xF8D030, 75, 11 },
    { "永恆蜘蛛母", TP_SPIDER, TR_GOLD, EL_PHYS, 0xF8D030, 70, 11 },
    { "時空魔眼", TP_EYE, TR_SWIFT, EL_BOLT, 0x6AE8D8, 78, 12 },
    { "深淵惡魔", TP_IMP, TR_BOOM, EL_FIRE, 0xB03A3A, 90, 12 },
    { "虛空龍神", TP_DRAGON, TR_VAMP, EL_DARK, 0x6A3AB0, 100, 13 },
    { "永恆主宰", TP_DRAGON, TR_NONE, EL_PHYS, 0xF0E8D8, 120, 14 },
};
#define BOSS_N (int)(sizeof(BOSSES) / sizeof(BOSSES[0]))

/* ---------------- 存檔 ---------------- */
enum { SHOP_EMPTY, SHOP_GEAR, SHOP_POTION };
typedef struct { uint8_t kind; gear_t gr; uint8_t potion; } shop_t;
typedef struct {
    uint32_t magic, ver;
    int gold, best, best_depth, prestige_pts, prestige_n;
    int cls, tier, branch, lv, exp, sp;
    int8_t skills[64];
    int perm[P_KINDS];
    int gup[3];              /* 鍛鍊：血量／攻擊／背包 的升級次數 */
    int has_class;
    gear_t equip[SL_KINDS];  /* 身上 4 件 */
    wh_t wh[WH_MAX];         /* 倉庫 30 格 */
    uint8_t belt[BELT_MAX];  /* 藥水腰帶 3 格（PT_ 值，PT_NONE = 空） */
    uint32_t last_seen;      /* 上次存檔時間（離線進度用） */
    shop_t shop[4];          /* 商店貨架 4 格（存檔，重開不變） */
} save_t;
static save_t S;
#define SAVE_MAGIC 0x47524F4Bu
#define SAVE_VER 4

static bool g_sim;                  /* 離線快轉中（快轉時不寫檔，offline_sim 結尾統一寫一次） */
#ifdef ESP_PLATFORM
/* 板子：存 NVS。save_game 只做記號，game_tick 每 30 秒、關閉 App 時才真的寫，少磨損快閃也少卡畫面 */
#define SAVE_FLUSH_TICKS 150
static bool g_save_dirty;
static bool g_save_blocked;         /* 讀檔出錯（不是沒有存檔）：這次開機不寫，免得新角色蓋掉舊檔 */
static void save_write(void)
{
    if(g_save_blocked) return;
    nvs_handle_t h;
    esp_err_t err = nvs_open("pixelgame", NVS_READWRITE, &h);
    if(err == ESP_OK) {
        err = nvs_set_blob(h, "save", &S, sizeof(S));
        if(err == ESP_OK) err = nvs_commit(h);
        nvs_close(h);
    }
    if(err == ESP_OK) g_save_dirty = false;
    else ESP_LOGE("game", "save failed: %s", esp_err_to_name(err));   /* 記號留著，下次再寫 */
}
static bool save_read(save_t * out)
{
    nvs_handle_t h;
    size_t len = sizeof(*out);
    esp_err_t err = nvs_open("pixelgame", NVS_READONLY, &h);
    if(err == ESP_OK) {
        err = nvs_get_blob(h, "save", out, &len);
        nvs_close(h);
    }
    /* NOT_FOUND＝第一次玩；INVALID_LENGTH＝舊版存檔，格式不合當新遊戲 */
    if(err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND && err != ESP_ERR_NVS_INVALID_LENGTH) {
        ESP_LOGE("game", "load failed, saving disabled: %s", esp_err_to_name(err));
        g_save_blocked = true;
    }
    return err == ESP_OK && len == sizeof(*out);
}
#else
static void save_write(void)
{
    FILE * f = fopen("save.dat", "wb");
    if(f) { fwrite(&S, sizeof(S), 1, f); fclose(f); }
}
static bool save_read(save_t * out)
{
    FILE * f = fopen("save.dat", "rb");
    if(!f) return false;
    bool ok = fread(out, sizeof(*out), 1, f) == 1;
    fclose(f);
    return ok;
}
#endif
/* 板子還沒對時會是 1970 年；早於 2023-11 的時間都當作不知道 */
#define CLOCK_MIN 1700000000
static bool clock_ok(time_t t) { return t >= CLOCK_MIN; }
static void save_game(void)
{
    if(g_sim) return;
    time_t now = time(NULL);
    if(clock_ok(now)) S.last_seen = (uint32_t)now;   /* 沒對時就保留上次的時間 */
#ifdef ESP_PLATFORM
    g_save_dirty = true;
#else
    save_write();
#endif
}
static void save_load(void)
{
    memset(&S, 0, sizeof(S));
    S.gold = 60; S.cls = CL_WAR; S.lv = 1;
    for(int i = 0; i < SL_KINDS; i++) S.equip[i].base = GEAR_EMPTY;
    save_t tmp;
    if(save_read(&tmp)) {
        /* 欄位要拿去查表，超出範圍就當壞檔丟掉 */
        bool ok = tmp.magic == SAVE_MAGIC && tmp.ver == SAVE_VER
                  && tmp.cls >= 0 && tmp.cls < CL_KINDS && tmp.tier >= 0 && tmp.tier <= 3
                  && (tmp.tier == 0 || (tmp.branch >= 0 && tmp.branch <= 1))
                  && tmp.lv >= 1 && tmp.gup[0] >= 0 && tmp.gup[1] >= 0 && tmp.gup[2] >= 0;
        if(ok) {
            S = tmp;
            /* 裝備/倉庫/腰帶逐格驗證：不合法只清那格，不丟整個存檔 */
            for(int i = 0; i < SL_KINDS; i++)
                if(!gear_valid(&S.equip[i]) || GEAR_BASE[S.equip[i].base].slot != i) { memset(&S.equip[i], 0, sizeof(gear_t)); S.equip[i].base = GEAR_EMPTY; }
            for(int i = 0; i < WH_MAX; i++) {
                wh_t * w = &S.wh[i];
                if(w->type == WH_GEAR && !gear_valid(&w->gr)) w->type = WH_EMPTY;
                else if(w->type == WH_POTION && (w->potion == PT_NONE || w->potion >= PT_KINDS)) w->type = WH_EMPTY;
                else if(w->type > WH_POTION) w->type = WH_EMPTY;
            }
            for(int i = 0; i < BELT_MAX; i++) if(S.belt[i] >= PT_KINDS) S.belt[i] = PT_NONE;
            /* 強化等級超過 10 夾回 10（規格：不丟檔） */
            for(int i = 0; i < SL_KINDS; i++) if(S.equip[i].plus > 10) S.equip[i].plus = 10;
            for(int i = 0; i < WH_MAX; i++) if(S.wh[i].type == WH_GEAR && S.wh[i].gr.plus > 10) S.wh[i].gr.plus = 10;
            for(int i = 0; i < 4; i++) {
                shop_t * sh = &S.shop[i];
                if(sh->kind == SHOP_GEAR) { if(!gear_valid(&sh->gr)) sh->kind = SHOP_EMPTY; else if(sh->gr.plus > 10) sh->gr.plus = 10; }
                else if(sh->kind == SHOP_POTION) { if(sh->potion == PT_NONE || sh->potion >= PT_KINDS) sh->kind = SHOP_EMPTY; }
                else if(sh->kind > SHOP_POTION) sh->kind = SHOP_EMPTY;
            }
        }
    }
    S.magic = SAVE_MAGIC; S.ver = SAVE_VER;
}

/* ---------------- 執行期狀態 ---------------- */
enum { ST_SELECT, ST_CAMP, ST_SKILL, ST_JOB, ST_PRESTIGE, ST_BLESS, ST_RAID, ST_RESULT, ST_EQUIP, ST_BELT, ST_OFFLINE, ST_SHOP };
enum { EV_NONE, EV_CHEST, EV_ENEMY, EV_TRAP, EV_CHOICE };
#define BAG_MAX 22
#define STEP_MS 1000   /* 一步的毫秒數，時間數字都從這裡推 */
/* 放置節奏：一層 20 個事件、每個事件走 30 步，加上戰鬥一層約 10 分鐘 */
#define EVENTS_PER_DEPTH 20
#define STEPS_PER_EVENT 30
#define REGEN_STEPS 1500  /* 走路自然回血：這麼多步回滿一條血。事件變多了，不回血撐不過一層 */
static pix_view_t g_view;
static lv_obj_t * g_canvas;
static lv_timer_t * g_timer;
static bool g_active;
static int g_state = ST_CAMP;
static int g_tick;
static int g_hp;                          /* 目前血量（進地城時補滿） */
static int g_depth, g_steps, g_events;
typedef struct { uint8_t is_gear; item_t it; gear_t gr; uint8_t potion; } bag_t;
static bag_t g_bag[BAG_MAX];
static int g_bag_n, g_run_value;
/* 上一趟成功帶回的戰利品：營地的背包格顯示這些（背包本身撤離時已換成金幣） */
static bag_t g_last[BAG_MAX];
static int g_last_n;
static int g_ev = EV_NONE;
static bool g_fighting, g_boss;
static int g_en_hp, g_en_max, g_en_atk;
static int g_en_tpl, g_en_trait, g_en_flags, g_boss_lv, g_poison;
static int g_en_elem;
static int g_run_res[EL_KINDS];   /* 本趟抗性藥給的抗性（整趟有效） */
static int g_rage_left;           /* 狂暴藥剩餘場數 */
static int g_antidote;            /* 解毒藥免疫剩餘步數 */
static int g_regen;               /* 自然回血的累積餘數 */
static bool g_off_raid;           /* 離線補算結束時還在探索中：看完離線畫面要接著玩 */
static uint32_t g_en_cA;
static char g_en_label[32];
static bool g_extracting, g_revive_used;
static int g_extract_left;
static char g_msg[64] = "點擊出發進入地城!";
/* 本趟祝福（roguelite 三選一，出發時抽） */
enum { BL_NONE, BL_ATK, BL_DEF, BL_LEECH, BL_RUN, BL_GREED, BL_LUCK, BL_POT, BL_THORN, BL_EXP, BL_BOSS, BL_REGEN, BL_CHEST, BL_KINDS };
static const char * const BL_NAME[BL_KINDS] = { "", "狂暴", "鐵壁", "吸血鬼", "疾跑", "貪婪", "幸運", "藥師", "荊棘", "博學", "巨人殺手", "再生", "寶箱獵人" };
static const char * const BL_DESC[BL_KINDS] = { "", "攻擊+30%", "受傷-25%", "擊殺回血+3", "撤離只要2步", "物品價值+25%" /* 原 +50% */, "稀有權重+50%", "藥水回80%", "反彈50%傷害", "經驗+50%", "對BOSS+60%", "走動回血2倍", "寶箱率+20%" };
static int g_bless_opts[3];
static int g_bless;                 /* 本趟選的祝福 */
static int g_choice;                /* 選擇事件：0 商人 1 祭壇 2 賭博寶箱 */
static int g_choice_left;           /* 選擇事件自動決定倒數（tick 數，15 = 3 秒） */
static int g_sim_runs, g_sim_deaths, g_sim_exp;
static int g_off_min, g_off_gold, g_off_exp, g_off_runs, g_off_deaths;
static int g_off_depth;   /* 離線期間到過的最深層 */
static int g_streak;                /* 連殺（不受傷連續擊殺） */
static int g_en_flash, g_hurt_flash, g_tap_cd, g_en_flee;
static int g_altar_atk;   /* 祭壇獻祭的本趟攻擊加成 */
static uint32_t g_msg_color = 0xFFFFFF;
static int g_gain, g_lost, g_gain_exp;
static int g_autosell;   /* 撤離時倉庫滿自動賣出的件數 */
static bool g_result_win;
static int g_page;                        /* 技能頁：0=鍛鍊，1..=技能分頁 */
static int g_eq_slot = -1, g_eq_page, g_eq_detail = -1;   /* 裝備畫面：篩選部位/頁/詳細（倉庫索引） */
static int g_eq_eq = -1;                                  /* 詳細來源是身上裝備時的部位（-1 = 倉庫） */
static bool g_eq_arm;                                     /* 強化待確認（再點一次才執行） */
static char g_eq_note[48];                                /* 詳細面板的一行提示（強化結果等） */
static char g_shop_note[48];                              /* 商店的一行提示 */
static int g_eq_list[WH_MAX], g_eq_cnt;
static int g_belt_page;
static const char * const SLOT_NAME[SL_KINDS] = { "武器", "頭盔", "鎧甲", "飾品" };
/* 腰帶畫面從 x=62 畫到 117，寬 55 以內（中文 10、ASCII 4）；原「火抗+30% 本趟」等寬 60 以上會出框 */
static const char * const PT_DESC[PT_KINDS] = { "", "回復血量30%", "回復血量50%", "回復血量80%", "火抗+30%", "冰抗+30%",
    "雷抗+30%", "毒抗+30%", "暗抗+30%", "物抗+20%", "攻擊+30%", "解毒免疫10" };
static bool g_prestige_arm;               /* 輪迴確認 */
typedef struct { char txt[32]; int x, y, ttl; uint32_t color; } float_t;   /* 中文 3 位元組一字，要留夠 */
static float_t g_floats[4];

/* ---------------- 衍生數值 ---------------- */
static int sk_sum(int eff)
{
    int t = 0;
    for(int i = 0; i < SKILL_N; i++)
        if(SKILLS[i].cls == S.cls && SKILLS[i].eff == eff) t += SKILLS[i].per * S.skills[i];
    return t;
}
static int perm_pct(int p) { return S.perm[p] * PERM_PER[p]; }
static int gear_affix_sum(int type)
{
    int t = 0;
    for(int i = 0; i < SL_KINDS; i++) {
        if(!gear_valid(&S.equip[i])) continue;
        for(int a = 0; a < 3; a++) if(S.equip[i].affix_type[a] == type) t += affix_eff(&S.equip[i], a);
    }
    return t;
}
static int gear_resist_total(int el)
{
    int v = 0;
    for(int i = 0; i < SL_KINDS; i++) v += gear_piece_resist(&S.equip[i], el);
    return v;
}
/* 玩家抗性：裝備 + 本趟藥水，上限 屬性 75%／物理 60% */
static int player_resist(int el)
{
    int v = gear_resist_total(el) + g_run_res[el];
    int cap = el == EL_PHYS ? 60 : 75;
    return v > cap ? cap : v;
}
static int weapon_elem(void)
{
    return gear_valid(&S.equip[SL_WEAPON]) ? GEAR_BASE[S.equip[SL_WEAPON].base].elem : EL_PHYS;
}
static int stat_hp(void)
{
    int v = CL_HP[S.cls] + (S.lv - 1) * CL_GHP[S.cls] + S.gup[0] * 5 + sk_sum(E_HP);
    for(int i = 0; i < SL_KINDS; i++) v += gear_piece_hp(&S.equip[i]);
    if(S.tier >= 1) v += 10; if(S.tier >= 2) v += 20; if(S.tier >= 3) v += 30;
    v = v * (100 + sk_sum(E_MASTERY) + perm_pct(P_HP)) / 100;
    return v;
}
static int stat_atk(void)
{
    int v = CL_ATK[S.cls] + (S.lv - 1) + S.gup[1] + sk_sum(E_ATK);
    for(int i = 0; i < SL_KINDS; i++) v += gear_piece_atk(&S.equip[i]);
    if(S.tier >= 1) v += 2; if(S.tier >= 2) v += 4; if(S.tier >= 3) v += 6;
    v = v * (100 + sk_sum(E_MASTERY) + perm_pct(P_ATK)) / 100;
    return v;
}
static int bag_cap(void) { int c = 6 + S.gup[2]; return c > 22 ? 22 : c; }   /* 原上限 16；BAG_MAX 與 draw_bag 本來就畫 22 格 */
static int exp_need(int lv) { return 30 + lv * lv * 3 + lv * 20; }
static const char * job_name(void)
{
    if(S.tier == 0) return CL_NAME[S.cls];
    if(S.tier == 1) return JOB_T1[S.cls][S.branch];
    if(S.tier == 2) return JOB_T2[S.cls][S.branch];
    static char b[24];
    lv_snprintf(b, sizeof(b), "覺醒%s", JOB_T2[S.cls][S.branch]);
    return b;
}
static bool skill_unlocked(int i)
{
    const skilldef_t * d = &SKILLS[i];
    if(d->tier == 0) return true;
    if(d->tier == 1) return S.tier >= 1 && S.branch == d->branch;
    if(d->tier == 2) return S.tier >= 2 && S.branch == d->branch;
    return S.tier >= 3;
}
static int prestige_gain(void)
{
    if(S.lv < 40) return 0;
    int g = (S.lv - 40) * 2 + S.best_depth / 2 + S.prestige_n * 5;
    return g * (100 + sk_sum(E_PSTIGE)) / 100;
}

static void set_msg(const char * s, uint32_t color)
{
    lv_snprintf(g_msg, sizeof(g_msg), "%s", s);
    g_msg_color = color;
}
static void add_float(const char * s, int x, int y, uint32_t color)
{
    for(int i = 0; i < 4; i++) {
        if(g_floats[i].ttl <= 0) {
            lv_snprintf(g_floats[i].txt, sizeof(g_floats[i].txt), "%s", s);
            g_floats[i].x = x; g_floats[i].y = y; g_floats[i].ttl = 6;
            g_floats[i].color = color;
            return;
        }
    }
}
static void gain_exp(int v)
{
    v = v * (100 + sk_sum(E_EXP) + perm_pct(P_EXP) + gear_affix_sum(AF_EXP) + (g_bless == BL_EXP ? 50 : 0)) / 100;
    g_gain_exp += v;
    if(g_sim) g_sim_exp += v;
    S.exp += v;
    while(S.exp >= exp_need(S.lv)) {
        S.exp -= exp_need(S.lv);
        S.lv++; S.sp++;
        add_float("升級!", 14, 14, 0xF8D030);
    }
}

/* ---------------- 地城邏輯 ---------------- */
/* 稀有度抽選（物品與裝備共用）。
 * 仿 POE：大多是普通貨，每高一級約少一個數量級，傳說 0.02%~0.1%（使用者指定 0.0 幾 %）；深度與幸運只能慢慢往上推。
 * 單位是十萬分之一，剩下的都是生鏽。幸運：開鎖每點 +5%、命運之輪每級 +2%、幸運祝福 +50%，整體相乘。 */
static int rarity_roll(int depth)
{
    int d = depth > 50 ? 50 : depth;
    int w[RA_KINDS] = {
        [RA_FINE] = 22000 + 600 * d,
        [RA_RARE] = 5000 + 250 * d,
        [RA_EPIC] = 300 + 30 * d,
        [RA_LEGEND] = 20 + 3 * d / 2,
        [RA_MYTHIC] = d >= 15 ? 3 + (d - 15) / 5 : 0,
        [RA_ETERNAL] = d >= 30 ? 1 : 0,
    };
    int boost = sk_sum(E_LUCK) * 5 + perm_pct(P_LUCK) + (g_bless == BL_LUCK ? 50 : 0);
    int roll = lv_rand(0, 99999);
    for(int i = RA_KINDS - 1; i >= RA_FINE; i--) {   /* 從最稀有的開始比，幸運很高時被擠掉的是低階 */
        int p = w[i] * (100 + boost) / 100;
        if(roll < p) return i;
        roll -= p;
    }
    return RA_RUSTY;
}
static int item_make(int depth, item_t * it)
{
    int rar = rarity_roll(depth);
    it->rarity = (uint8_t)rar;
    it->kind = (uint8_t)lv_rand(0, IT_KINDS - 1);
    it->value = KIND_BASE[it->kind] * RA_MULT[rar] * (3 + depth) / 3;
    it->value = it->value * (100 + sk_sum(E_GREED) + gear_affix_sum(AF_GOLD) + perm_pct(P_GOLD) + (g_bless == BL_GREED ? 25 /* 原 50 */ : 0)) / 100;
    return rar;
}
static void gear_roll_affixes(int depth, gear_t * g);
static void gear_make(int depth, gear_t * g)
{
    memset(g, 0, sizeof(*g));
    g->rarity = (uint8_t)rarity_roll(depth);
    /* 基礎件：req_depth <= 深度+2，權重 = req_depth+1（越深的件越容易出） */
    int total = 0;
    for(int i = 0; i < GEAR_N; i++) if(GEAR_BASE[i].req_depth <= depth + 2) total += GEAR_BASE[i].req_depth + 1;
    int roll = lv_rand(0, total - 1), pick = 0;
    for(int i = 0; i < GEAR_N; i++) {
        if(GEAR_BASE[i].req_depth > depth + 2) continue;
        int w = GEAR_BASE[i].req_depth + 1;
        if(roll < w) { pick = i; break; }
        roll -= w;
    }
    g->base = (uint16_t)pick;
    gear_roll_affixes(depth, g);
}
/* 詞綴：數量看稀有度，數值隨深度接近上限，同件不重複同種 */
static void gear_roll_affixes(int depth, gear_t * g)
{
    int na = RA_AFFIX_N[g->rarity];
    int t100 = depth + lv_rand(0, 30); if(t100 > 100) t100 = 100;
    for(int k = 0; k < na; k++) {
        int type = AF_NONE;
        for(int tries = 0; tries < 8; tries++) {
            int cand = lv_rand(AF_RES_FIRE, AF_THORN);
            bool dup = false;
            for(int a = 0; a < k; a++) if(g->affix_type[a] == cand) dup = true;
            if(!dup) { type = cand; break; }
        }
        if(type == AF_NONE) break;
        int lo, hi;
        switch(type) {
            case AF_RES_FIRE: case AF_RES_ICE: case AF_RES_BOLT: case AF_RES_POIS: case AF_RES_DARK: lo = 5; hi = 20; break;
            case AF_RES_PHYS: lo = 3; hi = 12; break;
            case AF_CRIT: lo = 2; hi = 8; break;
            case AF_DODGE: lo = 2; hi = 6; break;
            case AF_GOLD: case AF_EXP: lo = 5; hi = 25; break;
            case AF_LEECH: lo = 1; hi = 4; break;
            case AF_ATK: lo = 1; hi = 1 + depth / 3; if(hi < 2) hi = 2; if(hi > 255) hi = 255; break;
            case AF_HP: lo = 3; hi = 3 + depth; if(hi > 255) hi = 255; break;   /* affix_val 是 uint8_t */
            default: lo = 1; hi = 5; break;   /* AF_THORN */
        }
        g->affix_type[k] = (uint8_t)type;
        g->affix_val[k] = (uint8_t)(lo + (hi - lo) * t100 / 100);
    }
}

/* ---------------- 商店 ---------------- */
/* 貨架：2 裝備（req_depth <= 最深紀錄，稀有度至少稀有：95% 稀有、4.95% 史詩、0.05% 傳說，不賣神話）+ 2 藥水（隨機種類）。
 * 價格 = 賣價 × 4。回營地自動刷新；手動刷新 200 × (1 + 最深紀錄/10) G。 */
static void shop_roll(void)
{
    int depth = S.best_depth - 2; if(depth < 0) depth = 0;   /* gear_make 的窗口是 req<=depth+2，正好 <= 最深紀錄 */
    for(int i = 0; i < 2; i++) {
        gear_make(depth, &S.shop[i].gr);
        if(S.shop[i].gr.rarity < 2) {
            int r = lv_rand(0, 9999);
            S.shop[i].gr.rarity = (uint8_t)(r < 9500 ? RA_RARE : (r < 9995 ? RA_EPIC : RA_LEGEND));
            memset(S.shop[i].gr.affix_type, 0, sizeof(S.shop[i].gr.affix_type));
            memset(S.shop[i].gr.affix_val, 0, sizeof(S.shop[i].gr.affix_val));
            gear_roll_affixes(depth, &S.shop[i].gr);
        }
        S.shop[i].kind = SHOP_GEAR;
    }
    for(int i = 2; i < 4; i++) { S.shop[i].kind = SHOP_POTION; S.shop[i].potion = (uint8_t)roll_potion_type(); }
}
static int shop_price(const shop_t * sh)
{
    if(sh->kind == SHOP_GEAR) return gear_sell(&sh->gr) * 4;
    if(sh->kind == SHOP_POTION) return PT_PRICE[sh->potion] * 4;
    return 0;
}
/* 營地鍛鍊（血量／攻擊／背包）第 n 次升級的花費 */
static int camp_cost(int r, int n) { return (r == 0 ? 100 : (r == 1 ? 125 : 150)) * (n + 1); }
static int shop_refresh_cost(void) { return 200 * (1 + S.best_depth / 10); }

/* ---------------- 倉庫操作 ---------------- */
static int warehouse_count(void)
{
    int n = 0;
    for(int i = 0; i < WH_MAX; i++) if(S.wh[i].type != WH_EMPTY) n++;
    return n;
}
static bool warehouse_add_gear(const gear_t * g)
{
    for(int i = 0; i < WH_MAX; i++) if(S.wh[i].type == WH_EMPTY) { S.wh[i].type = WH_GEAR; S.wh[i].gr = *g; S.wh[i].potion = PT_NONE; return true; }
    return false;
}
static bool warehouse_add_potion(int pt)
{
    for(int i = 0; i < WH_MAX; i++) if(S.wh[i].type == WH_EMPTY) { S.wh[i].type = WH_POTION; S.wh[i].potion = (uint8_t)pt; return true; }
    return false;
}
static int warehouse_potion_count(void)
{
    int n = 0;
    for(int i = 0; i < WH_MAX; i++) if(S.wh[i].type == WH_POTION) n++;
    return n;
}

/* ---------------- 背包（12.1 滿包自動換最便宜） ---------------- */
/* 藥水撤離時進倉庫，不換金幣：比價用固定價，也不計入 g_run_value（否則撤離時金幣與藥水各拿一份） */
static int bag_entry_value(const bag_t * e)
{
    if(e->is_gear) return gear_sell(&e->gr);
    if(e->it.kind == IT_POTION) return PT_PRICE[e->potion];
    return e->it.value;
}
static int bag_run_value(const bag_t * e) { return (e->is_gear || e->it.kind == IT_POTION) ? 0 : e->it.value; }
static void bag_entry_name(const bag_t * e, char * buf, int bufsz)
{
    if(e->is_gear) {
        if(gear_valid(&e->gr) && e->gr.plus > 0) gear_name(&e->gr, buf, bufsz);
        else if(gear_valid(&e->gr)) lv_snprintf(buf, bufsz, "%s%s", RA_NAME[e->gr.rarity], GEAR_BASE[e->gr.base].name);
        else lv_snprintf(buf, bufsz, "裝備");
    } else if(e->it.kind == IT_POTION) lv_snprintf(buf, bufsz, "%s", PT_NAME[e->potion]);
    else lv_snprintf(buf, bufsz, "%s%s", RA_NAME[e->it.rarity], KIND_NAME[e->it.kind]);
}
static char g_swap_name[48];   /* 最近一次 bag_insert 換掉的物品名；沒換物為空字串 */
static bool bag_insert(bag_t * e)
{
    g_swap_name[0] = 0;
    if(g_bag_n < bag_cap()) {
        g_bag[g_bag_n++] = *e;
        g_run_value += bag_run_value(e);
        return true;
    }
    /* 滿了：找最便宜的可換對象；撿到藥水時只換非藥水 */
    bool want_potion = !e->is_gear && e->it.kind == IT_POTION;
    int cand = -1;
    for(int i = 0; i < g_bag_n; i++) {
        if(want_potion && !g_bag[i].is_gear && g_bag[i].it.kind == IT_POTION) continue;
        if(cand < 0 || bag_entry_value(&g_bag[i]) < bag_entry_value(&g_bag[cand])) cand = i;
    }
    if(cand < 0 || bag_entry_value(e) <= bag_entry_value(&g_bag[cand])) return false;
    char nm[48]; bag_entry_name(&g_bag[cand], nm, sizeof(nm));
    g_run_value -= bag_run_value(&g_bag[cand]);
    g_bag[cand] = *e;
    g_run_value += bag_run_value(e);
    lv_snprintf(g_swap_name, sizeof(g_swap_name), "%s", nm);   /* 呼叫端組成「換掉 X」訊息 */
    return true;
}
/* bag_insert 成功後的提示：有換物就顯示「換掉 X」，否則顯示原本的獲得訊息 */
static void bag_gain_msg(const char * gain_msg, uint32_t color)
{
    if(g_swap_name[0]) {
        char m[96]; lv_snprintf(m, sizeof(m), "換掉 %s", g_swap_name);
        set_msg(m, 0xF8A030);
    } else set_msg(gain_msg, color);
}
/* 掉落入口：寶箱 35%／擊殺 40% 是裝備，其餘照舊是物品（藥水物品會配藥水種類） */
static void loot_gain(int depth, bool from_chest, bool is_drop)
{
    bag_t e; memset(&e, 0, sizeof(e));
    if(lv_rand(0, 99) < (from_chest ? 35 : 40)) {
        gear_make(depth, &e.gr);
        e.is_gear = 1;
        if(bag_insert(&e)) {
            char nm[48]; bag_entry_name(&e, nm, sizeof(nm));
            char m[64]; lv_snprintf(m, sizeof(m), "%s %s!", is_drop ? "掉落" : "獲得", nm);
            bag_gain_msg(m, RA_COLOR[e.gr.rarity]);
        } else set_msg("背包滿了!", 0xF8A030);
    } else {
        int rar = item_make(depth, &e.it);
        if(e.it.kind == IT_POTION) e.potion = (uint8_t)roll_potion_type();
        if(bag_insert(&e)) {
            char m[64];
            if(e.it.kind == IT_POTION) lv_snprintf(m, sizeof(m), "%s %s!", is_drop ? "掉落" : "獲得", PT_NAME[e.potion]);
            else lv_snprintf(m, sizeof(m), "%s %s%s!", is_drop ? "掉落" : "獲得", RA_NAME[rar], KIND_NAME[e.it.kind]);
            bag_gain_msg(m, RA_COLOR[rar]);
        } else set_msg("背包滿了!", 0xF8A030);
    }
}
/* 藥水來源：src 0=腰帶 1=背包（腰帶優先） */
typedef struct { int src, idx; } pot_t;
static bool find_potion(int type, pot_t * out)
{
    for(int i = 0; i < BELT_MAX; i++) if(S.belt[i] == type) { out->src = 0; out->idx = i; return true; }
    for(int i = 0; i < g_bag_n; i++)
        if(!g_bag[i].is_gear && g_bag[i].it.kind == IT_POTION && g_bag[i].potion == type) { out->src = 1; out->idx = i; return true; }
    return false;
}
static void bag_remove(int idx)
{
    g_run_value -= bag_run_value(&g_bag[idx]);
    for(int j = idx + 1; j < g_bag_n; j++) g_bag[j - 1] = g_bag[j];
    g_bag_n--;
}
static void use_potion_at(pot_t p)
{
    if(p.src == 0) S.belt[p.idx] = PT_NONE;
    else bag_remove(p.idx);
}
/* 受傷/中毒後呼叫：解毒優先；血 <35% 時喝「夠用的最小瓶」，都不夠就喝最大的 */
static void potion_check(void)
{
    int mx = stat_hp();
    pot_t p;
    if(g_poison > 0 && find_potion(PT_ANTIDOTE, &p)) {
        use_potion_at(p);
        g_poison = 0; g_antidote = 3 * STEPS_PER_EVENT;   /* 約撐 3 個事件 */
        set_msg("喝下解毒藥!", 0x58C858);
        add_float("解毒!", 8, 30, 0x58C858);
    }
    if(g_hp * 100 >= mx * 35) return;
    int missing = mx - g_hp;
    static const int ht[3] = { PT_HEAL_S, PT_HEAL_M, PT_HEAL_L };
    int cover = -1, biggest = -1; pot_t pc, pb;
    for(int i = 0; i < 3; i++) {
        pot_t q;
        if(!find_potion(ht[i], &q)) continue;
        biggest = i; pb = q;
        int heal = mx * (PT_HEAL[ht[i]] + sk_sum(E_POTHEAL) + (g_bless == BL_POT ? 40 : 0)) / 100;
        if(cover < 0 && heal >= missing) { cover = i; pc = q; }
    }
    int pick = cover >= 0 ? cover : biggest;
    if(pick < 0) return;
    use_potion_at(cover >= 0 ? pc : pb);
    int heal = mx * (PT_HEAL[ht[pick]] + sk_sum(E_POTHEAL) + (g_bless == BL_POT ? 40 : 0)) / 100;
    g_hp += heal; if(g_hp > mx) g_hp = mx;
    g_poison = 0;
    char b[12]; lv_snprintf(b, sizeof(b), "+%d", heal);
    add_float(b, 8, 22, 0x58C858);
    char m[48]; lv_snprintf(m, sizeof(m), "喝下%s!", PT_NAME[ht[pick]]);
    set_msg(m, 0x58C858);
}
/* 遇敵時自動喝：對應屬性抗性藥（抗性低於門檻才喝，整趟有效不疊加）、BOSS 戰狂暴藥 */
static void potion_auto_battle(void)
{
    int el = g_en_elem;
    int thr = el == EL_PHYS ? 20 : 30;
    int pt = el == EL_PHYS ? PT_RES_PHYS : PT_RES_FIRE + (el - EL_FIRE);
    pot_t p;
    if(g_run_res[el] == 0 && player_resist(el) < thr && find_potion(pt, &p)) {
        use_potion_at(p);
        g_run_res[el] += el == EL_PHYS ? 20 : 30;
        char m[48]; lv_snprintf(m, sizeof(m), "喝下%s!", PT_NAME[pt]);
        set_msg(m, EL_COLOR[el]);
        add_float(PT_NAME[pt], 8, 30, EL_COLOR[el]);
    }
    if(g_boss_lv > 0 && g_rage_left == 0 && find_potion(PT_RAGE, &p)) {
        use_potion_at(p);
        g_rage_left = 3;
        set_msg("喝下狂暴藥!", 0xF8A030);
        add_float("狂暴!", 8, 30, 0xF8A030);
    }
}
static void die(void)
{
    if(!g_revive_used && sk_sum(E_REVIVE) > 0) {
        g_revive_used = true;
        g_hp = stat_hp() * (10 + sk_sum(E_REVIVE)) / 100;
        if(g_hp < 1) g_hp = 1;
        set_msg("不死發動!", 0xF8D030);
        add_float("復活!", 14, 14, 0xF8D030);
        return;
    }
    if(g_sim) { g_sim_runs++; g_sim_deaths++; }
    g_lost = g_bag_n;
    g_last_n = 0;   /* 死了沒帶回任何東西 */
    for(int i = 0; i < BELT_MAX; i++) S.belt[i] = PT_NONE;   /* 腰帶沒用掉的一起丟；身上與倉庫不丟 */
    g_bag_n = 0; g_run_value = 0;
    g_result_win = false;
    g_state = ST_RESULT;
    save_game();
}
static void extract_done(void)
{
    for(int i = 0; i < g_bag_n; i++) g_last[i] = g_bag[i];
    g_last_n = g_bag_n;
    /* 裝備與藥水進倉庫（滿了自動賣）；寶石/金幣/王冠照舊換金幣（已在 g_run_value 內） */
    int autosell = 0, autosell_gold = 0;
    for(int i = 0; i < g_bag_n; i++) {
        bag_t * e = &g_bag[i];
        if(e->is_gear) { if(!warehouse_add_gear(&e->gr)) { autosell++; autosell_gold += gear_sell(&e->gr); } }
        else if(e->it.kind == IT_POTION) { if(!warehouse_add_potion(e->potion)) { autosell++; autosell_gold += PT_PRICE[e->potion]; } }
    }
    for(int i = 0; i < BELT_MAX; i++) {
        if(S.belt[i] == PT_NONE) continue;
        if(!warehouse_add_potion(S.belt[i])) { autosell++; autosell_gold += PT_PRICE[S.belt[i]]; }
        S.belt[i] = PT_NONE;
    }
    g_autosell = autosell;
    g_gain = g_run_value + autosell_gold;
    S.gold += g_gain;
    if(g_run_value > S.best) S.best = g_run_value;
    gain_exp(10 + g_run_value / 16 /* 原 8 */);
    g_bag_n = 0; g_run_value = 0;
    g_result_win = true;
    g_state = ST_RESULT;
    if(g_sim) g_sim_runs++;
    save_game();
}
/* 玩家受傷：先套該屬性抗性（上限 75%/物理 60%），再套盾牆/鐵壁。回傳 true=有打中、false=閃避。 */
static bool hurt_player(int dmg, int elem, const char * why)
{
    int res = player_resist(elem);
    int before = dmg;
    dmg = dmg * (100 - res) / 100;
    dmg = dmg * (100 - sk_sum(E_SHIELD) - (g_bless == BL_DEF ? 25 : 0)) / 100;
    if(dmg < 1) dmg = 1;
    if(lv_rand(0, 99) < (S.cls == CL_ROG ? 5 : 0) + sk_sum(E_DODGE) + gear_affix_sum(AF_DODGE)) {
        add_float("閃避!", 10, 22, 0x98B8FF);
        set_msg("閃避成功!", 0x98B8FF);
        return false;
    }
    if(res >= 50 && dmg < before) add_float("抵抗", 30, 22, EL_COLOR[elem]);   /* 閃避了就不顯示抵抗 */
    g_hp -= dmg;
    g_streak = 0;
    g_hurt_flash = 2;
    if(g_fighting && g_en_hp > 0) {
        if(g_bless == BL_THORN) g_en_hp -= dmg / 2;
        g_en_hp -= gear_affix_sum(AF_THORN);
    }
    char b[12]; lv_snprintf(b, sizeof(b), "-%d", dmg);
    add_float(b, 16, 22, 0xE04848);
    if(g_hp <= 0) { g_hp = 0; die(); return true; }
    set_msg(why, 0xE04848);
    potion_check();
    return true;
}
/* 玩家攻擊結算：武器屬性剋怪 ×1.5、被剋 ×0.75，再乘 (100 - 怪對該屬性抗性)% */
static int player_hit_dmg(int dmg)
{
    int we = weapon_elem();
    if(we != EL_PHYS && g_en_elem != EL_PHYS) {
        if(el_beats(we, g_en_elem)) dmg = dmg * 150 / 100;
        else if(el_beats(g_en_elem, we)) dmg = dmg * 75 / 100;
    }
    dmg = dmg * (100 - mon_resist(g_en_elem, we)) / 100;
    return dmg < 1 ? 1 : dmg;
}
static void apply_enemy_stats(int hp, int atk)
{
    g_en_max = hp; g_en_hp = hp; g_en_atk = atk;
    int cut = sk_sum(E_FIRST) + sk_sum(E_METEOR);
    if(cut > 0) g_en_hp = g_en_max * (100 - (cut > 60 ? 60 : cut)) / 100;
    g_en_atk = g_en_atk * (100 - sk_sum(E_FREEZE)) / 100;
    if(g_en_atk < 1) g_en_atk = 1;
    g_ev = EV_ENEMY;
    g_fighting = true;
}
/* boss_lv: 0 一般怪 / 1 小BOSS（精英） / 2 大BOSS（每層專屬） */
/* 各區主屬性（每 10 層一區，-1 = 沒有）；永恆境不偏重 */
static const int8_t ZONE_EL[5][2] = { { EL_PHYS, EL_POIS }, { EL_ICE, EL_DARK }, { EL_FIRE, -1 }, { EL_BOLT, EL_DARK }, { -1, -1 } };
/* 從怪池挑一隻：有主屬性的區，60% 挑主屬性怪、40% 挑其他；其中一組是空的就整池挑 */
static int pick_mon(const int * pool, int pn, int depth)
{
    int zone = (depth - 1) / 10; if(zone > 4) zone = 4;
    if(ZONE_EL[zone][0] < 0) return pool[lv_rand(0, pn - 1)];
    bool want_main = lv_rand(0, 99) < 60;
    int sub[MON_N]; int sn = 0;
    for(int i = 0; i < pn; i++) {
        int el = MONS[pool[i]].elem;
        bool is_main = el == ZONE_EL[zone][0] || el == ZONE_EL[zone][1];
        if(is_main == want_main) sub[sn++] = pool[i];
    }
    return sn ? sub[lv_rand(0, sn - 1)] : pool[lv_rand(0, pn - 1)];
}
static void spawn_enemy(int boss_lv)
{
    int d = g_depth;
    g_boss_lv = boss_lv;
    g_boss = boss_lv > 0;
    if(boss_lv == 2) {
        int idx = (d / 5 - 1) % BOSS_N;
        int cycle = (d / 5 - 1) / BOSS_N;
        const boss_t * b = &BOSSES[idx];
        g_en_tpl = b->tpl; g_en_cA = b->cA; g_en_trait = b->trait; g_en_elem = b->elem; g_en_flags = 0;
        int hp = b->hp * (100 + (d - 5) * 9) / 100 * (100 + cycle * 50) / 100;
        int atk = b->atk + (d - 5) / 1 /* 原 /3 */ + cycle * 2;
        if(cycle > 0) lv_snprintf(g_en_label, sizeof(g_en_label), "真．%s", b->name);
        else lv_snprintf(g_en_label, sizeof(g_en_label), "%s", b->name);
        apply_enemy_stats(hp, atk);
        char m[64]; lv_snprintf(m, sizeof(m), "大BOSS %s 現身!", g_en_label);
        set_msg(m, 0xE04848);
        potion_auto_battle();
        return;
    }
    int pool[MON_N]; int pn = 0;
    int pd = d > 99 ? 99 : d;   /* 怪物表最深到 99；更深就用 99 的怪池（再靠 d 放大數值），否則池空會 lv_rand 除以零 */
    for(int i = 0; i < MON_N; i++)
        if(pd >= MONS[i].dmin && pd <= MONS[i].dmax) pool[pn++] = i;
    if(pn == 0) pool[pn++] = MON_N - 1;
    const mon_t * sp = &MONS[pick_mon(pool, pn, d)];
    if(sp->trait == TR_GOLD && lv_rand(0, 2) > 0) sp = &MONS[pick_mon(pool, pn, d)];  /* 黃金系降頻 */
    g_en_tpl = sp->tpl; g_en_cA = sp->cA; g_en_trait = sp->trait; g_en_elem = sp->elem; g_en_flags = sp->flags;
    int hp = sp->hp * (100 + (d - sp->dmin) * 10) / 100;
    int atk = sp->atk * (100 + (d - sp->dmin) * 25 /* 原 6 */) / 100 + d / 2 /* 原 /4：怪攻跟不上玩家，陷阱占總傷害 45% */;
    if(d > 20) hp = hp * (100 + (d - 20) * 12) / 100;
    if(boss_lv == 1) {
        hp = hp * 22 / 10; atk = atk * 13 / 10 + 1;
        lv_snprintf(g_en_label, sizeof(g_en_label), "精英%s", sp->name);
    } else lv_snprintf(g_en_label, sizeof(g_en_label), "%s", sp->name);
    if(sp->flags & FL_FLEE) g_en_flee = 3;
    apply_enemy_stats(hp, atk < 1 ? 1 : atk);
    char m[64];
    if(boss_lv == 1) { lv_snprintf(m, sizeof(m), "小BOSS %s!", g_en_label); set_msg(m, 0xF8A030); }
    else { lv_snprintf(m, sizeof(m), "%s出現了!", g_en_label); set_msg(m, sp->trait == TR_GOLD ? 0xF8D030 : 0xFFFFFF); }
    potion_auto_battle();
}
static int run_atk(void)
{
    return stat_atk() * (100 + (g_bless == BL_ATK ? 30 : 0) + (g_rage_left > 0 ? 30 : 0)) / 100 + g_altar_atk;
}
static void kill_enemy(void)
{
    g_fighting = false; g_ev = EV_NONE;
    g_streak++;
    int leech = sk_sum(E_LEECH) + (g_bless == BL_LEECH ? 3 : 0) + g_en_max * gear_affix_sum(AF_LEECH) / 100;
    if(leech > 0) { g_hp += leech; int mx = stat_hp(); if(g_hp > mx) g_hp = mx; }
    gain_exp((6 + g_depth * 2) * (g_boss_lv == 2 ? 5 : (g_boss_lv == 1 ? 2 : 1)) * (g_en_trait == TR_GOLD ? 3 : 1));
    if(g_streak >= 3) { char b[16]; lv_snprintf(b, sizeof(b), "%d連殺!", g_streak); add_float(b, 56, 14, 0xF8A030); }
    set_msg("敵人倒下了!", 0xFFFFFF);
    int drops = 0;
    if(g_boss_lv == 2) drops = 2;
    else if(g_boss_lv == 1) drops = 1;
    else if(g_en_trait == TR_GOLD) drops = 2;
    else { int drop_ch = 30 + ((g_streak > 0 && g_streak % 5 == 0) ? 25 : 0); if(lv_rand(0, 99) < drop_ch) drops = 1; }
    int dd = g_depth + (g_boss_lv == 2 ? 3 : (g_boss_lv == 1 ? 2 : 0)) + (g_en_trait == TR_GOLD ? 3 : 0);
    for(int k = 0; k < drops; k++) {
        loot_gain(dd, false, true);
        if(k == 0 && lv_rand(0, 99) < sk_sum(E_TREASURE)) { loot_gain(g_depth, false, true); set_msg("雙倍掉落!", 0xF8D030); }
    }
    if(g_en_trait == TR_GOLD) { S.gold += 30; add_float("+30G", 82, 14, 0xF8D030); }
    if(g_rage_left > 0) g_rage_left--;
    if(g_en_trait == TR_BOOM) hurt_player(2 + g_depth / 2, g_en_elem, "爆炸!");
    g_boss = false; g_boss_lv = 0;
    /* 存檔只在結算/穿脫/買賣/升級時寫（規格第 10 節），擊殺不再寫 */
}
static void do_event(void)
{
    g_events++;
    g_depth = 1 + (g_events - 1) / EVENTS_PER_DEPTH;
    bool first = (g_events - 1) % EVENTS_PER_DEPTH == 0;   /* 這一層的第一個事件 */
    if(g_depth > S.best_depth) S.best_depth = g_depth;   /* 只更新記憶體，結算時才寫檔 */
    if(first && g_depth % 5 == 0) { spawn_enemy(2); return; }  /* 每 5 深度第一個事件 = 大BOSS */
    if(first && g_depth % 3 == 0) { spawn_enemy(1); return; }  /* 每 3 深度第一個事件 = 小BOSS */
    if(lv_rand(0, 99) < 15) {
        g_ev = EV_CHOICE;
        g_choice = lv_rand(0, 2);
        g_choice_left = 15;   /* 3 秒（15 tick × 200ms）沒點自動決定 */
        set_msg(g_choice == 0 ? "神秘商人出現了!" : (g_choice == 1 ? "古代祭壇..." : "賭博寶箱!"), 0xF8D030);
        return;
    }
    int roll = lv_rand(0, 99);
    if(roll < 30 /* 原 40 */ + (g_bless == BL_CHEST ? 20 : 0)) {
        g_ev = EV_CHEST;
        loot_gain(g_depth, true, false);
    } else if(roll < 80) {
        spawn_enemy(0);
    } else {
        g_ev = EV_TRAP;
        int dmg = (1 + g_depth / 2) * (100 - sk_sum(E_TRAPRES)) / 100;
        hurt_player(dmg > 0 ? dmg : 1, EL_PHYS, "小心陷阱!");
    }
}
static void do_step(void)
{
    if(g_state != ST_RAID) return;
    if(g_ev == EV_CHOICE) return;   /* 等玩家抉擇，時間暫停 */
    if(g_poison > 0 && !g_fighting) {
        g_poison--;
        g_hp -= 1;
        if(g_hp <= 0) { g_hp = 0; die(); return; }
        potion_check();
    }
    if(g_fighting) {
        if((g_en_flags & FL_FLEE) && g_en_hp > 0 && --g_en_flee <= 0) {
            g_fighting = false; g_ev = EV_NONE;
            char fm[64]; lv_snprintf(fm, sizeof(fm), "%s逃走了!", g_en_label);
            set_msg(fm, 0xF8A030);
            return;
        }
        if(g_en_trait == TR_REGEN && g_en_hp > 0 && g_en_hp < g_en_max) {
            g_en_hp += g_en_max * 5 / 100;
            if(g_en_hp > g_en_max) g_en_hp = g_en_max;
        }
        int poison = g_en_max * sk_sum(E_POISON) / 100;
        if(poison > 0) g_en_hp -= poison;
        if(g_en_hp > 0) {
            int atk = run_atk();
            int dmg = atk;
            bool crit = lv_rand(0, 99) < (S.cls == CL_WAR ? 5 : (S.cls == CL_ROG ? 15 : 5)) + sk_sum(E_CRIT) + gear_affix_sum(AF_CRIT);
            if(crit) dmg *= 2;
            if(lv_rand(0, 99) < sk_sum(E_FIREBALL) * 1 /* 原 *4：火球 5 級就 120% 封頂，烈焰白點 */) dmg = dmg * 3 / 2;
            if(g_en_hp * 100 < g_en_max * 30) dmg = dmg * (100 + sk_sum(E_EXEC)) / 100;
            if(g_boss && g_bless == BL_BOSS) dmg = dmg * 160 / 100;
            dmg = player_hit_dmg(dmg);
            if(g_en_trait == TR_ARMOR) { dmg -= 2; if(dmg < 1) dmg = 1; }
            g_en_hp -= dmg;
            g_en_flash = 1;
            if(g_en_trait == TR_SPIKE && g_en_hp > 0) {
                g_hp -= 1;
                add_float("荊棘-1", 16, 30, 0xE04848);
                if(g_hp <= 0) { g_hp = 0; die(); return; }
                potion_check();
            }
            char b[32]; lv_snprintf(b, sizeof(b), crit ? "爆擊-%d" : "-%d", dmg);
            add_float(b, 82, 22, crit ? 0xF8A030 : 0xFFFFFF);
            if(lv_rand(0, 99) < sk_sum(E_DOUBLE) && g_en_hp > 0) {
                g_en_hp -= player_hit_dmg(atk);
                add_float("連擊!", 82, 30, 0x98B8FF);
            }
        }
        if(g_en_hp <= 0) { kill_enemy(); return; }
        bool hit = hurt_player(g_en_atk, g_en_elem, "敵人攻擊!");
        if(g_state == ST_RAID && g_fighting && g_en_hp > 0) {
            if(hit && g_en_trait == TR_VAMP) { g_en_hp += g_en_atk / 2; if(g_en_hp > g_en_max) g_en_hp = g_en_max; }
            if(hit && g_en_trait == TR_POISON && g_poison <= 0 && g_antidote <= 0 && lv_rand(0, 99) < 30) { g_poison = 3; add_float("中毒!", 16, 30, 0x7BD747); potion_check(); }
            if(g_en_trait == TR_SWIFT && lv_rand(0, 99) < 30) hurt_player(g_en_atk, g_en_elem, "敵人攻擊!");
        }
        return;
    }
    if(g_extracting) {
        int enc = 35 - sk_sum(E_SMOKE); if(enc < 5) enc = 5;
        if(lv_rand(0, 99) < enc) { spawn_enemy(0); return; }
        if(--g_extract_left <= 0) { extract_done(); return; }
        return;
    }
    int mx = stat_hp();
    if(g_hp > 0 && g_hp < mx) {
        g_regen += mx * (g_bless == BL_REGEN ? 2 : 1);   /* 累積不足 1 點的部分 */
        g_hp += g_regen / REGEN_STEPS;
        g_regen %= REGEN_STEPS;
        if(g_hp > mx) g_hp = mx;
    }
    if(g_antidote > 0) g_antidote--;
    g_steps++;
    if(g_steps % STEPS_PER_EVENT == 0) do_event();
}
static void start_raid(void)
{
    g_hp = stat_hp();
    g_depth = 1; g_steps = 0; g_events = 0;
    g_bag_n = 0; g_run_value = 0;
    g_ev = EV_NONE; g_fighting = false; g_boss = false;
    g_extracting = false; g_extract_left = 0; g_revive_used = false;
    g_gain_exp = 0;
    g_poison = 0;
    memset(g_run_res, 0, sizeof(g_run_res));
    g_rage_left = 0; g_antidote = 0;
    g_altar_atk = 0; g_streak = 0;
    g_en_flash = g_hurt_flash = g_tap_cd = 0;
    g_state = ST_RAID;
    set_msg("進入地城...", 0xFFFFFF);
}
static void to_camp(void)
{
    g_bless = BL_NONE;
    memset(g_run_res, 0, sizeof(g_run_res));   /* 本趟藥水效果回營地就結束，裝備畫面才不會多算 */
    g_rage_left = 0; g_antidote = 0;
    g_hp = stat_hp();
    g_state = ST_CAMP;
    if(g_depth >= 3) shop_roll();   /* 撤離或死亡回營地自動刷新；走不到第 3 層不刷新，免得出發就撤刷貨 */
    save_game();   /* 貨架要存，否則重開會回到舊貨架（離線快轉中不寫檔） */
    set_msg("點擊出發進入地城!", 0xFFFFFF);
}

/* ---------------- 繪圖：共用 ---------------- */
static void draw_top(void)
{
    pix_fill(0, 0, 120, 11, 0x1A1E2E);
    char b[40];
    if(g_state == ST_CAMP) pix_textz(2, 1, "營地", 0xFFFFFF);
    else if(g_state == ST_RAID || g_state == ST_RESULT) {
        lv_snprintf(b, sizeof(b), "深度 %d", g_depth);
        pix_textz(2, 1, b, 0xFFFFFF);
    }
    pix_sprite(48, 1, IC_HEART, 8);
    int mx = stat_hp();
    pix_rect(58, 2, 85, 8, 0xFFFFFF);
    pix_fill(59, 3, 26 * g_hp / (mx ? mx : 1), 5, 0xE04848);
    pix_sprite(90, 1, IC_COIN, 8);
    /* 金幣欄只放得下 5 個字 */
    if(S.gold >= 10000000) lv_snprintf(b, sizeof(b), "%dM", S.gold / 1000000);
    else if(S.gold >= 100000) lv_snprintf(b, sizeof(b), "%dK", S.gold / 1000);
    else lv_snprintf(b, sizeof(b), "%d", S.gold);
    pix_text(99, 3, b, 1, 0xF8D030);
}
static void draw_shape_icon(int x, int y, const char * const * rows, uint32_t rgb)
{
    for(int r = 0; r < 8; r++)
        for(int c = 0; rows[r][c]; c++)
            if(rows[r][c] == '#') pix_px(x + c, y + r, rgb);
}
/* 裝備外觀屬性：武器看攻擊屬性，防具飾品看抗性屬性 */
static int gear_look_elem(const gear_base_t * b) { return b->slot == SL_WEAPON ? b->elem : b->res_elem; }
static void draw_gear_icon(int x, int y, const gear_t * g)
{
    const gear_base_t * b = &GEAR_BASE[g->base];
    gear_icon_draw(x, y, hero_gear_icon_for(g->base), gear_look_elem(b), g->rarity);
}
/* 把目前職業與身上裝備打包給紙娃娃 */
static hero_look_t my_look(void)
{
    hero_look_t L = { 0 };
    L.cls = (uint8_t)S.cls; L.tier = (uint8_t)S.tier; L.branch = (uint8_t)(S.tier ? S.branch : 0);
    uint8_t * icon[SL_KINDS] = { &L.w_icon, &L.h_icon, &L.a_icon, &L.c_icon };
    uint8_t * elem[SL_KINDS] = { &L.w_elem, &L.h_elem, &L.a_elem, &L.c_elem };
    uint8_t * rar[SL_KINDS] = { &L.w_rar, &L.h_rar, &L.a_rar, &L.c_rar };
    for(int i = 0; i < SL_KINDS; i++) {
        const gear_t * g = &S.equip[i];
        *icon[i] = ICON_NONE;
        if(!gear_valid(g)) continue;
        *icon[i] = hero_gear_icon_for(g->base);
        *elem[i] = (uint8_t)gear_look_elem(&GEAR_BASE[g->base]);
        *rar[i] = g->rarity;
    }
    if(gear_valid(&S.equip[SL_WEAPON])) L.w_plus = S.equip[SL_WEAPON].plus;
    return L;
}
static void draw_my_hero(int x, int y, bool attacking)
{
    hero_look_t L = my_look();
    hero_draw_look(x, y, (g_tick / 3) % 2, attacking, &L);
}
static void draw_potion_icon(int x, int y, int pt)
{
    uint32_t liq = pt == PT_HEAL_S ? 0xF08080 : pt == PT_HEAL_M ? 0xE04848 : pt == PT_HEAL_L ? 0xB02020
                 : pt == PT_RAGE ? 0xF8A030 : pt == PT_ANTIDOTE ? 0x58C858
                 : (pt >= PT_RES_FIRE && pt <= PT_RES_DARK) ? EL_COLOR[EL_FIRE + (pt - PT_RES_FIRE)]
                 : pt == PT_RES_PHYS ? 0xC8D0E0 : 0xE04848;
    for(int r = 0; r < 8; r++)
        for(int c = 0; IC_POTION[r][c]; c++) {
            char ch = IC_POTION[r][c];
            if(ch == 'r') pix_px(x + c, y + r, liq);
            else if(ch != '.') { uint32_t col = pix_pal(ch); if(col != PIX_NONE) pix_px(x + c, y + r, col); }
        }
}
static int bag_rarity(const bag_t * e) { return e->is_gear ? e->gr.rarity : e->it.rarity; }
static void draw_bag_icon(int x, int y, const bag_t * e)
{
    if(e->is_gear) { if(gear_valid(&e->gr)) draw_gear_icon(x, y, &e->gr); }
    else if(e->it.kind == IT_POTION) draw_potion_icon(x, y, e->potion);
    else pix_sprite(x, y, KIND_ICON[e->it.kind], 8);
}
static void draw_bag(void)
{
    pix_fill(0, 81, 120, 23, 0x232838);
    int cap = bag_cap();
    bool camp = g_state == ST_CAMP;
    const bag_t * items = camp ? g_last : g_bag;
    int n = camp ? g_last_n : g_bag_n;
    for(int i = 0; i < BAG_MAX; i++) {
        int cx = 5 + (i % 11) * 10, cy = 82 + (i / 11) * 11;
        if(i < cap) {
            uint32_t border = i < n ? RA_COLOR[bag_rarity(&items[i])] : 0x4A5064;
            pix_rect(cx, cy, cx + 9, cy + 9, border);
            if(i < n) draw_bag_icon(cx + 1, cy + 1, &items[i]);
        } else pix_rect(cx, cy, cx + 9, cy + 9, 0x2E3242);
    }
}
static void draw_button(int x, int w, const char * l1, const char * l2, uint32_t bg, bool enabled)
{
    if(!enabled) bg = 0x3A4050;
    pix_fill(x, 104, w, 13, bg);
    pix_rect(x, 104, x + w - 1, 116, 0x14161F);
    int w1 = pix_textz_w(l1);
    pix_textz(x + (w - w1) / 2, l2 && l2[0] ? 103 : 106, l1, 0xFFFFFF);   /* 只有一行就上下置中 */
    if(l2 && l2[0]) {
        int w2 = pix_text_w(l2, 1);
        pix_text(x + (w - w2) / 2, 111, l2, 1, 0xFFFFFF);
    }
}
static void draw_floats(void)
{
    for(int i = 0; i < 4; i++)
        if(g_floats[i].ttl > 0)
            pix_textz(g_floats[i].x, g_floats[i].y - (6 - g_floats[i].ttl), g_floats[i].txt, g_floats[i].color);
}

static uint32_t col_mul(uint32_t c, int pct)
{
    int r = (int)((c >> 16) & 255) * pct / 100;
    int g = (int)((c >> 8) & 255) * pct / 100;
    int b = (int)(c & 255) * pct / 100;
    if(r > 255) r = 255; if(g > 255) g = 255; if(b > 255) b = 255;
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}
static void sprite_var(int x, int y, const char * const * rows, uint32_t cA)
{
    uint32_t cB = col_mul(cA, 55);
    uint32_t cC = col_mul(cA, 150);
    for(int r = 0; r < 16; r++)
        for(int c = 0; rows[r][c]; c++) {
            char ch = rows[r][c];
            if(ch == '.') continue;
            pix_px(x + c, y + r, ch == 'A' ? cA : (ch == 'B' ? cB : (ch == 'C' ? cC : pix_pal(ch))));
        }
}
static void sprite_white(int x, int y, const char * const * rows, int n)
{
    for(int r = 0; r < n; r++)
        for(int c = 0; rows[r][c]; c++)
            if(rows[r][c] != '.') pix_px(x + c, y + r, 0xFFFFFF);
}

/* ---------------- 繪圖：地城 ---------------- */
static void draw_scene_raid(void)
{
    int zone = (g_depth - 1) / 10; if(zone > 4) zone = 4;
    uint32_t wall = ZONE_WALL[zone];
    pix_fill(0, 11, 120, 44, wall);
    for(int y = 11; y < 55; y += 8) {
        pix_hline(0, 119, y, 0x1E2030);
        int off = ((y / 8) % 2) * 10;
        for(int x = off; x < 120; x += 20) pix_vline(x, y, y + 7, 0x1E2030);
    }
    pix_fill(0, 55, 120, 16, 0x7A4E26);
    for(int x = 0; x < 120; x += 16) pix_vline(x, 55, 70, 0x5E3A1C);
    pix_hline(0, 119, 55, 0x5E3A1C);
    pix_sprite(8, 14, TORCH, 16);
    pix_sprite(104, 14, TORCH, 16);
    if(g_tick % 2) { pix_px(11, 14, 0xF8D030); pix_px(107, 15, 0xF8D030); }
    pix_ellipse(22, 66, 12, 2, 0x5E3A1C, 0x5E3A1C);
    pix_ellipse(88, 66, 12, 2, 0x5E3A1C, 0x5E3A1C);
    int bob = (g_tick / 3) % 2;
    draw_my_hero(14, 50 - bob, g_en_flash > 0);   /* 敵人閃白那幾格＝我方揮擊 */
    if(g_ev == EV_CHEST) pix_sprite(80, 52, CHEST, 16);
    else if(g_ev == EV_ENEMY) {
        const char * const * spr = TPLS[g_en_tpl];
        int ey = g_en_tpl == TP_BAT ? 34 + bob * 2 : 50 - bob;
        if(g_en_flash > 0) sprite_white(80, ey, spr, 16);
        else sprite_var(80, ey, spr, g_en_cA);
        if(g_boss_lv > 0) pix_sprite(84, ey - 6, IC_CROWN, 8);
        pix_rect(78, 44, 97, 48, 0xFFFFFF);
        pix_fill(79, 45, 18 * g_en_hp / g_en_max, 3, 0xE04848);
        pix_fill(100, 45, 4, 4, EL_COLOR[g_en_elem]);   /* 屬性色點 */
        if(g_boss_lv > 0) {
            int nw = pix_textz_w(g_en_label);
            pix_textz(89 - nw / 2, 26, g_en_label, g_boss_lv == 2 ? 0xE04848 : 0xF8A030);
        }
    }
    else if(g_ev == EV_TRAP) {
        for(int i = 0; i < 4; i++) {
            int x = 78 + i * 6;
            pix_px(x + 2, 60, 0xC8D0E0); pix_px(x + 1, 61, 0xC8D0E0); pix_px(x + 2, 61, 0xC8D0E0); pix_px(x + 3, 61, 0xC8D0E0);
            pix_fill(x, 62, 5, 2, 0x6870A0);
        }
    }
    else if(g_ev == EV_CHOICE) {
        char cb[8]; lv_snprintf(cb, sizeof(cb), "%d", (g_choice_left + 4) / 5);
        pix_text(57, 12, cb, 2, 0xF8A030);
        if(g_choice == 0) { pix_sprite(80, 50 - bob, MERCHANT, 16); pix_sprite(84, 42, IC_COIN, 8); }
        else if(g_choice == 1) pix_sprite(84, 44, IC_GEM, 8);
        else pix_sprite(80, 52, CHEST, 16);
    }
    if(g_extracting) {
        char b[24]; lv_snprintf(b, sizeof(b), "撤離中 %d", g_extract_left);
        pix_textz_center(13, b, 0xF8A030);
    }
    char zb[24]; lv_snprintf(zb, sizeof(zb), "%s", ZONE_NAME[zone]);
    pix_textz(18, 13, zb, 0x8E9AAF);   /* 左右各讓開一支火把 */
    if(g_bless) pix_textz(2, 23, BL_NAME[g_bless], 0xF8D030);
    if(g_streak >= 2) {
        char sb[16]; lv_snprintf(sb, sizeof(sb), "%d連殺", g_streak);
        int sw = pix_textz_w(sb);
        pix_textz(103 - sw, 13, sb, 0xF8A030);
    }
    draw_floats();
}

/* ---------------- 繪圖：營地 ---------------- */
static void draw_scene_camp(void)
{
    pix_fill(0, 11, 120, 44, 0x87B5D6);
    pix_fill(0, 40, 120, 15, 0xA8D890);
    pix_fill(0, 55, 120, 16, 0x6FA84E);
    pix_ellipse(24, 66, 13, 2, 0x59843E, 0x59843E);
    pix_ellipse(76, 67, 14, 2, 0x59843E, 0x59843E);
    draw_my_hero(16, 50, false);
    pix_sprite(68, 54, (g_tick % 2) ? FIRE1 : FIRE2, 16);
    pix_fill(88, 13, 31, 37, 0x1A1E2E);
    pix_rect(88, 13, 118, 49, 0xFFFFFF);
    char b[24];
    lv_snprintf(b, sizeof(b), "血%d", stat_hp()); pix_textz(90, 15, b, 0xFFFFFF);
    lv_snprintf(b, sizeof(b), "攻%d", stat_atk()); pix_textz(90, 24, b, 0xFFFFFF);
    lv_snprintf(b, sizeof(b), "包%d", bag_cap()); pix_textz(90, 33, b, 0xFFFFFF);
    lv_snprintf(b, sizeof(b), "深%d", S.best_depth); pix_textz(90, 41, b, 0xF8D030);
    /* 商店攤位（點了進商店） */
    pix_fill(86, 52, 33, 5, 0xB0483A);
    pix_fill(89, 52, 4, 5, 0xF4F6FF); pix_fill(98, 52, 4, 5, 0xF4F6FF); pix_fill(107, 52, 4, 5, 0xF4F6FF);
    pix_fill(88, 57, 29, 11, 0x8A6134);
    pix_rect(88, 57, 116, 67, 0x5A4028);
    pix_textz(94, 58, "商店", 0xF8D030);
}
static void draw_msg(void)
{
    pix_fill(0, 71, 120, 10, 0x14161F);
    if(g_state == ST_CAMP) {
        char b[64];
        lv_snprintf(b, sizeof(b), "%s 等級%d", job_name(), S.lv);
        pix_textz(2, 71, b, 0xFFFFFF);
        /* 用百分比，避免跟長職業名重疊 */
        int need = exp_need(S.lv);
        char e[24]; lv_snprintf(e, sizeof(e), "%d%%", need > 0 ? S.exp * 100 / need : 0);
        int w = pix_text_w(e, 1);
        pix_text(118 - w, 73, e, 1, 0x98B8FF);
    } else {
        pix_textz(2, 71, g_msg, g_msg_color);
    }
}
static bool job_eligible(void)
{
    return (S.tier == 0 && S.lv >= 10) || (S.tier == 1 && S.lv >= 30) || (S.tier == 2 && S.lv >= 60);
}
static void draw_buttons(void)
{
    pix_fill(0, 104, 120, 16, 0x1A1E2E);
    if(g_state == ST_CAMP) {
        draw_button(1, 22, "出發", "", 0x2E8B57, true);
        draw_button(25, 22, "裝備", "", 0x705828, true);
        draw_button(49, 22, "技能", "", 0x3048B0, true);
        draw_button(73, 22, "轉職", "", job_eligible() ? 0xE07B28 : 0x3048B0, true);
        draw_button(97, 22, "輪迴", "", 0x603890, true);
    } else if(g_state == ST_RAID) {
        if(g_ev == EV_CHOICE) {
            draw_button(1, 57, g_choice == 0 ? "買30G" : (g_choice == 1 ? "獻祭" : "賭一把"), "", 0xB07A28, true);
            draw_button(61, 57, g_choice == 2 ? "普通開" : "離開", "", 0x3048B0, true);
        }
        else if(g_fighting) draw_button(40, 40, "戰鬥", "", 0xB0483A, false);
        else if(g_extracting) draw_button(40, 40, "撤離中", "", 0xB07A28, false);
        else draw_button(40, 40, "撤離", "", 0xE07B28, true);
    }
}
static void draw_result(void)
{
    pix_fill(8, 14, 104, 56, 0x1A1E2E);
    pix_rect(8, 14, 111, 69, 0xFFFFFF);
    pix_rect(10, 16, 109, 67, 0x4A5064);
    char b[40];
    if(g_result_win) {
        pix_textz_center(20, "撤離成功!", 0x58C858);
        lv_snprintf(b, sizeof(b), "+%d 金幣", g_gain);
        pix_textz_center(31, b, 0xF8D030);
    } else {
        pix_textz_center(20, "你死了", 0xE04848);
        lv_snprintf(b, sizeof(b), "失去 %d 件物品", g_lost);
        pix_textz_center(31, b, 0xFFFFFF);
    }
    lv_snprintf(b, sizeof(b), "經驗 +%d", g_gain_exp);
    pix_textz_center(42, b, 0x98B8FF);
    if(g_result_win && g_autosell > 0) {
        lv_snprintf(b, sizeof(b), "倉庫滿 自動賣出 %d 件", g_autosell);
        pix_textz_center(52, b, 0xF8A030);
    }
    if((g_tick / 3) % 2 == 0) pix_textz_center(58, "點擊繼續", 0xFFFFFF);
}

/* ---------------- 繪圖：選職業 ---------------- */
static void draw_select(void)
{
    pix_fill(0, 0, 120, 120, 0x1A1E2E);
    pix_textz_center(6, "選擇職業", 0xF8D030);
    static const char * const desc[CL_KINDS] = { "血厚攻穩", "爆擊閃避", "高攻經驗" };
    for(int i = 0; i < CL_KINDS; i++) {
        int y = 24 + i * 30;
        pix_fill(8, y, 104, 26, 0x232838);
        pix_rect(8, y, 111, y + 25, 0xFFFFFF);
        pix_textz(14, y + 3, CL_NAME[i], 0xFFFFFF);
        char b[32];
        lv_snprintf(b, sizeof(b), "血%d 攻%d", CL_HP[i], CL_ATK[i]);
        pix_textz(14, y + 14, b, 0x98B8FF);
        pix_textz(74, y + 8, desc[i], 0xF8D030);
    }
}

/* ---------------- 繪圖：祝福三選一 ---------------- */
static void draw_bless(void)
{
    pix_fill(0, 0, 120, 120, 0x1A1E2E);
    pix_textz_center(6, "選擇祝福", 0xF8D030);
    pix_textz_center(16, "本趟限定", 0x8E9AAF);
    for(int i = 0; i < 3; i++) {
        int y = 28 + i * 30;
        pix_fill(8, y, 104, 26, 0x232838);
        pix_rect(8, y, 111, y + 25, 0xF8A030);
        pix_textz(14, y + 3, BL_NAME[g_bless_opts[i]], 0xFFFFFF);
        pix_textz(14, y + 14, BL_DESC[g_bless_opts[i]], 0x98B8FF);
    }
}

/* ---------------- 繪圖：技能 ---------------- */
static int g_skill_list[SKILL_N];
static int g_skill_cnt;
static void build_skill_list(void)
{
    g_skill_cnt = 0;
    for(int i = 0; i < SKILL_N; i++)
        if(SKILLS[i].cls == S.cls) g_skill_list[g_skill_cnt++] = i;
}
static void draw_pips5(int x, int y, int cur, int max)
{
    for(int i = 0; i < max; i++) {
        if(i < cur) pix_fill(x + i * 4, y, 3, 5, 0x58C858);
        else pix_rect(x + i * 4, y, x + i * 4 + 2, y + 4, 0x8E9AAF);
    }
}
static void draw_pips(int x, int y, int cur, int max)
{
    for(int i = 0; i < max; i++) {
        if(i < cur) pix_fill(x + i * 6, y, 5, 5, 0x58C858);
        else pix_rect(x + i * 6, y, x + i * 6 + 4, y + 4, 0x8E9AAF);
    }
}
static void draw_skill(void)
{
    pix_fill(0, 0, 120, 120, 0x1A1E2E);
    char b[32];
    lv_snprintf(b, sizeof(b), "技能點 %d", S.sp);
    pix_textz(2, 1, b, 0xF8D030);
    build_skill_list();
    int pages = 1 + (g_skill_cnt + 4) / 5;
    lv_snprintf(b, sizeof(b), "%d/%d", g_page + 1, pages);
    int w = pix_text_w(b, 1);
    pix_text(118 - w, 3, b, 1, 0xFFFFFF);
    if(g_page == 0) {
        static const char * const nm[3] = { "血量鍛鍊", "攻擊鍛鍊", "背包鍛鍊" };
        static const int gcap[3] = { 10, 10, 16 };   /* 血/攻上限 10 級；背包 6+16=22 格 */
        for(int r = 0; r < 3; r++) {
            int y = 14 + r * 13;
            pix_textz(4, y + 1, nm[r], 0xFFFFFF);
            if(S.gup[r] >= gcap[r]) {
                pix_textz(48, y + 1, "已滿", 0xF8D030);
            } else {
                /* 背包上限 16 格，點點會畫到 x=110 壓到價錢：改成文字「N/16」 */
                if(gcap[r] > 10) { lv_snprintf(b, sizeof(b), "%d/%d", S.gup[r], gcap[r]); pix_text(48, y + 3, b, 1, 0xF8D030); }
                else draw_pips5(48, y + 2, S.gup[r], gcap[r]);
                int cost = camp_cost(r, S.gup[r]);
                lv_snprintf(b, sizeof(b), "%dG", cost);
                int cw = pix_text_w(b, 1);
                pix_text(116 - cw, y + 3, b, 1, S.gold >= cost ? 0x58C858 : 0x6870A0);
            }
        }
        pix_textz(4, 56, "用金幣鍛鍊基礎數值", 0x8E9AAF);
    } else {
        int start = (g_page - 1) * 5;
        for(int r = 0; r < 5 && start + r < g_skill_cnt; r++) {
            int i = g_skill_list[start + r];
            int y = 14 + r * 13;
            bool un = skill_unlocked(i);
            pix_textz(4, y + 1, SKILLS[i].name, un ? 0xFFFFFF : 0x6870A0);
            if(!un) {
                pix_textz(52, y + 1, SKILLS[i].tier == 1 ? "鎖:一轉" : (SKILLS[i].tier == 2 ? "鎖:二轉" : "鎖:覺醒"), 0x6870A0);
            } else {
                draw_pips(52, y + 2, S.skills[i], SKILL_MAXRANK);
                if(S.skills[i] >= SKILL_MAXRANK) pix_textz(104, y + 1, "滿", 0xF8D030);
                else pix_textz(104, y + 1, "+", S.sp > 0 ? 0x58C858 : 0x6870A0);
            }
        }
    }
    draw_button(1, 28, "上頁", "", 0x3048B0, g_page > 0);
    draw_button(46, 28, "下頁", "", 0x3048B0, g_page < pages - 1);
    draw_button(91, 28, "返回", "", 0x3048B0, true);
}

/* ---------------- 繪圖：轉職 ---------------- */
static void draw_job(void)
{
    pix_fill(0, 0, 120, 120, 0x1A1E2E);
    pix_textz(2, 1, "轉職", 0xF8D030);
    char b[48];
    lv_snprintf(b, sizeof(b), "目前: %s", job_name());
    pix_textz(8, 16, b, 0xFFFFFF);
    lv_snprintf(b, sizeof(b), "等級 %d", S.lv);
    pix_textz(8, 28, b, 0x98B8FF);
    if(job_eligible()) {
        if(S.tier == 2) {
            pix_fill(8, 44, 104, 26, 0x232838);
            pix_rect(8, 44, 111, 69, 0xF8A030);
            pix_textz_center(50, "覺醒", 0xF8A030);
            pix_textz_center(60, "全能力大幅提升", 0xFFFFFF);
        } else {
            static const char * const fl[CL_KINDS][2] = {
                { "防禦與生存", "攻擊與吸血" }, { "爆擊與連擊", "掉寶與閃避" }, { "爆發法術", "經驗與資源" } };
            if(S.tier == 0) {
                for(int i = 0; i < 2; i++) {
                    int y = 44 + i * 30;
                    pix_fill(8, y, 104, 26, 0x232838);
                    pix_rect(8, y, 111, y + 25, 0xF8A030);
                    pix_textz(14, y + 3, JOB_T1[S.cls][i], 0xFFFFFF);
                    pix_textz(14, y + 14, fl[S.cls][i], 0x98B8FF);
                }
            } else {
                pix_fill(8, 44, 104, 26, 0x232838);
                pix_rect(8, 44, 111, 69, 0xF8A030);
                pix_textz(14, 47, JOB_T2[S.cls][S.branch], 0xFFFFFF);
                pix_textz(14, 58, fl[S.cls][S.branch], 0x98B8FF);
            }
        }
    } else {
        int need = S.tier == 0 ? 10 : (S.tier == 1 ? 30 : (S.tier == 2 ? 60 : 0));
        if(need) {
            lv_snprintf(b, sizeof(b), "等級 %d 解鎖", need);
            pix_textz(8, 48, b, 0x8E9AAF);
            pix_textz(8, 60, S.tier == 0 ? "一轉" : (S.tier == 1 ? "二轉" : "覺醒"), 0x8E9AAF);
        } else pix_textz(8, 48, "已達最終型態", 0xF8D030);
    }
    draw_button(91, 28, "返回", "", 0x3048B0, true);
}

/* ---------------- 繪圖：輪迴 ---------------- */
static void draw_prestige(void)
{
    pix_fill(0, 0, 120, 120, 0x1A1E2E);
    pix_textz(2, 1, "輪迴", 0xF8D030);
    char b[48];
    lv_snprintf(b, sizeof(b), "星塵 %d", S.prestige_pts);
    pix_textz(70, 1, b, 0xFF9FF3);
    int gain = prestige_gain();
    if(S.lv >= 40) {
        lv_snprintf(b, sizeof(b), "輪迴可得 %d 星塵", gain);
        pix_textz(4, 14, b, 0xFFFFFF);
    } else pix_textz(4, 14, "等級 40 解鎖輪迴", 0x8E9AAF);
    for(int r = 0; r < P_KINDS; r++) {
        int y = 28 + r * 13;
        pix_textz(4, y + 1, PERM_NAME[r], 0xFFFFFF);
        draw_pips(38, y + 2, S.perm[r] > 10 ? 10 : S.perm[r], 10);
        if(S.perm[r] >= PERM_MAX) pix_textz(104, y + 1, "滿", 0xF8D030);
        else {
            lv_snprintf(b, sizeof(b), "%d星", S.perm[r] + 1);
            int cw = pix_textz_w(b);
            pix_textz(116 - cw, y + 1, b, S.prestige_pts >= S.perm[r] + 1 ? 0x58C858 : 0x6870A0);
        }
    }
    if(S.lv >= 40) draw_button(1, 57, g_prestige_arm ? "確認輪迴?" : "輪迴", "", 0xB0483A, true);
    draw_button(61, 57, "返回", "", 0x3048B0, true);
}


/* ---------------- 裝備 ---------------- */
/* 一鍵最佳分數 = 攻擊×3 + 血量 + 物抗×4 + 其餘抗性×1 + 最深紀錄所在區主屬性抗性額外×1（共×2）+ 詞綴估值
 * 詞綴估值：爆擊/閃避 每% ×3、吸血 每% ×4、荊棘 每點 ×2、金幣/經驗 每% ×0.5；抗性/攻/血詞綴已含在上面 */
static int gear_score(const gear_t * g)
{
    if(!gear_valid(g)) return -1;
    int zone = S.best_depth <= 0 ? 0 : (S.best_depth - 1) / 10; if(zone > 4) zone = 4;
    int sc = gear_piece_atk(g) * 3 + gear_piece_hp(g);
    for(int el = 0; el < EL_KINDS; el++) {
        int r = gear_piece_resist(g, el);
        sc += r * (el == EL_PHYS ? 4 : 1);
        if(el == ZONE_EL[zone][0] || el == ZONE_EL[zone][1]) sc += r;
    }
    for(int a = 0; a < 3; a++) {
        int t = g->affix_type[a], v = affix_eff(g, a);
        if(t == AF_CRIT || t == AF_DODGE) sc += v * 3;
        else if(t == AF_LEECH) sc += v * 4;
        else if(t == AF_THORN) sc += v * 2;
        else if(t == AF_GOLD || t == AF_EXP) sc += v / 2;
    }
    return sc;
}
static void build_eq_list(void)
{
    g_eq_cnt = 0;
    for(int i = 0; i < WH_MAX; i++) {
        if(S.wh[i].type == WH_EMPTY) continue;
        if(g_eq_slot >= 0 && !(S.wh[i].type == WH_GEAR && gear_valid(&S.wh[i].gr) && GEAR_BASE[S.wh[i].gr.base].slot == g_eq_slot)) continue;
        g_eq_list[g_eq_cnt++] = i;
    }
}
static void equip_best(void)
{
    for(int slot = 0; slot < SL_KINDS; slot++) {
        int best_wh = -1, best_sc = gear_score(&S.equip[slot]);
        for(int i = 0; i < WH_MAX; i++) {
            if(S.wh[i].type != WH_GEAR || !gear_valid(&S.wh[i].gr)) continue;
            if(GEAR_BASE[S.wh[i].gr.base].slot != slot) continue;
            int sc = gear_score(&S.wh[i].gr);
            if(sc > best_sc) { best_sc = sc; best_wh = i; }
        }
        if(best_wh >= 0) {
            gear_t old = S.equip[slot];
            S.equip[slot] = S.wh[best_wh].gr;
            if(gear_valid(&old)) S.wh[best_wh].gr = old;
            else S.wh[best_wh].type = WH_EMPTY;
        }
    }
    g_hp = stat_hp();   /* 換裝後補滿，避免血條超出 */
    save_game();
}
static void draw_tri_up(int x, int y, uint32_t rgb)
{
    pix_px(x + 2, y, rgb);
    pix_fill(x + 1, y + 1, 3, 1, rgb);
    pix_fill(x, y + 2, 5, 1, rgb);
}
/* 強化執行（倉庫與身上共用）：第一次按只進確認狀態，第二次才扣錢擲骰 */
static void eq_enhance(gear_t * g)
{
    if(g->plus >= 10) { lv_snprintf(g_eq_note, sizeof(g_eq_note), "已達 +10"); return; }
    if(!gear_can_enhance(g)) { lv_snprintf(g_eq_note, sizeof(g_eq_note), "不可強化"); return; }   /* 字型沒有「無」字 */
    if(!g_eq_arm) { g_eq_arm = true; return; }
    g_eq_arm = false;
    int cost = enhance_cost(g);
    if(S.gold < cost) { lv_snprintf(g_eq_note, sizeof(g_eq_note), "金幣不足"); return; }
    S.gold -= cost;
    if(lv_rand(0, 99) < enhance_rate(g->plus + 1)) {
        g->plus++;
        g_hp = stat_hp();   /* 強化身上裝備後血量上限變了 */
        lv_snprintf(g_eq_note, sizeof(g_eq_note), "強化成功 +%d!", g->plus);
    } else lv_snprintf(g_eq_note, sizeof(g_eq_note), "強化失敗 只扣金幣");
    save_game();
}
static void draw_equip_detail(void)
{
    bool from_eq = g_eq_eq >= 0;
    wh_t * w = from_eq ? NULL : &S.wh[g_eq_detail];
    pix_fill(0, 0, 120, 120, 0x1A1E2E);
    char b[64];
    if(!from_eq && w->type == WH_POTION) {
        draw_potion_icon(2, 2, w->potion);
        pix_textz(14, 2, PT_NAME[w->potion], 0xFFFFFF);
        pix_textz(4, 16, "藥水", 0x8E9AAF);
        pix_textz(4, 27, PT_DESC[w->potion], 0xFFFFFF);
        lv_snprintf(b, sizeof(b), "賣價 %d 金幣", PT_PRICE[w->potion]);
        pix_textz(4, 42, b, 0xF8D030);
        draw_button(41, 38, "賣出", "", 0xB07A28, true);
        draw_button(81, 38, "返回", "", 0x3048B0, true);
        return;
    }
    const gear_t * g = from_eq ? &S.equip[g_eq_eq] : &w->gr;
    const gear_base_t * gb = &GEAR_BASE[g->base];
    draw_gear_icon(2, 2, g);
    gear_name(g, b, sizeof(b));
    pix_textz(14, 2, b, RA_COLOR[g->rarity]);
    /* 版面（審查修正）：第 1 排 部位－稀有度＋武器屬性分開放，資訊區每排 10 高，最多到 y=79，不壓到 y=82 的比較列 */
    lv_snprintf(b, sizeof(b), "%s %s", SLOT_NAME[gb->slot], RA_NAME[g->rarity]);
    pix_textz(4, 14, b, 0xFFFFFF);
    if(gb->slot == SL_WEAPON) { lv_snprintf(b, sizeof(b), "屬%s", EL_NAME[gb->elem]); pix_textz(88, 14, b, EL_COLOR[gb->elem]); }
    int pa = gear_piece_atk(g), ph = gear_piece_hp(g);
    lv_snprintf(b, sizeof(b), "深%d 攻%d 血%d 物抗%d", gb->req_depth, pa, ph, gear_piece_resist(g, EL_PHYS));
    pix_textz(4, 25, b, 0x98B8FF);
    int y = 36;
    /* 基礎抗性與詞綴每排兩項（每項寬約 56），最多 4 項 → 2 排 */
    char cells[4][24]; uint32_t ccol[4]; int nc = 0;
    if(gb->res_elem != EL_PHYS && gb->res_val > 0) {
        lv_snprintf(cells[nc], sizeof(cells[0]), "%s抗%d", EL_NAME[gb->res_elem], gear_piece_resist(g, gb->res_elem));   /* 含詞綴總值 */
        ccol[nc++] = EL_COLOR[gb->res_elem];
    }
    for(int a = 0; a < 3 && nc < 4; a++) {
        int t = g->affix_type[a];
        if(t == AF_NONE) continue;
        bool pct = (t >= AF_RES_FIRE && t <= AF_RES_DARK) || t == AF_RES_PHYS || t == AF_CRIT || t == AF_DODGE
                   || t == AF_GOLD || t == AF_EXP || t == AF_LEECH;
        lv_snprintf(cells[nc], sizeof(cells[0]), pct ? "%s+%d%%" : "%s+%d", AF_NAME[t], affix_eff(g, a));
        ccol[nc++] = 0xF8D030;
    }
    for(int i = 0; i < nc; i++) pix_textz(4 + (i % 2) * 58, y + (i / 2) * 12, cells[i], ccol[i]);
    if(from_eq) pix_textz(56, 14, "身上", 0xF8D030);   /* 放第 1 排，第 2 排數值會寬到 x>88 */
    /* 與身上同部位比較（身上那件本身不比） */
    const gear_t * cur = &S.equip[gb->slot];
    int da = pa - gear_piece_atk(cur), dh = ph - gear_piece_hp(cur);
    int dp = gear_piece_resist(g, EL_PHYS) - gear_piece_resist(cur, EL_PHYS);
    int rs = 0, rsc = 0;
    for(int el = 0; el < EL_KINDS; el++) { rs += gear_piece_resist(g, el); rsc += gear_piece_resist(cur, el); }
    int dr = rs - rsc;
    /* 比較列：中文標籤要用 pix_textz（pix_text 只畫 ASCII）；兩欄各寬 46 */
    if(!from_eq) pix_textz(4, 62, "比較身上", 0x8E9AAF);
    lv_snprintf(b, sizeof(b), "賣%dG", gear_sell(g));
    pix_textz(116 - pix_textz_w(b), 62, b, 0xF8D030);
    if(!from_eq) {
        lv_snprintf(b, sizeof(b), "攻%+d", da); pix_textz(4, 72, b, da > 0 ? 0x58C858 : (da < 0 ? 0xE04848 : 0x8E9AAF));
        lv_snprintf(b, sizeof(b), "血%+d", dh); pix_textz(62, 72, b, dh > 0 ? 0x58C858 : (dh < 0 ? 0xE04848 : 0x8E9AAF));
        lv_snprintf(b, sizeof(b), "防%+d", dp); pix_textz(4, 83, b, dp > 0 ? 0x58C858 : (dp < 0 ? 0xE04848 : 0x8E9AAF));
        lv_snprintf(b, sizeof(b), "抗%+d", dr); pix_textz(62, 83, b, dr > 0 ? 0x58C858 : (dr < 0 ? 0xE04848 : 0x8E9AAF));
    }
    /* 提示列：待確認時顯示強化資訊，平常顯示上次結果 */
    if(g_eq_arm && g->plus < 10) {
        lv_snprintf(b, sizeof(b), "+%d→+%d %dG 成功率%d%%", g->plus, g->plus + 1, enhance_cost(g), enhance_rate(g->plus + 1));
        pix_textz(4, 94, b, 0xF8A030);
    } else if(g_eq_note[0]) pix_textz(4, 94, g_eq_note, 0xF8D030);   /* y=94 不被 y=104 的按鈕蓋到 */
    if(from_eq) {
        draw_button(1, 38, g_eq_arm ? "確認" : "強化", "", 0xB0483A, g->plus < 10 && gear_can_enhance(g));
        draw_button(41, 38, "脫下", "", 0x705828, true);
        draw_button(81, 38, "返回", "", 0x3048B0, true);
    } else {
        draw_button(1, 29, "穿上", "", 0x2E8B57, true);
        draw_button(31, 29, g_eq_arm ? "確認" : "強化", "", 0xB0483A, g->plus < 10 && gear_can_enhance(g));
        draw_button(61, 29, "賣出", "", 0xB07A28, true);
        draw_button(91, 28, "返回", "", 0x3048B0, true);
    }
}
static void draw_equip(void)
{
    if(g_eq_eq >= 0 && gear_valid(&S.equip[g_eq_eq])) { draw_equip_detail(); return; }
    g_eq_eq = -1;
    if(g_eq_detail >= 0 && S.wh[g_eq_detail].type != WH_EMPTY) { draw_equip_detail(); return; }
    g_eq_detail = -1;
    pix_fill(0, 0, 120, 120, 0x1A1E2E);
    pix_textz(2, 1, "裝備", 0xF8D030);
    char b[48];
    lv_snprintf(b, sizeof(b), "%dG", S.gold);
    int gw = pix_textz_w(b);
    pix_textz(118 - gw, 1, b, 0xF8D030);
    for(int i = 0; i < SL_KINDS; i++) {
        /* 4 格各寬 20（x 2..85），右邊 x 87..118 放 2 倍角色預覽 */
        int x = 2 + i * 21;
        pix_fill(x, 12, 20, 23, 0x232838);
        uint32_t bd = gear_valid(&S.equip[i]) ? RA_COLOR[S.equip[i].rarity] : 0x4A5064;
        pix_rect(x, 12, x + 19, 34, bd);
        if(g_eq_slot == i) pix_rect(x - 1, 11, x + 20, 35, 0xFFFFFF);
        if(gear_valid(&S.equip[i])) draw_gear_icon(x + 6, 15, &S.equip[i]);
        else pix_textz(x + 5, 15, "空", 0x6870A0);
        pix_textz(x + (20 - pix_textz_w(SLOT_NAME[i])) / 2, 25, SLOT_NAME[i], 0x8E9AAF);
    }
    hero_look_t look = my_look();
    hero_draw_look_big(87, 12, &look);
    lv_snprintf(b, sizeof(b), "攻%d 血%d", stat_atk(), stat_hp());   /* 物抗看下一排第一個色點 */
    pix_textz(2, 38, b, 0xFFFFFF);
    for(int el = 0; el < EL_KINDS; el++) {
        int x = 2 + el * 20;
        pix_fill(x, 49, 5, 5, EL_COLOR[el]);
        lv_snprintf(b, sizeof(b), "%d", player_resist(el));
        pix_text(x + 6, 49, b, 1, 0xFFFFFF);
    }
    build_eq_list();
    int pages = (g_eq_cnt + 3) / 4; if(pages < 1) pages = 1;
    if(g_eq_page >= pages) g_eq_page = pages - 1;
    for(int r = 0; r < 4; r++) {
        int idx = g_eq_page * 4 + r;
        if(idx >= g_eq_cnt) break;
        wh_t * w = &S.wh[g_eq_list[idx]];
        int y = 56 + r * 11;
        if(w->type == WH_GEAR && gear_valid(&w->gr)) {
            const gear_base_t * gb = &GEAR_BASE[w->gr.base];
            draw_gear_icon(2, y + 1, &w->gr);
            char nb[32]; gear_name(&w->gr, nb, sizeof(nb));
            pix_textz(12, y + 1, nb, RA_COLOR[w->gr.rarity]);
            char sb[24];
            if(gb->slot == SL_WEAPON) lv_snprintf(sb, sizeof(sb), "攻%d", gear_piece_atk(&w->gr));
            else if(gb->slot == SL_ACC) lv_snprintf(sb, sizeof(sb), "抗%d", gear_piece_resist(&w->gr, gb->res_elem));
            else lv_snprintf(sb, sizeof(sb), "血%d", gear_piece_hp(&w->gr));
            pix_textz(106 - pix_textz_w(sb), y + 1, sb, 0x98B8FF);
            if(gear_score(&w->gr) > gear_score(&S.equip[gb->slot])) draw_tri_up(110, y + 3, 0x58C858);
        } else if(w->type == WH_POTION) {
            draw_potion_icon(2, y + 1, w->potion);
            pix_textz(12, y + 1, PT_NAME[w->potion], 0xFFFFFF);
            char sb[24]; lv_snprintf(sb, sizeof(sb), "值%d", PT_PRICE[w->potion]);
            pix_textz(74, y + 1, sb, 0x98B8FF);
        }
    }
    if(g_eq_cnt == 0) pix_textz(12, 62, "倉庫是空的", 0x6870A0);
    draw_button(0, 40, "最佳", "", 0x705828, true);   /* 「一鍵最佳」寬 40，按鈕裝不下 */
    draw_button(42, 25, "上頁", "", 0x3048B0, g_eq_page > 0);
    draw_button(69, 25, "下頁", "", 0x3048B0, g_eq_page < pages - 1);
    draw_button(96, 23, "返回", "", 0x3048B0, true);
}

/* ---------------- 腰帶 ---------------- */
static int g_belt_list[WH_MAX], g_belt_cnt;
static void build_belt_list(void)
{
    g_belt_cnt = 0;
    for(int i = 0; i < WH_MAX; i++) if(S.wh[i].type == WH_POTION) g_belt_list[g_belt_cnt++] = i;
}
static void belt_return_all(void)
{
    for(int i = 0; i < BELT_MAX; i++) {
        if(S.belt[i] == PT_NONE) continue;
        if(warehouse_add_potion(S.belt[i])) S.belt[i] = PT_NONE;
    }
    save_game();
}
static void draw_belt(void)
{
    pix_fill(0, 0, 120, 120, 0x1A1E2E);
    pix_textz(2, 1, "腰帶藥水", 0xF8D030);
    pix_textz(44, 1, "點藥水裝腰帶", 0x8E9AAF);
    for(int i = 0; i < BELT_MAX; i++) {
        int y = 13 + i * 12;
        pix_fill(2, y, 116, 11, 0x232838);
        pix_rect(2, y, 117, y + 10, S.belt[i] ? 0xF8A030 : 0x4A5064);
        if(S.belt[i]) {
            draw_potion_icon(4, y + 1, S.belt[i]);
            pix_textz(16, y + 1, PT_NAME[S.belt[i]], 0xFFFFFF);
            pix_textz(62, y + 1, PT_DESC[S.belt[i]], 0x8E9AAF);
        } else pix_textz(16, y + 1, "空", 0x6870A0);
    }
    build_belt_list();
    int pages = (g_belt_cnt + 3) / 4; if(pages < 1) pages = 1;
    if(g_belt_page >= pages) g_belt_page = pages - 1;
    for(int r = 0; r < 4; r++) {
        int idx = g_belt_page * 4 + r;
        if(idx >= g_belt_cnt) break;
        wh_t * w = &S.wh[g_belt_list[idx]];
        int y = 52 + r * 11;
        draw_potion_icon(4, y + 1, w->potion);
        pix_textz(16, y + 1, PT_NAME[w->potion], 0xFFFFFF);
        pix_textz(62, y + 1, PT_DESC[w->potion], 0x8E9AAF);
    }
    if(g_belt_cnt == 0) pix_textz(16, 54, "倉庫沒有藥水", 0x6870A0);
    draw_button(0, 28, "出發", "", 0x2E8B57, true);
    draw_button(30, 22, "清空", "", 0x3048B0, true);
    draw_button(54, 20, "上頁", "", 0x3048B0, g_belt_page > 0);
    draw_button(76, 20, "下頁", "", 0x3048B0, g_belt_page < pages - 1);
    draw_button(98, 21, "返回", "", 0x3048B0, true);
}


/* ---------------- 商店畫面 ---------------- */
static void draw_shop(void)
{
    pix_fill(0, 0, 120, 120, 0x1A1E2E);
    pix_textz(2, 1, "商店", 0xF8D030);
    char b[48];
    lv_snprintf(b, sizeof(b), "%dG", S.gold);
    pix_textz(118 - pix_textz_w(b), 1, b, 0xF8D030);
    for(int i = 0; i < 4; i++) {
        shop_t * sh = &S.shop[i];
        int y = 13 + i * 21;
        pix_fill(2, y, 116, 19, 0x232838);
        pix_rect(2, y, 117, y + 18, 0x4A5064);
        if(sh->kind == SHOP_GEAR && gear_valid(&sh->gr)) {
            draw_gear_icon(5, y + 6, &sh->gr);
            char nb[32]; gear_name(&sh->gr, nb, sizeof(nb));
            pix_textz(16, y + 1, nb, RA_COLOR[sh->gr.rarity]);
            /* 挑最多兩項有數值的顯示（飾品沒有攻血，只顯示抗性），寬度到 x=86 為止 */
            int sx = 16, shown = 0, v;
            if((v = gear_piece_atk(&sh->gr)) > 0) { lv_snprintf(b, sizeof(b), "攻%d", v); pix_textz(sx, y + 9, b, 0x98B8FF); sx += pix_textz_w(b) + 4; shown++; }
            if((v = gear_piece_hp(&sh->gr)) > 0) { lv_snprintf(b, sizeof(b), "血%d", v); pix_textz(sx, y + 9, b, 0x98B8FF); sx += pix_textz_w(b) + 4; shown++; }
            for(int el = 0; el < EL_KINDS && shown < 2; el++) {
                if((v = gear_piece_resist(&sh->gr, el)) <= 0) continue;
                lv_snprintf(b, sizeof(b), "%s抗%d", el == EL_PHYS ? "物" : EL_NAME[el], v);
                if(sx + pix_textz_w(b) > 86) break;
                pix_textz(sx, y + 9, b, EL_COLOR[el]); sx += pix_textz_w(b) + 4; shown++;
            }
            lv_snprintf(b, sizeof(b), "%dG", shop_price(sh));
            pix_textz(112 - pix_textz_w(b), y + 1, b, 0xF8D030);
            pix_textz(98, y + 9, "購買", S.gold >= shop_price(sh) ? 0x58C858 : 0x6870A0);
        } else if(sh->kind == SHOP_POTION) {
            draw_potion_icon(5, y + 6, sh->potion);
            pix_textz(16, y + 1, PT_NAME[sh->potion], 0xFFFFFF);
            pix_textz(16, y + 9, PT_DESC[sh->potion], 0x98B8FF);
            lv_snprintf(b, sizeof(b), "%dG", shop_price(sh));
            pix_textz(112 - pix_textz_w(b), y + 1, b, 0xF8D030);
            pix_textz(98, y + 9, "購買", S.gold >= shop_price(sh) ? 0x58C858 : 0x6870A0);
        } else {
            pix_textz(16, y + 6, "已售出", 0x6870A0);
        }
    }
    if(g_shop_note[0]) pix_textz(4, 95, g_shop_note, 0xF8A030);
    lv_snprintf(b, sizeof(b), "%dG", shop_refresh_cost());
    draw_button(0, 58, "刷新", b, 0x3048B0, true);
    draw_button(62, 58, "返回", "", 0x3048B0, true);
}

/* ---------------- 主繪圖／計時 ---------------- */
static void draw_offline(void)
{
    pix_fill(0, 0, 120, 120, 0x1A1E2E);
    pix_textz_center(10, "離線進度", 0xF8D030);
    char b[48];
    lv_snprintf(b, sizeof(b), "離線 %d 分鐘", g_off_min);
    pix_textz_center(30, b, 0xFFFFFF);
    lv_snprintf(b, sizeof(b), "%d 趟探險", g_off_runs);
    pix_textz_center(44, b, 0xFFFFFF);
    lv_snprintf(b, sizeof(b), "最深 %d 層", g_off_depth);
    pix_textz_center(57, b, 0x58C858);
    lv_snprintf(b, sizeof(b), "金幣 %+d", g_off_gold);
    pix_textz_center(70, b, 0xF8D030);
    lv_snprintf(b, sizeof(b), "經驗 +%d", g_off_exp);
    pix_textz_center(83, b, 0x98B8FF);
    lv_snprintf(b, sizeof(b), "死亡 %d 次", g_off_deaths);
    pix_textz_center(96, b, 0xE04848);
    if((g_tick / 3) % 2 == 0) pix_textz_center(106, "點擊繼續", 0xFFFFFF);
}

static void draw_frame(void)
{
    pix_begin(&g_view);
    if(g_state == ST_SELECT) draw_select();
    else if(g_state == ST_SKILL) draw_skill();
    else if(g_state == ST_JOB) draw_job();
    else if(g_state == ST_PRESTIGE) draw_prestige();
    else if(g_state == ST_BLESS) draw_bless();
    else if(g_state == ST_EQUIP) draw_equip();
    else if(g_state == ST_BELT) draw_belt();
    else if(g_state == ST_SHOP) draw_shop();
    else if(g_state == ST_OFFLINE) draw_offline();
    else {
        draw_top();
        if(g_state == ST_CAMP) { draw_scene_camp(); draw_msg(); }
        else { draw_scene_raid(); pix_fill(0, 71, 120, 10, 0x14161F); pix_textz(2, 71, g_msg, g_msg_color); }
        draw_bag();
        draw_buttons();
        if(g_hurt_flash > 0 && g_state == ST_RAID) pix_rect(0, 11, 119, 103, 0xE04848);
        if(g_state == ST_RESULT) draw_result();
    }
    pix_present(g_canvas, &g_view);
}
static void auto_choice(void);
static void game_tick(lv_timer_t * tm)
{
    (void)tm;
    /* 邏輯照跑（切到別頁也繼續），只有繪圖看 g_active */
    g_tick++;
    for(int i = 0; i < 4; i++) if(g_floats[i].ttl > 0) g_floats[i].ttl--;
    if(g_en_flash > 0) g_en_flash--;
    if(g_hurt_flash > 0) g_hurt_flash--;
    if(g_tap_cd > 0) g_tap_cd--;
    if(g_state == ST_RAID && g_ev == EV_CHOICE && g_choice_left > 0 && --g_choice_left == 0) auto_choice();
    if(g_tick % (STEP_MS / 200) == 0) do_step();
#ifdef ESP_PLATFORM
    if(g_save_dirty && g_tick % SAVE_FLUSH_TICKS == 0) save_write();
#endif
    if(g_active) draw_frame();
}

/* ---------------- 輸入 ---------------- */
static void do_prestige(void)
{
    S.prestige_pts += prestige_gain();
    S.prestige_n++;
    S.lv = 1; S.exp = 0; S.sp = 0;
    memset(S.skills, 0, sizeof(S.skills));
    memset(S.gup, 0, sizeof(S.gup));
    S.tier = 0; S.branch = 0;
    S.gold = 100;
    S.has_class = 0;
    g_prestige_arm = false;
    g_state = ST_SELECT;
    save_game();
}
static void roll_bless(void)
{
    for(int i = 0; i < 3; i++) {
        int v;
        do { v = lv_rand(1, BL_KINDS - 1); } while((i > 0 && v == g_bless_opts[0]) || (i > 1 && v == g_bless_opts[1]));
        g_bless_opts[i] = v;
    }
    g_state = ST_BLESS;
}
static void choice_accept(void)
{
    if(g_choice == 0) {
        if(S.gold >= 30) {
            S.gold -= 30;
            bag_t e; memset(&e, 0, sizeof(e));
            int rar = item_make(g_depth + 3, &e.it);
            if(e.it.kind == IT_POTION) e.potion = (uint8_t)roll_potion_type();
            if(bag_insert(&e)) { char m[64]; lv_snprintf(m, sizeof(m), "買到 %s%s!", RA_NAME[rar], KIND_NAME[e.it.kind]); bag_gain_msg(m, RA_COLOR[rar]); }
            else { S.gold += 30; set_msg("背包滿了 沒買", 0xF8A030); }   /* 放不進去就退款 */
        } else set_msg("金幣不足!", 0xE04848);
    } else if(g_choice == 1) {
        if(g_hp > 6) { g_hp -= 5; g_altar_atk += 2; set_msg("獻祭成功 攻擊+2!", 0xF8A030); potion_check(); }
        else set_msg("血量不足!", 0xE04848);
    } else {
        if(lv_rand(0, 99) < 50) {
            bag_t e; memset(&e, 0, sizeof(e));
            int rar = item_make(g_depth, &e.it);
            e.it.value *= 2;
            if(e.it.kind == IT_POTION) e.potion = (uint8_t)roll_potion_type();
            if(bag_insert(&e)) { char m[64]; lv_snprintf(m, sizeof(m), "賭贏了 %s%s!", RA_NAME[rar], KIND_NAME[e.it.kind]); bag_gain_msg(m, RA_COLOR[rar]); }
            else set_msg("背包滿了!", 0xF8A030);
        } else {
            g_ev = EV_NONE;
            hurt_player(3 + g_depth / 2, EL_PHYS, "賭輸了!");
            save_game();
            return;
        }
    }
    g_ev = EV_NONE;
    save_game();
}
static void choice_decline(void)
{
    if(g_choice == 2) loot_gain(g_depth, true, false);
    else set_msg("你離開了", 0xFFFFFF);
    g_ev = EV_NONE;
}
/* 選擇事件自動決定（倒數到 / 離線快轉共用）：商人 金幣>=價格×2 才買；祭壇 血>=60% 才獻祭；賭博 有空位才賭 */
static void auto_choice(void)
{
    if(g_choice == 0) { if(S.gold >= 60) choice_accept(); else choice_decline(); }
    else if(g_choice == 1) { if(g_hp * 100 >= stat_hp() * 60) choice_accept(); else choice_decline(); }
    else { if(g_bag_n < bag_cap()) choice_accept(); else choice_decline(); }
}
static void game_tap(lv_event_t * e)
{
    (void)e;
    if(!g_active) return;
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    int x = p.x / PIX_SCALE, y = p.y / PIX_SCALE;
    if(g_state == ST_SELECT) {
        for(int i = 0; i < CL_KINDS; i++) {
            int ry = 24 + i * 30;
            if(y >= ry && y < ry + 26) { S.cls = i; S.has_class = 1; g_hp = stat_hp(); g_state = ST_CAMP; shop_roll(); save_game(); }   /* 第一批貨 */
        }
        draw_frame();
        return;
    }
    if(g_state == ST_BLESS) {
        for(int i = 0; i < 3; i++) {
            int ry = 28 + i * 30;
            if(y >= ry && y < ry + 26) { g_bless = g_bless_opts[i]; start_raid(); break; }
        }
        draw_frame();
        return;
    }
    if(g_state == ST_RESULT) { to_camp(); draw_frame(); return; }
    if(g_state == ST_OFFLINE) { g_state = g_off_raid ? ST_RAID : ST_CAMP; draw_frame(); return; }
    if(g_state == ST_EQUIP) {
        if(g_eq_eq >= 0 || g_eq_detail >= 0) {
            bool from_eq = g_eq_eq >= 0;
            wh_t * w = from_eq ? NULL : &S.wh[g_eq_detail];
            if(y >= 104) {
                if(from_eq) {
                    gear_t * g = &S.equip[g_eq_eq];
                    if(x < 40) eq_enhance(g);
                    else if(x < 80) {       /* 脫下：回倉庫，滿了就不脫 */
                        if(warehouse_add_gear(g)) {
                            memset(g, 0, sizeof(*g)); g->base = GEAR_EMPTY;
                            g_eq_eq = -1; g_eq_arm = false; g_eq_note[0] = 0;
                            g_hp = stat_hp();
                            save_game();
                        } else lv_snprintf(g_eq_note, sizeof(g_eq_note), "倉庫滿了");
                    }
                    else { g_eq_eq = -1; g_eq_arm = false; g_eq_note[0] = 0; }
                } else if(w->type == WH_GEAR) {
                    if(x < 30) {            /* 穿上：與身上那件互換 */
                        gear_t old = S.equip[GEAR_BASE[w->gr.base].slot];
                        S.equip[GEAR_BASE[w->gr.base].slot] = w->gr;
                        if(gear_valid(&old)) w->gr = old;
                        else w->type = WH_EMPTY;
                        g_eq_detail = -1; g_eq_arm = false; g_eq_note[0] = 0;
                        g_hp = stat_hp();   /* 換裝後血量上限變了，營地一律補滿，避免血條超出 */
                        save_game();
                    } else if(x < 60) eq_enhance(&w->gr);
                    else if(x < 90) {       /* 賣出 */
                        S.gold += gear_sell(&w->gr);
                        w->type = WH_EMPTY;
                        g_eq_detail = -1; g_eq_arm = false; g_eq_note[0] = 0;
                        save_game();
                    }
                    else { g_eq_detail = -1; g_eq_arm = false; g_eq_note[0] = 0; }
                } else {                    /* 藥水詳細 */
                    if(x >= 40 && x < 80) {
                        S.gold += PT_PRICE[w->potion];
                        w->type = WH_EMPTY;
                        g_eq_detail = -1;
                        save_game();
                    }
                    else if(x >= 80) g_eq_detail = -1;
                }
            }
            draw_frame();
            return;
        }
        if(y >= 12 && y < 36) {
            int slot = (x - 2) / 21;
            if(slot >= 0 && slot < SL_KINDS) {
                if(g_eq_slot == slot) { g_eq_slot = -1; g_eq_page = 0; }   /* 正在篩這格：再點一次取消 */
                else if(gear_valid(&S.equip[slot])) { g_eq_eq = slot; g_eq_arm = false; g_eq_note[0] = 0; }   /* 點身上裝備開詳細（強化/脫下） */
                else { g_eq_slot = slot; g_eq_page = 0; }                                               /* 空位切換篩選 */
            }
        } else if(y >= 56 && y < 100) {
            build_eq_list();
            int idx = g_eq_page * 4 + (y - 56) / 11;
            if(idx < g_eq_cnt) { g_eq_detail = g_eq_list[idx]; g_eq_arm = false; g_eq_note[0] = 0; }
        } else if(y >= 104) {
            build_eq_list();
            int pages = (g_eq_cnt + 3) / 4; if(pages < 1) pages = 1;
            if(x < 41) equip_best();
            else if(x < 68) { if(g_eq_page > 0) g_eq_page--; }
            else if(x < 95) { if(g_eq_page < pages - 1) g_eq_page++; }
            else g_state = ST_CAMP;
        }
        draw_frame();
        return;
    }
    if(g_state == ST_BELT) {
        if(y >= 13 && y < 49) {   /* 點腰帶列：把藥水放回倉庫 */
            int slot = (y - 13) / 12;
            if(slot >= 0 && slot < BELT_MAX && S.belt[slot] != PT_NONE && warehouse_add_potion(S.belt[slot])) {
                S.belt[slot] = PT_NONE;
                save_game();
            }
        } else if(y >= 52 && y < 96) {
            build_belt_list();
            int idx = g_belt_page * 4 + (y - 52) / 11;
            if(idx < g_belt_cnt) {
                int free = -1;
                for(int i = 0; i < BELT_MAX; i++) if(S.belt[i] == PT_NONE) { free = i; break; }
                if(free >= 0) {
                    S.belt[free] = S.wh[g_belt_list[idx]].potion;
                    S.wh[g_belt_list[idx]].type = WH_EMPTY;
                    save_game();
                }
            }
        } else if(y >= 104) {
            build_belt_list();
            int pages = (g_belt_cnt + 3) / 4; if(pages < 1) pages = 1;
            if(x < 29) roll_bless();
            else if(x < 53) belt_return_all();
            else if(x < 75) { if(g_belt_page > 0) g_belt_page--; }
            else if(x < 97) { if(g_belt_page < pages - 1) g_belt_page++; }
            else g_state = ST_CAMP;
        }
        draw_frame();
        return;
    }
    if(g_state == ST_SKILL) {
        if(y >= 104) {
            build_skill_list();
            int pages = 1 + (g_skill_cnt + 4) / 5;
            if(x < 30) { if(g_page > 0) g_page--; }
            else if(x >= 45 && x < 75) { if(g_page < pages - 1) g_page++; }
            else if(x >= 90) g_state = ST_CAMP;
            draw_frame();
            return;
        }
        int r = (y - 14) / 13;
        if(y >= 14 && r >= 0 && r < 5) {
            if(g_page == 0) {
                if(r < 3) {
                    int cost = camp_cost(r, S.gup[r]);
                    if(S.gold >= cost && S.gup[r] < (r == 2 ? 16 : 10)) {
                        S.gold -= cost; S.gup[r]++;
                        if(r == 0) g_hp = stat_hp();
                        save_game();
                    }
                }
            } else {
                build_skill_list();
                int idx = (g_page - 1) * 5 + r;
                if(idx < g_skill_cnt) {
                    int i = g_skill_list[idx];
                    if(skill_unlocked(i) && S.skills[i] < SKILL_MAXRANK && S.sp > 0) {
                        S.skills[i]++; S.sp--;
                        save_game();
                    }
                }
            }
        }
        draw_frame();
        return;
    }
    if(g_state == ST_JOB) {
        if(y >= 104 && x >= 90) { g_state = ST_CAMP; draw_frame(); return; }
        if(job_eligible()) {
            if(S.tier == 0) {
                for(int i = 0; i < 2; i++) {
                    int ry = 44 + i * 30;
                    if(y >= ry && y < ry + 26) { S.branch = i; S.tier = 1; g_hp = stat_hp(); save_game(); }
                }
            } else if(S.tier == 1) {
                if(y >= 44 && y < 70) { S.tier = 2; g_hp = stat_hp(); save_game(); }
            } else if(S.tier == 2) {
                if(y >= 44 && y < 70) { S.tier = 3; g_hp = stat_hp(); save_game(); }
            }
        }
        draw_frame();
        return;
    }
    if(g_state == ST_PRESTIGE) {
        if(y >= 104) {
            if(x < 59) {
                if(S.lv >= 40) {
                    if(g_prestige_arm) { do_prestige(); draw_frame(); return; }
                    g_prestige_arm = true;
                }
            } else { g_prestige_arm = false; g_state = ST_CAMP; }
            draw_frame();
            return;
        }
        g_prestige_arm = false;
        int r = (y - 28) / 13;
        if(y >= 28 && r >= 0 && r < P_KINDS) {
            int cost = S.perm[r] + 1;
            if(S.perm[r] < PERM_MAX && S.prestige_pts >= cost) {
                S.perm[r]++; S.prestige_pts -= cost;
                save_game();
            }
        }
        draw_frame();
        return;
    }
    if(g_state == ST_RAID && y < 104 && g_fighting && g_tap_cd <= 0) {
        g_tap_cd = 10;
        int dmg = run_atk() / 2 + 1;
        bool crit = lv_rand(0, 99) < 10 + gear_affix_sum(AF_CRIT);
        if(crit) dmg *= 2;
        if(g_boss && g_bless == BL_BOSS) dmg = dmg * 160 / 100;
        dmg = player_hit_dmg(dmg);
        g_en_hp -= dmg;
        g_en_flash = 1;
        char b[32]; lv_snprintf(b, sizeof(b), crit ? "追打爆擊-%d" : "追打-%d", dmg);
        add_float(b, crit ? 56 : 70, 30, 0xFFF0A0);   /* 「追打爆擊-999」寬約 62，x=56 才不出界 */
        if(g_en_hp <= 0) kill_enemy();
        draw_frame();
        return;
    }
    if(g_state == ST_CAMP && x >= 84 && y >= 50 && y < 70) { g_shop_note[0] = 0; g_state = ST_SHOP; draw_frame(); return; }
    if(g_state == ST_SHOP) {
        if(y >= 13 && y < 97) {
            int i = (y - 13) / 21;
            if(i >= 0 && i < 4 && x >= 84) {
                shop_t * sh = &S.shop[i];
                if(sh->kind != SHOP_EMPTY) {
                    int price = shop_price(sh);
                    if(S.gold < price) lv_snprintf(g_shop_note, sizeof(g_shop_note), "金幣不足");
                    else if(sh->kind == SHOP_GEAR && !warehouse_add_gear(&sh->gr)) lv_snprintf(g_shop_note, sizeof(g_shop_note), "倉庫滿了");
                    else if(sh->kind == SHOP_POTION && !warehouse_add_potion(sh->potion)) lv_snprintf(g_shop_note, sizeof(g_shop_note), "倉庫滿了");
                    else {
                        S.gold -= price;
                        sh->kind = SHOP_EMPTY;
                        lv_snprintf(g_shop_note, sizeof(g_shop_note), "買好了 已放進倉庫");
                        save_game();
                    }
                }
            }
        } else if(y >= 104) {
            if(x < 60) {
                int cost = shop_refresh_cost();
                if(S.gold >= cost) { S.gold -= cost; shop_roll(); g_shop_note[0] = 0; save_game(); }
                else lv_snprintf(g_shop_note, sizeof(g_shop_note), "金幣不足");
            } else g_state = ST_CAMP;
        }
        draw_frame();
        return;
    }
    if(y < 104) return;
    if(g_state == ST_CAMP) {
        if(x < 24) {   /* 出發：倉庫有藥水先選腰帶 */
            if(warehouse_potion_count() > 0) { g_belt_page = 0; g_state = ST_BELT; }
            else roll_bless();
        }
        else if(x < 48) { g_eq_slot = -1; g_eq_page = 0; g_eq_detail = -1; g_eq_eq = -1; g_state = ST_EQUIP; }
        else if(x < 72) { g_page = 0; g_state = ST_SKILL; }
        else if(x < 96) g_state = ST_JOB;
        else { g_prestige_arm = false; g_state = ST_PRESTIGE; }
    } else if(g_state == ST_RAID) {
        if(g_ev == EV_CHOICE) {
            if(x < 60) choice_accept(); else choice_decline();
        } else if(x >= 40 && x < 80 && !g_fighting && !g_extracting) {
            g_extracting = true; g_extract_left = g_bless == BL_RUN ? 2 : 4;
            set_msg("撤離中...", 0xF8A030);
        }
    }
    draw_frame();
}

void game_set_active(bool on) { g_active = on; }

/* 離線進度：用不畫圖的快轉補跑（最多 8 小時）。撤離規則：到最深紀錄 50%（最少 5 層）才撤，血<40% 保命撤。
 * 28800 步每步都是純邏輯，模擬器實測應在 1 秒內跑完。 */
static void offline_sim(int elapsed_s)
{
    /* 先夾到 8 小時再乘：離線超過約 24.8 天時 elapsed_s * 1000 會溢位成負數 */
    int capped_s = elapsed_s > 8 * 3600 ? 8 * 3600 : elapsed_s;
    int steps = capped_s * 1000 / STEP_MS;
    if(steps > 28800) steps = 28800;
    g_sim = true; g_sim_runs = 0; g_sim_deaths = 0; g_sim_exp = 0; g_off_depth = 0;
    int target = S.best_depth * 50 / 100; if(target < 5) target = 5;   /* 離線目標深度：最深紀錄的 50%（使用者指定，原 70），最少 5 層 */
    int gold0 = S.gold;
    int guard = steps + 20000;
    while(steps > 0 && guard-- > 0) {
        if(g_state == ST_CAMP) {
            g_bless = lv_rand(1, BL_KINDS - 1);
            start_raid();
            continue;
        }
        if(g_state == ST_RESULT) { to_camp(); continue; }
        if(g_state != ST_RAID) break;
        if(g_ev == EV_CHOICE) { auto_choice(); continue; }
        /* 撤離規則：到目標深度才撤；血 <40% 保命撤；背包滿不再撤（會自動換掉最便宜的） */
        if(!g_extracting && !g_fighting && (g_depth >= target || g_hp * 100 < stat_hp() * 40)) {
            g_extracting = true; g_extract_left = g_bless == BL_RUN ? 2 : 4;
        }
        do_step();
        if(g_depth > g_off_depth) g_off_depth = g_depth;
        steps--;
    }
    if(g_state == ST_RESULT) to_camp();
    g_off_raid = g_state == ST_RAID;   /* 時間到還在地城：不結算，回來接著打（一趟要幾十分鐘，滑走一下不能就斷掉） */
    g_sim = false;
    g_off_min = elapsed_s / 60;
    g_off_gold = S.gold - gold0;
    g_off_exp = g_sim_exp; g_off_runs = g_sim_runs; g_off_deaths = g_sim_deaths;
    g_state = ST_OFFLINE;
    save_game();
}

void game_init(lv_obj_t * tile)
{
    static bool loaded;
    if(!loaded) {
        if(!pix_view_init(&g_view, true)) return;
        save_load();
        g_hp = stat_hp();
        g_state = S.has_class ? ST_CAMP : ST_SELECT;
        loaded = true;
    } else if(g_state == ST_OFFLINE && g_off_raid) {
        g_state = ST_RAID;   /* 停在離線畫面就關掉：那趟探索還在 */
    } else if(S.has_class && g_state != ST_RAID && g_state != ST_RESULT) {
        g_state = ST_CAMP;   /* 板子上重開 App：探索中的接著玩，其他選單回營地 */
    }
    time_t now = time(NULL);
    if(S.has_class && clock_ok(now) && clock_ok((time_t)S.last_seen)) {
        long elapsed = (long)(now - (time_t)S.last_seen);
        if(elapsed >= 60) offline_sim((int)elapsed);
    }
    g_canvas = pix_canvas_create(tile, &g_view);
    lv_obj_add_event_cb(tile, game_tap, LV_EVENT_CLICKED, NULL);
    g_timer = lv_timer_create(game_tick, 200, NULL);
    draw_frame();
}

void game_close(void)
{
    if(!g_timer) return;
    lv_timer_delete(g_timer);
    g_timer = NULL;
    g_canvas = NULL;
    g_active = false;
    save_game();
    save_write();
}
