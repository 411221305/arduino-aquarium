# arduino水族箱

使用 Arduino UNO Q 和 ILI9225 螢幕呈現水族箱。手機網頁可模擬餵食、前往海域釣魚及管理魚隻。所有魚隻與釣魚皆為螢幕動畫。

## Arduino IDE

1. 開啟 `SmartAquariumIDE.ino`，保留同資料夾內的標頭檔。
2. 選擇 Arduino UNO Q 和連接埠，安裝 Arduino_RouterBridge 後上傳。
3. 沿用 ILI9225 接線。螢幕會顯示水草、珊瑚、氣泡及游動的魚。

[水族箱預覽](art/aquarium-preview.gif) · [餵食預覽](art/feeding-preview.gif) · [海域釣魚預覽](art/fishing-preview.gif)

[20 種像素魚圖鑑](art/fish-catalog.png) 依海域排列。每種魚都有三格尾部動畫，手機縮圖使用相同魚圖。

| 海域 | 魚種 | 畫面 |
| --- | --- | --- |
| 珊瑚礁海域 | 原有 12 種魚 | [預覽](art/sea-region-0.png) |
| 海帶森林 | 加州雀鯛、加州羊頭魚、海帶鱸、海帶岩魚 | [預覽](art/sea-region-1.png) |
| 外洋海域 | 黃鰭鮪、太平洋黑鮪、太平洋沙丁魚、翻車魚 | [預覽](art/sea-region-2.png) |

手機可選擇釣魚海域。魚種與棲地設計參考 [Monterey Bay Aquarium 海帶森林](https://www.montereybayaquarium.org/animals-the-ocean/ecosystems/kelp-forest)及[外洋](https://www.montereybayaquarium.org/animals-the-ocean/ecosystems/open-ocean)資料。

場景加入水下光紋、沙地紋理與貝殼。魚尾使用三格動畫，魚和水波會局部更新。SPI 使用 16 位元寫入，時脈維持 8 MHz。

本次 UNO Q 在四條魚游動時約為 14–16 FPS，每幀繪圖約 3 ms，螢幕傳輸約 56–62 ms。幀率會隨場景與魚隻位置變動。手機頁尾會顯示實測 FPS，將游標移到數字上可查看耗時。也可開啟 `/api/performance` 查看統計。數值來自 MCU 完成繪圖與 SPI 傳輸的時間，無法直接量測面板的實際刷新率。

預覽速度與實際螢幕更新速度可能不同。若出現花屏，可將 `scene_render.h` 的 SPI 時脈從 8000000 降至 4000000 後重新上傳。

## 手機操作

UNO Q 與手機連上同一個區域網路後，開啟 `http://板子的Wi-Fi-IP:8080`。IP 可能隨網路變動。

- **餵食飼料**讓魚游向飼料，冷卻時間為 10 秒。
- 選擇海域後，**前往海域釣魚**會切換到該海域的水面視角，顯示浮標與釣線，先等待約 2.4 到 6.5 秒。
- 水面出現擴散波紋、螢幕顯示 BITE 時，在手機按「收竿」。收竿時機約有 3.5 秒。
- 咬鉤後從五種拉線挑戰隨機抽出三種，依抽出順序進行，同一次不重複。
- 三種時機挑戰的指標週期與綠色區域各異，需在指標進入綠色區域時按下。按住挑戰需在指標進入綠色區域時放開。連按挑戰需在 1.8 秒內按 4 次，每次間隔不超過 0.7 秒。
- 手機與螢幕使用不同圖形辨識挑戰。波形、轉盤與直立刻度需抓準綠色區域按下。夾爪顯示按住進度，進入綠色區域時放開。四個氣泡顯示連按進度。
- 每輪有 6.5 秒。按錯或逾時會記一次失誤，累計兩次魚會逃走。
- 等待與拉線時不顯示魚。完成三輪後才會揭曉魚種並加入收藏。
- 太早收竿或錯過波紋，魚也會逃走。
- **魚的管理**可直接移除魚。移除後可再次釣到該魚種。
- 魚缸最多容納 4 條魚。有空位時，新釣到的魚會直接入缸。魚缸已滿時，魚會留在收藏清單，可在有空位時按「放入魚缸」。

目前提供 20 種魚圖，每種最多持有一條。魚隻狀態存於 UNO Q Linux 端的 `fish-state.json`。新版服務會自動轉換舊版收藏資料。更新時請先停止舊網頁服務，再上傳新版韌體並部署新版 `server` 資料夾。網頁無登入驗證，請僅在可信任的區域網路使用。

## 首次部署

1. 使用 Arduino IDE 將本資料夾的韌體上傳至 UNO Q。
2. 將 `server` 內的檔案及 `fish` 子資料夾複製到 UNO Q 的 `/home/arduino/smart-aquarium-ide`。請保留該目錄內既有的 `fish-state.json`。
3. 在 UNO Q 終端機進入該目錄，安裝 Python 相依套件

```bash
cd ~/smart-aquarium-ide
python3 -m pip install --target vendor -r requirements.txt
```

4. 將 UNO Q 透過 USB 連上 Windows，雙擊根目錄的啟動檔。啟動工具會傳送 Linux 啟動腳本並設定 cron。需要可用的 ADB，可使用 Arduino 安裝的版本或將 `adb.exe` 加入 PATH。

## 一鍵啟動

在 Windows 雙擊專案最外層的 [開啟水族箱.cmd](../開啟水族箱.cmd)。啟動檔會尋找 UNO Q、啟動網頁服務，並在瀏覽器開啟控制頁。

UNO Q 設定好後，每次上電會透過使用者的 cron 自動啟動服務，並在服務退出時重試。手機可直接開啟板子的區域網路網址。USB 連線可協助啟動檔找到板子及安裝啟動腳本。沒有 USB 時，電腦需與板子位於同一網路，啟動檔會嘗試上次連線的網址。

韌體須先透過 Arduino IDE 上傳一次。平常重新上電會執行已上傳的韌體，啟動檔不會重刷韌體。

若要停用自動啟動，在 UNO Q 終端機執行

```bash
/bin/bash ~/smart-aquarium-ide/launcher/install-autostart.sh --remove
```

啟動紀錄位於 `~/smart-aquarium-ide/launcher/launcher.log`。安裝腳本會保留原有 cron 工作，首次安裝前的內容備份於同目錄的 `crontab-before-install.txt`。

## 手動啟動網頁服務

若未使用自動啟動，可在板子的終端機執行

```bash
cd ~/smart-aquarium-ide
PYTHONPATH="$PWD/vendor" python3 server.py
```

若背景服務仍在執行，先確認 `server.pid` 對應的程序為本服務並停止，避免連接埠衝突。

若自行部署，將 `server` 內的檔案複製到 UNO Q，並在 Linux 虛擬環境安裝 `requirements.txt` 的套件，再使用該環境的 Python 執行 `server.py`。請先上傳對應的 MCU 程式。

實體餵食器、馬達與感測器尚未整合。

## 圖像產生

`art/generate_scene.py` 使用 Pillow 產生螢幕圖像和動畫預覽。一般使用與上傳無需執行此程式。

初始化設定參考 LCDWIKI_SPI，授權見 `LICENSE-LCDWIKI`。
