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
- **Android 應用程式**：儲存你的電腦、掃描 QR Code、查看誰在線上以及手機是否已連上 Tailscale、回覆 Windows 的確認要求、關閉和喚醒電腦，並更新你的電腦和應用程式。
- **觀看手機螢幕（測試版）**：分享 Android 手機的螢幕，並在同一個 Wi-Fi 中或透過 Tailscale 在其他裝置上觀看。在你的 Windows PC 的裝置清單中，按一下手機旁的**連線**，手機就會請你允許。開啟 Android 無障礙功能後即可操作。Android 10 及更新版本也可以分享播放聲音。
- **網路地圖**：在 Android 應用程式和桌面版 Hub 中，查看哪些已儲存的電腦與手機或本機位於同一個區域網路。
- **手機上線狀態（測試版）**：讓已儲存的 Windows PC 在裝置清單和網路地圖中顯示手機，並在應用程式關閉時透過通知要求查看手機螢幕。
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
- 在終端機中列出、開啟和更新你的電腦，也可以搭配 AI 代理使用
- 在觀看端，或透過其他電腦和 Android 手機上的通知，回覆 Windows 的確認要求 (UAC)，包括輸入密碼或 PIN

部分功能取決於你的系統和顯示卡。

按兩下某台裝置即可連線。如果它是關閉的，TailRemote 會先喚醒它，開機後立即連線。如果只想喚醒，請使用它的選單。

喚醒電腦使用 Wake-on-LAN，從睡眠狀態喚醒最可靠。關機後，必須在電腦的 BIOS 中開啟 Wake-on-LAN，而且許多電腦此時只能透過網路線喚醒。已關機的 Mac 無法喚醒。要從其他地方喚醒電腦，它所在的網路中必須有另一台裝有 TailRemote 的電腦處於開機狀態。

## 快速鍵會傳到另一台電腦

在 Windows 上，從 TailRemote 視窗開啟的電腦也會收到 Alt+Tab、Windows 鍵及其組合鍵、Ctrl+Esc、Alt+F4 和 Print Screen。請先點一下它的畫面。想在本機使用這些按鍵時，點一下其他視窗或工作列即可。Ctrl+Alt+Del 和音量鍵一律作用在本機。兩台電腦都需要使用這個版本。在瀏覽器分頁中，以及在 macOS 和 Linux 上，只有在 Chrome 或 Edge 的全螢幕模式下才有效。

## 查看裝置之間如何連線

在**我的裝置**底下，右上角的按鈕可在清單和地圖之間切換。地圖會顯示本機、你的其他裝置，以及每台裝置的回應時間。你可以把裝置拖到想要的位置，或拖曳空白處來旋轉整張地圖。點一下某台裝置即可連線，或變更它的名稱和圖示。

如果某台裝置開啟了**直接連線**且位於同一個網路，地圖會顯示代表 **LAN** 的第二條線。點一下某條線，即可讓該裝置優先使用這條路徑；也可以點一下裝置，再把路徑拖到最上面。當裝置在區域網路上沒有回應時，TailRemote 會改回使用 Tailscale。Tailscale 仍是預設選項，因為它會加密所有內容。透過區域網路時，網頁和通行碼在傳送時不會加密，因此只應在你信任的網路中優先使用。開啟**自動**，讓 TailRemote 來選擇：它使用更穩定、更快的路徑，只在 LAN 明顯更快時才使用 LAN。

如果你的另外兩台裝置位於同一個網路，而本機不在其中，地圖也會顯示它們之間的 **LAN** 線和 **Tailscale** 線以及各自的延遲。正在使用的路徑為實線。延遲由其中一台測量，它必須是裝有此版本的 Windows 電腦。

## 連線到沒有 Tailscale 的電腦

如果你的某台 Windows 電腦所在的區域網路中有一台不使用 Tailscale 的電腦，清單和地圖也會顯示它，以及經過的那台電腦。點選**連線**，中間的電腦會轉送一切。你不需要其他帳號或網站。

- 沒有 Tailscale 的電腦需要開啟**直接連線**。第一次連線時會要求輸入它的存取碼。
- 中間的電腦必須開機、執行此版本，並給予你**完全控制**。
- 不想看到它？在地圖上選取它並點選**隱藏**。點選裝置下方的**顯示**可以恢復。

畫面、聲音和輸入全程加密。在區域網路內的兩台電腦之間，頁面和存取碼不加密，因此只在你信任的網路中使用。

## 保護你的位址隱私

TailRemote 視窗會將 QR Code 和位址模糊處理。點一下即可查看，再點一下即可隱藏。開啟其他頁面後，它們也會再次模糊。**複製連結**旁邊的按鈕可以放大 QR Code。

## 決定誰能做什麼

在 TailRemote 中開啟**存取權限**，選擇有新使用者連線時要如何處理。

