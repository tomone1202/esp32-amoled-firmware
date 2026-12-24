# 開發環境與流程（Windows）

以下路徑都以 `C:\esp` 為準。換位置就用 `setup.ps1 -Root <資料夾>`，並把指令裡的 `C:\esp` 一起換掉。路徑要短，太深的資料夾會超過 Windows 的路徑長度上限。

## 1. 硬體

- Waveshare ESP32-S3-Touch-AMOLED-2.16
- 可以傳資料的 USB 線（只能充電的線不行）
- 選配：FAT 格式的 microSD，放圖片、影片

## 2. 要下載的東西

磁碟至少留 15 GB。

| 東西 | 版本 | 用途 | 哪裡下載 |
| --- | --- | --- | --- |
| Git | 新版即可 | 下載程式 | <https://git-scm.com/download/win> |
| Python | 3.12 | ESP-IDF 與字型產生器 | <https://www.python.org/downloads/> |
| PowerShell | 7 | 跑本文件的指令 | <https://aka.ms/powershell> |
| ESP-IDF | `release/v6.1`，commit `f055aa28` | 編譯與燒錄板子 | 第 3 節用 git 下載 |
| w64devkit | 2.12.1（x64） | 模擬器的 C 編譯器 | <https://github.com/skeeto/w64devkit/releases/tag/v2.12.1> |
| SDL2 | 2.32.10（mingw 開發包） | 模擬器的視窗 | <https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-devel-2.32.10-mingw.zip> |

下面這些由 `setup.ps1` 自動下載，不用自己抓：

- 原廠韌體 `waveshareteam/ESP32-S3-Touch-AMOLED-2.16`，commit `dd4f388`
- LVGL 模擬器 `lvgl/lv_port_pc_vscode`，commit `618e9c7`
- 俐方體 11 號字型 `ACh-K/Cubic-11`

只想改遊戲或錶面、不燒板子：仍要裝 ESP-IDF，因為模擬器借用它附的 cmake 和 ninja。自己另外裝這兩個也可以。

## 3. 第一次安裝

**ESP-IDF**

```powershell
git clone -b release/v6.1 --recursive https://github.com/espressif/esp-idf.git C:\esp\esp-idf
git -C C:\esp\esp-idf checkout f055aa2808c74600d73215977dc53365f2b4010d
git -C C:\esp\esp-idf submodule update --init --recursive
$env:IDF_TOOLS_PATH = 'C:\esp\tools'
C:\esp\esp-idf\install.ps1 esp32s3
```

**模擬器工具**：解壓後要長這樣。

```text
C:\esp\sim\w64devkit\bin\gcc.exe
C:\esp\sim\sdl2\SDL2-2.32.10\x86_64-w64-mingw32\
```

**程式碼**：在這個 repo 的資料夾裡跑。

```powershell
.\setup.ps1
```

**字型產生器的套件**

```powershell
python -m pip install pillow
```

## 4. 模擬器：先在電腦上看效果

```powershell
$env:Path = "C:\esp\sim\w64devkit\bin;C:\esp\tools\tools\cmake\4.0.3\bin;C:\esp\tools\tools\ninja\1.12.1;$env:Path"
Set-Location C:\esp\sim\lvgl-sim
$sdl = 'C:/esp/sim/sdl2/SDL2-2.32.10/x86_64-w64-mingw32'
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DSDL2_DIR=$sdl/lib/cmake/SDL2"
cmake --build build -j 4
Copy-Item "$sdl/bin/SDL2.dll" bin\
Set-Location bin
.\main.exe
```

- 第一次之後，只要跑 `cmake --build build -j 4`。編之前先關掉模擬器視窗。
- 遊戲存檔是 `bin\save.dat`，刪掉就從頭開始。
- 模擬器沒有原廠桌面。桌面滑動、Wi-Fi、聲音只能在板子上試。

## 5. 編譯板子的韌體

```powershell
$env:IDF_TOOLS_PATH = 'C:\esp\tools'
. C:\esp\esp-idf\export.ps1
Set-Location C:\esp\waveshare-s3-amoled\examples\factory
idf.py set-target esp32s3   # 只有第一次要跑
idf.py build
```

