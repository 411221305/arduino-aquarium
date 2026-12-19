# Arduino 水族箱

以 Arduino UNO Q 與 ILI9225 螢幕製作的互動水族箱。手機透過區域網路操作餵食、海域釣魚與魚隻管理。

![水族箱動畫](SmartAquariumIDE/art/aquarium-preview.gif)

## 功能

- 水下場景與魚尾動畫，支援 20 種魚與三個釣魚海域。
- 觀察水波收竿，從五種圖形 QTE 隨機抽出三種完成拉線。
- 手機可餵食、釣魚、移除魚隻及調整魚缸成員。
- UNO Q 上保存魚隻收藏，並可設定上電後自動啟動網頁服務。
- Windows 一鍵啟動與瀏覽器開啟。

![釣魚動畫](SmartAquariumIDE/art/fishing-preview.gif)

## 專案結構

| 路徑 | 用途 |
| --- | --- |
| [SmartAquariumIDE](SmartAquariumIDE/README.md) | 目前版本，Arduino IDE 韌體、網頁與啟動工具 |
| [SmartAquariumIDE/server](SmartAquariumIDE/server) | UNO Q Linux 端服務及手機介面 |
| [SmartAquariumIDE/art](SmartAquariumIDE/art) | 圖像產生程式與動畫預覽 |
| [01_ILI9225_Test](01_ILI9225_Test) | 螢幕接線測試 |
| [SmartAquarium](SmartAquarium/README.md) | 舊版 Arduino App Lab 專案 |
| [tests](tests) | 伺服器、QTE 抽選與網頁圖形測試 |

## 硬體接線

| ILI9225 MAR2201 | UNO Q |
| --- | --- |
| VCC、LED | 3.3V |
| GND（兩腳） | GND |
| NC（兩腳） | 不接 |
| CLK | D13 / SCK |
| SDI | D11 / MOSI |
| RS | D7 |
| RST | D8 |
| CS | D10 |

接線前請先斷電。

## 啟動

1. 在 Arduino IDE 開啟 `SmartAquariumIDE/SmartAquariumIDE.ino`，選擇 UNO Q 並上傳。
2. 將 `SmartAquariumIDE/server` 的內容與 Python 相依套件部署到 UNO Q。詳細方式見[專案說明](SmartAquariumIDE/README.md)。
3. Windows 雙擊 [開啟水族箱.cmd](開啟水族箱.cmd)。首次使用建議連接 USB，啟動工具會安裝板上的自動啟動腳本。
4. 手機連上同一區域網路，開啟 UNO Q 的 `http://板子IP:8080`。

目前沒有實體餵料器或馬達。網頁沒有登入驗證，請僅在可信任的區域網路使用。

## 測試

```bash
python -m unittest discover -s tests
node --check SmartAquariumIDE/server/app.js
g++ -std=c++11 tests/test_qte_selection.cpp -o qte-test
```

執行編譯出的 `qte-test` 可驗證抽選結果。Windows 上也可使用 Node.js 22 以上與 Microsoft Edge 執行 `node tests/test_qte_visual.mjs`，檢查五種 QTE 圖形。

第三方程式的授權文件隨各專案附上。
