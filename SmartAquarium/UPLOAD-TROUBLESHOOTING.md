# UNO Q 上傳逾時

若看到 `timeout waiting for algorithm` 和 `block write failed`，編譯已完成，MCU 寫入失敗。此訊息不足以確定硬體故障原因。

1. 停止 App，拔除 UNO Q 的 USB 與其他電源，暫時移除螢幕所有接線。
2. 用資料線直接連接電腦的 USB 埠，避開集線器。等待 UNO Q 完成開機。
3. 在 App Lab 執行內建的 Blinking an LED (MCU) 範例。若成功，再關電接回螢幕，重試本專案。
4. 若內建範例也失敗，檢查 App Lab 與板上軟體更新提示，並換一條資料線或 USB 埠後重試。
5. 若仍失敗，保留完整上傳紀錄並聯絡 Arduino 支援。重刷 Linux 映像會清除板上資料，執行前先備份，並依官方說明操作。

本版已移除 `sketch/sketch.yaml` 中明確指定的 Arduino_RouterBridge 版本，讓 UNO Q 平台管理相依套件。匯入更新後的 ZIP 時，請使用新版本的專案執行。

[Arduino 的板上軟體更新說明](https://support.arduino.cc/hc/en-us/articles/23170731875740-If-your-Arduino-UNO-Q-board-software-is-out-of-date)
