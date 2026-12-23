"""把韌體裡的 App 圖示轉成 PNG，放進 icons 資料夾給「板子遙控」用。檔名就是 App 在桌面上的名稱。

加了新 App 就在 APPS 補一行再重跑（要先 pip install pillow），然後跑 build.ps1：
    python gen_icons.py C:/esp/waveshare-s3-amoled/examples/factory/components
"""
import pathlib
import re
import sys

from PIL import Image

APPS = {
    "音樂": "MusicPlayer/assets/img_app_musicplayer.c",
    "相簿": "Gallery/assets/img_app_gallery.c",
    "影片": "VideoPlayer/assets/img_app_vedioplayer.c",
    "閱讀": "Reader/assets/img_app_reader.c",
    "動作感測": "Motion/assets/img_app_motion.c",
    "頻譜": "SpecAnalyzer/assets/img_app_specanalyzer.c",
    "畫板": "draw/assets/img_app_drawpanel.c",
    "計算機": "brookesia_app_calculator/assets/img_app_calculator.c",
    "天氣": "Weather/assets/img_app_weather.c",
    "AI 聊天": "XiaozhiApp/assets/img_app_xiaozhi.c",
    "設定": "Settings/assets/img_app_settings.c",
    "歌詞": "Lyrics/assets/img_app_lyrics.c",
    "按鍵測試": "ButtonTest/assets/img_app_button_test.c",
}
SIZE = 112


def convert(source, target):
    text = source.read_text(encoding="utf-8")
    if "LV_COLOR_FORMAT_ARGB8888" not in text:
        sys.exit(f"{source} 不是 ARGB8888")
    pixels = bytes(int(value, 16) for value in re.findall(r"0x([0-9a-fA-F]{2})\b", text))
    if len(pixels) != SIZE * SIZE * 4:
        sys.exit(f"{source} 大小不對：{len(pixels)}")
    Image.frombytes("RGBA", (SIZE, SIZE), pixels, "raw", "BGRA").save(target, optimize=True)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("用法：gen_icons.py <韌體的 components 資料夾>")
    out = pathlib.Path(__file__).resolve().parent / "icons"
    out.mkdir(exist_ok=True)
    for name, path in APPS.items():
        convert(pathlib.Path(sys.argv[1]) / path, out / f"{name}.png")
    print(f"{len(APPS)} 個圖示")