第一次或改了共用設定時約 10 到 40 分鐘，看電腦和編譯快取（ccache）裡有沒有舊結果。之後只改幾個檔很快。

## 6. 燒進板子

> 燒完板子會重開，**進行中的探索和背包會不見**，先在遊戲裡撤離。

先看板子在哪個連接埠（這裡是 `COM3`）：

```powershell
[System.IO.Ports.SerialPort]::GetPortNames()
```

**第一次，整套燒**。會重寫放中文字型和提示音的素材分割區：

```powershell
idf.py -p COM3 flash
```

**之後只燒主程式**，約 30 秒，存檔和 Wi-Fi 設定不動：

```powershell
idf.py -p COM3 app-flash
```

看開機日誌（按 Ctrl+] 離開）。看到 `Brookesia firmware is ready` 就是開機成功：

```powershell
idf.py -p COM3 monitor
```

**從電腦遙控板子**：接著 USB，用「板子遙控」滑動、調亮度。會自己找連接埠，每次送完就放開，開著也能燒錄。建置只用 Windows 內建的編譯器，並在桌面放捷徑：

```powershell
.\tools\remote\build.ps1
```

不開視窗、只送一個指令（結束碼 0 是板子有回應）：

```powershell
Start-Process -Wait .\tools\remote\板子遙控.exe left              # up、down、left、right
Start-Process -Wait .\tools\remote\板子遙控.exe 'brightness 60'   # 20 到 100，0＝全黑
.\tools\remote\schedule.ps1   # 登記 Windows 排程：21:00 關黑，09:00 亮回原本的亮度
Start-Process -Wait .\tools\remote\板子遙控.exe 'open 天氣'       # 桌面上的 App 名稱
```

第一格「桌面」是回到板子的桌面第一頁（`open 桌面` 也可以）。後面的 App 清單由板子提供，加了新 App 會自動出現。

**App 圖示**的原稿是 `tools\remote\icons` 裡 112x112 的 PNG，檔名就是 App 在桌面上的名稱。韌體用的 `.c` 由它產生，不要手改。加或改圖示時，放好 PNG，在 `tools\remote\gen_icons.py` 的 `APPS` 補一行，再跑（韌體也要重編）：

```powershell
python .\tools\remote\gen_icons.py C:/esp/waveshare-s3-amoled/examples/factory/components
.\tools\remote\build.ps1
```

**歌詞 App 要先登入 Spotify**（帳號要有 Premium）：

1. 在 <https://developer.spotify.com/dashboard> 建一個 app，勾 Web API，Redirect URI 填 `http://127.0.0.1:8888/callback`。
2. 板子接 USB，在「板子遙控」按「登入 Spotify」，貼上 Client ID。不需要 Client secret。
3. 在瀏覽器按同意。登入憑證直接存進板子，電腦不留檔。

**iPhone 通知要先配對一次**：

1. 在板子的「設定」點「藍牙」，開放 2 分鐘。再點一次可以提早關掉。
2. iPhone 的「設定 > 藍牙」，點 `Red-ESP32`。
3. 輸入板子畫面上的六位數。
4. 問要不要分享系統通知時按允許。沒問就點旁邊的 ⓘ，打開「分享系統通知」。

之後靠近會自動連線。沒有開放時，只有配對過的手機連得上，其他手機的藍牙清單不會列出它。一次只接一支手機，要換手機得先關掉原本那支的藍牙。如果板子的 NVS 被清掉，要先在 iPhone 按「忘記此裝置設定」再重新配對。

**測試**都在電腦上跑，韌體裡不放測試用的指令：

```powershell
.\tests\run_pc.ps1 -Source C:\esp\sim\lvgl-sim\main\src   # 假日與通知封包的解讀，不用板子
.\tests\board.ps1                    # 重開板子，看有沒有正常開機
.\tests\board.ps1 pages,calendar     # 只加這次改到的部分；另外有 apps（約一分半鐘）
```

板子測試看不到畫面，排版要在模擬器或板子上自己看。

## 7. 要改哪個檔

遊戲與錶面在 `C:\esp\sim\lvgl-sim\main\src`，板子直接編這一份，不用複製。

