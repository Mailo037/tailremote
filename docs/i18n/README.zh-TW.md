<div align="center">

<br />

<img src="../assets/logo.png" width="88" height="88" alt="TailRemote" />

# TailRemote（分支版）

**透過 Tailscale 或區域網路，用任何瀏覽器檢視和控制你的電腦。**

這是 [Lewis Orton 的 TailRemote](https://github.com/LewisOrton/tailremote) 的非官方分支，提供統一的桌面視窗、觀看者存取控制和 Android 應用程式。

**[下載](https://github.com/Mailo037/tailremote/releases/latest)** &nbsp;·&nbsp; **[更新日誌](../../CHANGELOG.md)** &nbsp;·&nbsp; **[原始專案](https://github.com/LewisOrton/tailremote)**

<sub>
<a href="../../README.md">English</a> · <a href="README.de.md">Deutsch</a> · <a href="README.fr.md">Français</a> · <a href="README.es.md">Español</a> · <a href="README.pt.md">Português</a> · <a href="README.ja.md">日本語</a> · <a href="README.ko.md">한국어</a> · <a href="README.zh-CN.md">简体中文</a> · <b>繁體中文</b>
</sub>

</div>

<br />

在你想控制的電腦上安裝 TailRemote。然後在另一台電腦、平板或手機上開啟它的連結，或掃描它的 QR Code。畫面和聲音在兩台裝置之間直接傳輸，不需要 TailRemote 帳號，中間也沒有雲端伺服器。

## 本分支新增了什麼

本分支從 TailRemote 2.4.0 開始。

- **統一的桌面視窗**：Hub 在 Windows、macOS 和 Linux 上使用相同的設計和程式碼。
- **觀看者權限**：可選擇完全控制、僅檢視或先詢問。你隨時可以變更某位觀看者的權限或中斷其連線。
- **Android 應用程式**：儲存你的電腦、掃描 QR Code、查看誰在線上、回覆 Windows 的確認要求、關閉和喚醒電腦，並更新你的電腦和應用程式。
- **觀看手機螢幕（測試版）**：分享 Android 手機的螢幕，並在同一個 Wi-Fi 中或透過 Tailscale 在其他裝置的瀏覽器裡觀看。目前只能觀看，沒有聲音。
- **全新的觀看端設計**：沉穩的灰色和黑色，工具列可以移動或停靠到任一邊緣。
- **自訂裝置名稱和圖示**：為每台電腦挑選名稱、圖示或你自己的圖片。

快速的視訊、音訊和網路核心來自原始專案。

## 下載

從[最新版本](https://github.com/Mailo037/tailremote/releases/latest)取得檔案。

| 系統 | 需求 | 檔案 | 大小 |
| :--- | :--- | :--- | ---: |
| **Windows** | Windows 10 或 11 (x64) | `windows-x64-setup.exe`，或免安裝版 `.zip` | 2.5 MB |
| **macOS** | macOS 13 或更新版本，Apple Silicon | `macos-arm64.dmg` | 4.1 MB |
| **Linux** | Ubuntu 24.04+ 或使用 Wayland 的 Debian (amd64, arm64) | `.deb` | 2.5 MB |
| **Android**（觀看端，螢幕分享為測試版） | Android 8 或更新版本 | `android.apk` | 0.6 MB |

以上大小來自 2.11.0 版本。

## 開始使用

1. 在你想控制的電腦上**安裝主機端**。
   - **Windows**：執行安裝檔。
   - **macOS**：將 TailRemote 拖到「應用程式」，然後允許**螢幕錄製**和**輔助使用**。
   - **Linux**：安裝 `.deb` 並執行 `systemctl --user enable --now tailremote-host.service`。支援的桌面環境請見 [linux/README.md](../../linux/README.md)。
2. **選擇連線方式。**
   - **Tailscale**：在 [Tailscale 管理主控台](https://login.tailscale.com/admin/dns)中開啟 HTTPS 憑證。兩台裝置都需要能存取你的 tailnet。
   - **LAN / VPN**：若使用家用網路、Headscale、NetBird、ZeroTier 或 WireGuard，請將 TailRemote 切換到此模式。
3. **連線**。開啟 TailRemote 中顯示的連結，或掃描 QR Code。任何現代瀏覽器都可以。

如果因為嚴格的 Tailscale 規則或防火牆導致連線卡住，請允許從觀看端到主機的 `tcp:7443` 和 `udp:*`。

## 功能

- 使用硬體 HEVC 或 H.264 串流螢幕畫面，最高 120 fps
- 播放電腦的聲音
- 共用剪貼簿，並以拖放方式傳送檔案
- 適用於手機和平板的觸控操作
- 新增虛擬顯示器，沒有螢幕的電腦也可以
- 在桌面視窗和 Android 應用程式中讓其他電腦睡眠、關機並再次喚醒
- 在 Windows 和 macOS 上遠端解鎖鎖定畫面

部分功能取決於你的系統和顯示卡。

喚醒電腦使用 Wake-on-LAN，從睡眠狀態喚醒最可靠。關機後，必須在電腦的 BIOS 中開啟 Wake-on-LAN，而且許多電腦此時只能透過網路線喚醒。已關機的 Mac 無法喚醒。要從其他地方喚醒電腦，它所在的網路中必須有另一台裝有 TailRemote 的電腦處於開機狀態。

## 決定誰能做什麼

在 TailRemote 中開啟**存取權限**，選擇有新使用者連線時要如何處理。

- **完全控制**：對方可以使用電腦。這是安裝後的預設設定。
- **僅檢視**：對方可以觀看和聆聽。滑鼠、鍵盤、剪貼簿、檔案和顯示設定會被封鎖。
- **先詢問**：每位新觀看者都需要你核准。接受前請比對請求編號。請求會在 90 秒後過期。

即使擁有完全控制權限，觀看者也無法在 TailRemote 本身的視窗中點按或輸入。但完全控制仍涵蓋電腦的其他部分，包括終端機和工作管理員。對於你不完全信任的人，請選擇**僅檢視**或**先詢問**。

## 更新

TailRemote 會在本分支的發行版本中尋找新版本。2.6.6 及更舊版本仍會向原始專案查詢，因此請手動安裝一次 2.7.0 或更新版本。在 Arch Linux 上需要自行建置套件，因此沒有自動更新。

## 命令列

```sh
tailremote status              # 顯示位址、顯示器和裝置
tailremote start               # 啟動主機端 (Linux: tailremote up)
tailremote stop                # 停止主機端 (Linux: systemctl --user stop tailremote-host.service)
tailremote wake <device>       # 喚醒睡眠中的電腦
```

## 自行建置

主機端請見 [docs/DEVELOPMENT.md](../../docs/DEVELOPMENT.md)，桌面視窗請見 [hub/README.md](../../hub/README.md)，視訊連線請見 [tailrtc/README.md](../../tailrtc/README.md)。

## 致謝與授權

TailRemote 由 [Lewis Orton](https://github.com/LewisOrton) 建立。本分支由 [Mailo037](https://github.com/Mailo037) 維護，與原始專案及 Tailscale Inc. 均無關聯。請不要向原始專案回報本分支的問題。

原版的效能測試、網站和原生應用程式可在 [tailremote.com](https://tailremote.com) 找到。它們描述的是原版，而不是本分支。

與原始專案一樣採用 [AGPL-3.0](../../LICENSE) 授權。另請參閱[第三方授權](../../THIRD_PARTY_LICENSES.md)和[安全性](../../SECURITY.md)。
