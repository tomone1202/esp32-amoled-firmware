/* 紙娃娃系統：角色外觀依職業、轉職、身上裝備變化。
 * 本檔不依賴 game.c 的內部狀態：呼叫端把外觀打包成 hero_look_t 傳入
 * （game.c 整合時用 S 與 S.equip 組出來，約 10 行）。
 * 繪圖只用 pix_px/pix_fill 疊像素，不用 transform。 */
#pragma once
#include <stdint.h>
#include <stdbool.h>

/* ---- icon 家族 id：寫進 gear_base_t.icon（每部位一段編號） ---- */
enum { IW_SWORD = 0, IW_AXE, IW_SPEAR, IW_DAGGER, IW_BOW, IW_STAFF, IW_WAND, IW_HAMMER };   /* 武器 0-7 */
enum { IH_CAP = 8, IH_HOOD, IH_FULLHELM, IH_HORN, IH_CROWN, IH_WIZARD };                      /* 頭盔 8-13 */
enum { IA_CLOTH = 14, IA_LEATHER, IA_CHAIN, IA_PLATE, IA_ROBE };                              /* 鎧甲 14-18 */
enum { IC_RING = 19, IC_AMULET, IC_CAPE, IC_HALO };                                           /* 飾品 19-22 */
#define ICON_KINDS 23
#define ICON_NONE 0xFF

/* elem 編號與 game.c 的 EL_* 相同：0 物 1 火 2 冰 3 雷 4 毒 5 暗 */

/* 角色外觀：cls 0 戰士 1 盜賊 2 法師；tier 0 未轉 1 一轉 2 二轉 3 覺醒；branch 0/1。
 * *_icon 是家族 id（ICON_NONE = 沒穿，用職業預設）；*_elem 是該裝備屬性；*_rar 是稀有度 0-6。 */
typedef struct {
    uint8_t cls, tier, branch;
    uint8_t w_icon, w_elem, w_rar, w_plus;   /* w_plus: 武器強化等級（>=7 加閃光） */
    uint8_t h_icon, h_elem, h_rar;
    uint8_t a_icon, a_elem, a_rar;
    uint8_t c_icon, c_elem, c_rar;
} hero_look_t;

/* 16x16 角色：frame 0/1 走路兩格；attacking = 攻擊姿勢（武器揮出）。
 * 繪製順序：披風 → 本體 → 鎧甲 → 頭盔 → 武器 → 飾品效果。 */
void hero_draw_look(int x, int y, int frame, bool attacking, const hero_look_t * look);
/* 裝備畫面放大預覽：同上但 2 倍（32x32），靜止姿勢。 */
void hero_draw_look_big(int x, int y, const hero_look_t * look);
/* 8x8 裝備圖示（依 icon 家族畫）：main 色 = elem 屬性色（武器/頭盔/鎧甲），
 * 飾品用金色系；rarity >= 3（史詩）加閃光像素。elem 傳 EL_* 編號。 */
void gear_icon_draw(int x, int y, int icon, int elem, int rarity);
/* 暫存對照表：GEAR_BASE 104 件（依現行順序）建議的 icon 指派。
 * game.c 整合時把值寫進 GEAR_BASE 的 icon 欄位後，本函式即可移除。 */
uint8_t hero_gear_icon_for(int base);
