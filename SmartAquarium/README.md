# arduino水族箱

手機透過區域網路控制 ILI9225 螢幕上的魚圖顏色，並觸發模擬餵食動畫。此版本沒有馬達控制，也不會實際投放飼料。

## 接線

沿用已測通的接線。VCC 與 LED 接 3.3V，GND 接 GND，CLK 接 D13，SDI 接 D11，RS 接 D7，RST 接 D8，CS 接 D10。NC 不接。接線時先斷電。

## 在 Arduino App Lab 執行

1. 將 UNO Q 連上電腦，開啟 Arduino App Lab 並選取該板。
2. 在 Apps 頁面選擇匯入 App，從電腦選取 `SmartAquarium.zip`。
3. 開啟匯入的 Smart Aquarium，按 Run。首次執行可能需要下載相依套件。
4. 確認 UNO Q 已連上 Wi-Fi。使用 App Lab 顯示的 Web UI 網址。手機需與 UNO Q 在同一區域網路；若網址使用 localhost，請改用 UNO Q 的 Wi-Fi IP 與 Web UI 連接埠（預設 7000）。
5. 手機選擇色彩，魚圖與色塊應同步變色。按「模擬餵食」會顯示動畫並增加 COUNT。冷卻時間為 10 秒。

若無法開啟網頁，確認 App 仍在執行、手機與板子可互通，且路由器沒有啟用用戶端隔離。若頁面顯示讀取失敗，查看 App Lab 的 Python 與 Sketch 執行紀錄。

## 程式結構

- `assets/` 提供手機網頁。
- `python/main.py` 透過 Web UI 接收操作，使用 Bridge 與 MCU 通訊。
- `sketch/` 驅動螢幕，管理色彩、模擬餵食次數與冷卻時間。次數在 MCU 重新啟動後歸零。

Web UI 未設定登入驗證，請在可信任的區域網路使用，勿直接開放至網際網路。接上實體餵食器前，需加入操作驗證、定量限制與馬達供電保護。

## 授權與參考

螢幕初始化設定參考 [LCDWIKI_SPI](https://github.com/lcdwiki/LCDWIKI_SPI)，授權見 `LICENSE-LCDWIKI`。Web UI 隨附的 `arduino.js` 來自 [Arduino 範例](https://github.com/arduino/app-bricks-examples)，授權見 `LICENSE-MPL-2.0`。Socket.IO 授權見 `LICENSE-SOCKET-IO`。
