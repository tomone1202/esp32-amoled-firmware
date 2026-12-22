# ESP32-S3 AMOLED 自製韌體

Waveshare **ESP32-S3-Touch-AMOLED-2.16**（480x480 觸控螢幕）的自製韌體。以原廠 Brookesia 桌面 v1.1.0 為底，加上：

- **像素錶面**：桌面右滑
- **搜打撤放置遊戲**：錶面再右滑；離開後會補算離線進度
- **循環滑動**：遊戲、錶面、桌面排成一圈，滑到底會繞回另一頭
- **繁體中文介面**：設定、小智 AI、桌面名稱

- 接著開發，先看 **[docs/PROGRESS.md](docs/PROGRESS.md)**：做到哪、板子上是哪一版、待辦、不能動的地方。
- 要下載什麼、怎麼編譯和燒錄：[docs/DEVELOP.md](docs/DEVELOP.md)。

## 這個 repo 放了什麼

上游的程式很大，所以只存我們的改動，由 `setup.ps1` 下載上游再套上去。

| 位置 | 內容 |
| --- | --- |
| `setup.ps1` | 一次組好開發環境 |
| `sim/src/` | 遊戲與錶面的原始碼，模擬器和板子共用這一份 |
| `patches/board.patch` | 對原廠韌體的改動 |
| `patches/sim.patch` | 對 LVGL 模擬器的改動 |
| `reference/dependencies.lock` | 編譯成功時的套件版本 |

## 注意

- 錶面用到寶可夢角色的像素圖，版權不是我們的。**這個 repo 要保持私人**，要公開得先換掉那些圖。
- 上游程式各有授權：原廠韌體 Apache 2.0；遊戲字型俐方體 11 號為 OFL（`reference/Cubic-11-OFL.txt`）。
- 小智的 MCP 接入點網址帶密鑰，不要寫進程式或 commit。