| 想改什麼 | 檔案 |
| --- | --- |
| 遊戲規則、數值、畫面 | `game.c` |
| 角色外觀 | `hero.c` |
| 錶面的對戰款、上下滑切換 | `app_ui.c` |
| 錶面的簡約、霓虹、風景款 | `watch_styles.c` |
| 畫圖與文字底層、局部重畫 | `pix.c` |
| 上下滑時的畫面合成（放大、拼接、轉向） | `slide_compose.h` |

板子專用的在 `C:\esp\waveshare-s3-amoled\examples\factory`。

| 想改什麼 | 檔案 |
| --- | --- |
| 滑動順序 | `components\PixelGame\WatchPage.cpp` |
| 桌面排版 | `main\square_theme.hpp` |
| 裝哪些 App | `main\main.cpp` |
| 自動轉向 | 判斷在 `main\screen_rotate.h`，轉圖在 `main\main.cpp` 的 `draw_oriented` |
| 桌面的靜音圖示 | `components\Settings\SoundToggle.cpp` |
| 天氣 | `components\Weather`：縣市與解析在 `weather_data.cpp`，抓資料在 `weather_service.cpp`，畫面在 `WeatherApp.cpp` |
| IO18 實體鍵 | 判斷在 `main\home_key.h`，動作在 `main\main.cpp` 的 `poll_home_key` |
| 換頁淡入淡出 | `components\PixelGame\PageFade.cpp` |
| 錶面上下滑直接送螢幕 | `components\PixelGame\SlideDirect.cpp` |
| 歌詞 | `components\Lyrics`：連 Spotify 與找歌詞在 `spotify_service.cpp`，解析在 `song_data.cpp`；畫面在模擬器的 `lyrics_view.c`，歌詞字的大小是 `LYRICS_SCALE` |
| 月曆 | 抓假日在 `components\PixelGame\holiday_service.cpp`；解析在模擬器的 `holidays.c`，畫面在 `calendar_view.c` |
| iPhone 通知 | 藍牙在 `components\PhoneNotify\phone_notify.cpp`（裝置名稱是 `phone_notify.hpp` 的 `BOARD_NAME`），排進畫面在 `notify_popup.cpp`；封包解讀在模擬器的 `ancs.c`，卡片的顏色、行數、幾秒關掉在 `notify_view.c` |
| 選哪些 App 的通知要跳 | 畫面在 `components\Settings\ui\NotifyPage.cpp`，存檔在 `components\PhoneNotify\app_filter.cpp`，清單規則在模擬器的 `notify_apps.c` |
| 開機的預設亮度 | `components\esp32_s3_touch_amoled_2_16\src\bsp_compat.c` 的 `bsp_display_backlight_on` |
| 從 USB 收遙控指令（滑動、亮度、開 App、通知過濾、Spotify 登入） | 指令格式與座標計算在 `main\remote_command.h`，接收在 `main\usb_remote.cpp`；電腦端是這個 repo 的 `tools\remote\BoardRemote.cs` |
| 開機先進哪一頁 | `components\PixelGame\WatchPage.cpp` 的 `installSwipePages` |

**改了中文字，要重產字型**，不然新的字畫不出來：

```powershell
# 遊戲文字（game.c、hero.c）
python C:\esp\sim\lvgl-sim\main\src\gen_hud.py

# 板子介面文字（設定、小智等），要先編譯過一次才有來源字型
Set-Location C:\esp\waveshare-s3-amoled\examples\factory
$env:PYTHONIOENCODING = 'utf-8'
python -I components\app_fonts\gen_zh_ui.py
```

歌詞會出現介面沒有的字，所以另有一份補字字型（繁中、日文、韓文共 4057 字）。平常不用重產。要重產時，先從 Google Fonts 下載 `NotoSansTC.ttf`、`NotoSansJP.ttf`、`NotoSansKR.ttf` 放進 `C:\esp\fonts`，再跑：

```powershell
python components\app_fonts\gen_extra.py C:/esp/fonts
```

歌詞畫面可以在模擬器看，用的是自編歌詞：`.\main.exe lyrics`。

月曆也可以：先下載 <https://cdn.jsdelivr.net/gh/ruyut/TaiwanCalendar/data/2027.json>，再跑 `.\main.exe calendar 2027.json`。假日名稱是從網路抓的，出現新的字要加進 `gen_zh_ui.py` 的 `CALENDAR` 再重產字型。

