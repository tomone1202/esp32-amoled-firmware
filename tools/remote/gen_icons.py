"""用 112x112 的 PNG 原稿產生韌體的 App 圖示（.c）。原稿在 icons 資料夾，「板子遙控」也用同一份。

加新 App：把 PNG 放進 icons，檔名就是 App 在桌面上的名稱，在 APPS 補一行，再跑（要先 pip install pillow）：
    python gen_icons.py C:/esp/waveshare-s3-amoled/examples/factory/components

桌面只顯示 84x84，螢幕是 16 位元色，所以存成 84x84 的 RGB565A8，大小不到原本的一半。
"""
import pathlib
import sys

from PIL import Image

ICON = 84   # 要跟 main/square_theme.hpp 的 launcher.icon.image.default_size 一樣
FULL = 112
ICONS = pathlib.Path(__file__).resolve().parent / "icons"

# 名稱: (元件資料夾, 變數名稱, 大小)
APPS = {
    "音樂": ("MusicPlayer", "img_app_musicplayer", ICON),
    "相簿": ("Gallery", "img_app_gallery", ICON),
    "影片": ("VideoPlayer", "img_app_vedioplayer", FULL),   # 影片 App 裡也拿它當大圖
    "閱讀": ("Reader", "img_app_reader", ICON),
    "動作感測": ("Motion", "img_app_motion", ICON),
    "頻譜": ("SpecAnalyzer", "img_app_specanalyzer", ICON),
    "畫板": ("draw", "img_app_drawpanel", ICON),
    "計算機": ("brookesia_app_calculator", "img_app_calculator", ICON),
    "天氣": ("Weather", "img_app_weather", ICON),
    "AI 聊天": ("XiaozhiApp", "img_app_xiaozhi", ICON),
    "設定": ("Settings", "img_app_settings", ICON),
    "歌詞": ("Lyrics", "img_app_lyrics", ICON),
    "按鍵測試": ("ButtonTest", "img_app_button_test", ICON),
}
SOUND = ("img_sound_on", "img_sound_off")   # 桌面的靜音開關，不是 App，原稿在 Settings/assets


def convert(source, target, size):
    image = Image.open(source).convert("RGBA")
    if image.size != (FULL, FULL):
        sys.exit(f"{source} 要是 {FULL}x{FULL}，現在是 {image.size}")
    if size != FULL:
        # 先乘上透明度再縮，邊緣才不會混到透明處的顏色
        image = image.convert("RGBa").resize((size, size), Image.LANCZOS).convert("RGBA")
    color, alpha = bytearray(), bytearray()
    raw = image.tobytes()
    for i in range(0, len(raw), 4):
        r, g, b, a = raw[i:i + 4]
        pixel = round(r * 31 / 255) << 11 | round(g * 63 / 255) << 5 | round(b * 31 / 255)
        color += pixel.to_bytes(2, "little")
        alpha.append(a)
    data = color + alpha   # RGB565A8：先放整張顏色，再放整張透明度
    rows = "\n".join("    " + ",".join(f"0x{v:02x}" for v in data[i:i + 32]) + "," for i in range(0, len(data), 32))
    name = target.stem
    target.write_text(f"""/* 由 esp32-amoled-firmware 的 tools/remote/gen_icons.py 產生，不要手改。 */
#include "lvgl.h"

static const LV_ATTRIBUTE_LARGE_CONST uint8_t {name}_map[] = {{
{rows}
}};

const lv_image_dsc_t {name} = {{
    .header = {{
        .magic = LV_IMAGE_HEADER_MAGIC,
        .cf = LV_COLOR_FORMAT_RGB565A8,
        .flags = 0,
        .w = {size},
        .h = {size},
        .stride = {size * 2},
    }},
    .data_size = sizeof({name}_map),
    .data = {name}_map,
}};
""", encoding="utf-8", newline="\n")
    return len(data)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("用法：gen_icons.py <韌體的 components 資料夾>")
    root = pathlib.Path(sys.argv[1])
    total = sum(convert(ICONS / f"{name}.png", root / folder / "assets" / f"{symbol}.c", size)
                for name, (folder, symbol, size) in APPS.items())
    assets = root / "Settings" / "assets"
    total += sum(convert(assets / f"{symbol}.png", assets / f"{symbol}.c", ICON) for symbol in SOUND)
    print(f"{len(APPS) + len(SOUND)} 個圖示，共 {total // 1024} KB")
