"""遊戲文字的像素字型：掃 game.c / hero.c 字串用到的字，用俐方體 11 號（OFL 授權）點陣化成 13x13，產生 hud_font.h。

改了遊戲文字就重跑：python gen_hud.py（需要 Pillow；缺字會列出來並失敗）
字型：https://github.com/ACh-K/Cubic-11 ，放在 <根目錄>/fonts/cubic11/（根目錄預設 C:/esp，setup.ps1 會下載）
"""
import pathlib
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = pathlib.Path(__file__).resolve().parent
FONT = str(HERE.parents[3] / "fonts/cubic11/Cubic_11.ttf")   # <根目錄>/sim/lvgl-sim/main/src 往上四層
PX = 12     # 字型的原生大小，剛好貼齊像素格
SIZE = 13   # 裁切框：含英文下伸部
BASE = 9    # 基線在第幾列

chars = {chr(c) for c in range(0x20, 0x7F)}
for name in ("game.c", "hero.c"):
    for line in (HERE / name).read_text(encoding="utf-8").splitlines():
        for part in line.split('"')[1::2]:   # 只收字串裡的字，不收註解
            chars |= {c for c in part if ord(c) > 0x7F}

font = ImageFont.truetype(FONT, PX)


def draw(c):
    big = Image.new("1", (40, 40), 0)
    d = ImageDraw.Draw(big)
    d.fontmode = "1"   # 不要反鋸齒
    d.text((10, 10 + BASE), c, font=font, fill=1, anchor="ls")
    box = big.getbbox()
    left = min(10, box[0]) if box else 10   # j 會往左凸出，整個往右移
    if box and (box[1] < 10 or box[2] > left + SIZE or box[3] > 10 + SIZE):
        sys.exit(f"{c} 超出 {SIZE}x{SIZE}：{box}")
    im = big.crop((left, 10, left + SIZE, 10 + SIZE))
    return tuple(sum(1 << (SIZE - 1 - x) for x in range(SIZE) if im.getpixel((x, y))) for y in range(SIZE))


blank = draw("\ue123")
missing = [c for c in sorted(chars) if c != " " and draw(c) in (blank, (0,) * SIZE)]
if missing:
    sys.exit("字型沒有這些字，請換說法：" + "".join(missing))

table = []
for c in sorted(chars):
    label = "backslash" if c == "\\" else c
    bits = ", ".join(f"0x{r:03X}" for r in draw(c))
    table.append(f"    {{ 0x{ord(c):04X}, {round(font.getlength(c))}, {{ {bits} }} }}, /* {label} */")
nl = "\n"
(HERE / "hud_font.h").write_text(f"""/* 由 gen_hud.py 產生，不要手改。字型：俐方體 11 號（Cubic 11，OFL 授權）。依字碼排序。 */
#pragma once
#include <stdint.h>

#define HUD_SIZE {SIZE}
typedef struct {{ uint16_t cp; uint8_t adv; uint16_t rows[HUD_SIZE]; }} hud_glyph_t;
static const hud_glyph_t HUD_GLYPHS[] = {{
{nl.join(table)}
}};
#define HUD_GLYPH_N {len(table)}
""", encoding="utf-8", newline="\n")
print(len(table), "chars")