通知卡片：`.\main.exe notify`，每關掉一則就跳下一則。

錶面用的是另一份手工字型 `zh_font.h`，加新字要自己補點陣。

新增遊戲或錶面的 `.c` 檔時，兩個地方都要加：模擬器的 `CMakeLists.txt` 和板子的 `components\PixelGame\CMakeLists.txt`。

在板子的其他元件（例如 `components\Settings`）新增檔案後，要先跑一次 `idf.py reconfigure`，不然連結時會出現 `undefined reference`。

## 8. 踩過的坑

- **一次重畫整頁，滑動會失靈**：畫面更新和觸控讀取在同一條執行緒。新畫面要走 `pix_begin`／`pix_present`，只重畫有變的地方。
- **大塊記憶體要放 PSRAM**：內部記憶體要留給 Wi-Fi 和語音。
- **內部記憶體很緊，而且不能擴充**：開藍牙前剩約 98 KB，開藍牙後剩約 60 KB，開機途中最低約 34 KB。小智 AI 聊天要約 63 KB，所以藍牙開著時它開不起來（日誌 `Failed to create AFE processing task`）。使用者不用它，決定不處理。
- **要蓋過狀態列，得畫在 `lv_layer_sys()`**：狀態列在這一層，畫在 `lv_layer_top()` 會被它擋住。
- **堆疊在 PSRAM 的執行緒不能讀寫 flash（NVS、SPIFFS）**：一碰就當機重開。要在別的執行緒讀寫。
- **韌體空間**：主程式分割區是 8,388,608 位元組，目前用約 6.87 MB，剩約 1.52 MB。素材分割區 6 MB，用約 3.8 MB，幾乎都是中文字型。看哪裡占空間：`python -m esp_idf_size --files build\amoled_216_factory.map`（要在 ESP-IDF 的環境裡跑）。
- **英文字型只開有用到的大小**：34 到 42 已關掉（`sdkconfig.defaults`）。程式要用到時再打開，不然會編不過。
- **改 `sdkconfig.defaults` 不會影響已經存在的 `sdkconfig`**：兩邊都要改，或刪掉 `sdkconfig` 重新產生。
- **編譯時不要改原始碼**：會編出新舊混在一起的韌體。
- **找不到 COM 埠**：先換線、換孔。仍沒有就按住 BOOT 再插 USB，進下載模式。

錶面上下滑不經過 LVGL，直接把兩張 120x120 小圖放大送出。這樣每次滑動從 5 格變 10 格（約每秒 34 格）。滑動途中不要讓 LVGL 畫東西，會蓋到滑動畫面。

螢幕傳輸時脈**留在 40 MHz**。80 MHz 滑動可以到 15 格，但對戰錶面正著拿時，角色左緣上方會出現垂直的黑色虛線，退回 40 就沒有。推測是每次傳送的第一個像素壞掉，沒有用儀器確認。

螢幕的同步線（LCD_TE）只拉到測試點 TP3，沒有接到晶片。試過改用 CO5300 的 45h 指令讀掃描位置，每次都回 0，沒查出是晶片不回報還是讀法不對。

## 9. 把改動存回這個 repo

在這個 repo 的資料夾裡跑：

```powershell
$repo = (Get-Location).Path
$src = 'C:\esp\sim\lvgl-sim\main\src'
Get-ChildItem sim\src | ForEach-Object { Copy-Item "$src\$($_.Name)" sim\src\ }

# 新檔案要先 git add -N，才會進 patch；--output 避免 PowerShell 改掉編碼
# 要跟 HEAD 比：add -N 會把「刪除」放進暫存區，不加 HEAD 會漏掉刪掉的檔案
git -C C:\esp\waveshare-s3-amoled add -N examples
git -C C:\esp\waveshare-s3-amoled diff HEAD --binary --output="$repo\patches\board.patch"
git -C C:\esp\sim\lvgl-sim diff HEAD --binary --output="$repo\patches\sim.patch" -- CMakeLists.txt lv_conf.h main/src/main.c
```

在 `sim\src` 加了新檔案時，第一次要手動複製進來。