- **完全控制**：對方可以使用電腦。這是安裝後的預設設定。
- **僅檢視**：對方可以觀看和聆聽。滑鼠、鍵盤、剪貼簿、檔案和顯示設定會被封鎖。
- **先詢問**：每位新觀看者都需要你核准。接受前請比對請求編號。請求會在 90 秒後過期。

即使擁有完全控制權限，觀看者也無法在 TailRemote 本身的視窗中點按或輸入。但完全控制仍涵蓋電腦的其他部分，包括終端機和工作管理員。對於你不完全信任的人，請選擇**僅檢視**或**先詢問**。

## 在另一台裝置上回覆 Windows 的確認要求

當 Windows 要求確認時，TailRemote 可以把這個要求顯示在你的其他電腦和 Android 手機上。你可以直接在那裡輸入密碼或 PIN，不必先連線。

1. 在發出要求的 PC 上，開啟**通知**並選擇可以回覆的裝置。同時開啟**遠端解鎖**。
2. 在其他電腦上，開啟**通知**並開啟**在此 PC 上通知我**。在 Android 應用程式中，開啟 **Requests** 並啟用那台 PC。

你的電腦需要使用 Tailscale 才能這樣做。如果手機與 Windows PC 位於同一個 Wi-Fi 或區域網路，Android 應用程式不用 Tailscale 也可以：將 PC 上的 TailRemote 切換到 **LAN / VPN**，用應用程式掃描 QR Code，在應用程式中開啟 **Requests**，然後在 PC 的**通知**中允許這支手機。QR Code 包含這台 PC 的金鑰，因此網路上的其他人無法讀取或更改你的回覆。從手機更新這台 PC 的方式相同。

只選擇你自己的裝置，因為它們之後可以核准對整台 PC 的變更。只有當要求是你自己發起的時，才允許它。

## 更新

在 TailRemote 中開啟**設定 → 關於 TailRemote**，即可查看本機和其他裝置執行的版本，並更新它們。Android 應用程式在 **Settings → About TailRemote** 底下提供相同功能。在 Windows 上，你可以在那裡開啟**自動更新**。它會在沒有人連線時安裝更新。如果 TailRemote 是安裝版，請同時開啟**遠端解鎖**，否則 Windows 會要求確認。

TailRemote 會在本分支的發行版本中尋找新版本。2.6.6 及更舊版本仍會向原始專案查詢，因此請手動安裝一次 2.7.0 或更新版本。在 Arch Linux 上需要自行建置套件，因此沒有自動更新。

## 命令列

`tailremote` 可在 Windows、macOS 和 Linux 的任何終端機中使用。

```sh
tailremote devices             # 列出你的電腦、誰在線上以及各自執行的版本
tailremote info <device>       # 顯示一台電腦的版本、位址和顯示器
tailremote connect <device>    # 開啟它的螢幕
tailremote ssh <device>        # 在那台電腦上開啟終端機（加上指令則只執行該指令）
tailremote update --check      # 檢查更新（加上裝置則檢查該裝置）
tailremote update <device>     # 在該裝置上安裝更新（不寫名稱：本機）
tailremote wake <device>       # 喚醒睡眠中的電腦
tailremote status              # 顯示本機的分享狀態
tailremote start               # 啟動主機端 (Linux: tailremote up)
tailremote stop                # 停止主機端
```

在 Linux 上，用 `systemctl --user stop tailremote-host.service` 停止主機端。

`<device>` 是 `tailremote devices` 顯示的名稱。這些指令透過 Tailscale 尋找其他電腦。

`tailremote ssh` 使用系統內建的 `ssh` 程式以及你現有的金鑰或密碼。另一台電腦必須接受 SSH 連線：Windows 上需要 **OpenSSH Server**，macOS 上需要**遠端登入**，Linux 上需要 SSH 伺服器或 `tailscale set --ssh`。

**供 AI 代理和指令碼使用：**在 `devices`、`info`、`connect`、`update` 或 `status` 後加上 `--json`。在所有系統上，回傳結果的欄位都相同。結束代碼 0 表示完成，1 表示失敗，2 表示用法錯誤。[SKILL.md](../../SKILL.md) 是為代理準備的現成指南。

## 致謝與授權

TailRemote 由 [Lewis Orton](https://github.com/LewisOrton) 建立。本分支由 [Mailo037](https://github.com/Mailo037) 維護，與原始專案及 Tailscale Inc. 均無關聯。請不要向原始專案回報本分支的問題。

原版的效能測試、網站和原生應用程式可在 [tailremote.com](https://tailremote.com) 找到。它們描述的是原版，而不是本分支。

與原始專案一樣採用 [AGPL-3.0](../../LICENSE) 授權。另請參閱[第三方授權](../../THIRD_PARTY_LICENSES.md)、[安全性](../../SECURITY.md)和[如何自行建置](../../BUILD.md)。
