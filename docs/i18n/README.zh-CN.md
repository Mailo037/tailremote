<div align="center">

<br />

<img src="../assets/logo.png" width="88" height="88" alt="TailRemote" />

# TailRemote（分支版）

**通过 Tailscale 或局域网，用任意浏览器查看和控制你的电脑。**

这是 [Lewis Orton 的 TailRemote](https://github.com/LewisOrton/tailremote) 的非官方分支，提供统一的桌面窗口、观看者访问控制和 Android 应用。

**[下载](https://github.com/Mailo037/tailremote/releases/latest)** &nbsp;·&nbsp; **[更新日志](../../CHANGELOG.md)** &nbsp;·&nbsp; **[原项目](https://github.com/LewisOrton/tailremote)**

<sub>
<a href="../../README.md">English</a> · <a href="README.de.md">Deutsch</a> · <a href="README.fr.md">Français</a> · <a href="README.es.md">Español</a> · <a href="README.pt.md">Português</a> · <a href="README.ja.md">日本語</a> · <a href="README.ko.md">한국어</a> · <b>简体中文</b> · <a href="README.zh-TW.md">繁體中文</a>
</sub>

</div>

<br />

在你想控制的电脑上安装 TailRemote。然后在另一台电脑、平板或手机上打开它的链接，或扫描它的二维码。画面和声音在两台设备之间直接传输，无需 TailRemote 账号，中间也没有云服务器。

## 本分支新增了什么

本分支从 TailRemote 2.4.0 开始。

- **统一的桌面窗口**：Hub 在 Windows、macOS 和 Linux 上使用相同的设计和代码。
- **观看者权限**：可选择完全控制、仅查看或先询问。你随时可以更改某位观看者的权限或断开其连接。
- **Android 应用**：保存你的电脑、扫描二维码、查看谁在线以及手机是否已连接 Tailscale、答复 Windows 的确认请求、关闭和唤醒电脑，并更新你的电脑和应用。
- **观看手机屏幕（测试版）**：共享 Android 手机的屏幕，并在同一 Wi-Fi 中或通过 Tailscale 在其他设备上观看。在你的 Windows PC 的设备列表中，点击手机旁的**连接**，手机就会请你允许。开启 Android 无障碍功能后即可操作。Android 10 及更高版本还可以共享播放声音。
- **网络地图**：在 Android 应用和桌面版 Hub 中，查看哪些已保存的电脑与手机或本机处于同一局域网。
- **手机在线状态（测试版）**：让已保存的 Windows PC 在设备列表和网络地图中显示手机，并在应用关闭时通过通知请求查看手机屏幕。
- **全新的观看端设计**：沉稳的灰色和黑色，工具栏可以移动或停靠到任意边缘。
- **自定义设备名称和图标**：为每台电脑选择名称、图标或你自己的图片。

快速的视频、音频和网络核心来自原项目。

## 下载

从[最新版本](https://github.com/Mailo037/tailremote/releases/latest)获取文件。

| 系统 | 要求 | 文件 | 大小 |
| :--- | :--- | :--- | ---: |
| **Windows** | Windows 10 或 11 (x64) | `windows-x64-setup.exe`，或便携版 `.zip` | 2.5 MB |
| **macOS** | macOS 13 或更高版本，Apple Silicon | `macos-arm64.dmg` | 4.1 MB |
| **Linux** | Ubuntu 24.04+ 或使用 Wayland 的 Debian (amd64, arm64) | `.deb` | 2.5 MB |
| **Android**（观看端，屏幕共享为测试版） | Android 8 或更高版本 | `android.apk` | 0.6 MB |

以上大小来自 2.11.0 版本。

## 开始使用

1. 在你想控制的电脑上**安装主机端**。
   - **Windows**：运行安装文件。
   - **macOS**：将 TailRemote 拖到“应用程序”，然后允许**屏幕录制**和**辅助功能**。
   - **Linux**：安装 `.deb` 并运行 `systemctl --user enable --now tailremote-host.service`。支持的桌面环境见 [linux/README.md](../../linux/README.md)。
2. **选择连接方式。**
   - **Tailscale**：在 [Tailscale 管理控制台](https://login.tailscale.com/admin/dns)中开启 HTTPS 证书。两台设备都需要能访问你的 tailnet。
   - **LAN / VPN**：对于家庭网络、Headscale、NetBird、ZeroTier 或 WireGuard，请将 TailRemote 切换到此模式。
3. **连接**。打开 TailRemote 中显示的链接，或扫描二维码。任何现代浏览器都可以。

如果因为严格的 Tailscale 规则或防火墙导致连接卡住，请放行从观看端到主机的 `tcp:7443` 和 `udp:*`。

## 功能

- 使用硬件 HEVC 或 H.264 传输屏幕画面，最高 120 fps
- 播放电脑的声音
- 共享剪贴板，通过拖放发送文件
- 适用于手机和平板的触控操作
- 添加虚拟显示器，没有显示器的电脑也可以
- 在桌面窗口和 Android 应用中让其他电脑睡眠、关机并再次唤醒
- 在 Windows 和 macOS 上远程解锁锁屏
- 在终端中列出、打开和更新你的电脑，也可以配合 AI 代理使用
- 在观看端，或通过其他电脑和 Android 手机上的通知，答复 Windows 的确认请求 (UAC)，包括输入密码或 PIN

部分功能取决于你的系统和显卡。

双击某台设备即可连接。如果它处于关闭状态，TailRemote 会先唤醒它，开机后立即连接。如果只想唤醒，请使用它的菜单。

唤醒电脑使用 Wake-on-LAN，从睡眠状态唤醒最可靠。关机后，必须在电脑的 BIOS 中开启 Wake-on-LAN，而且许多电脑此时只能通过网线唤醒。已关机的 Mac 无法唤醒。要从其他地方唤醒电脑，它所在的网络中必须有另一台装有 TailRemote 的电脑处于开机状态。

## 快捷键会发送到另一台电脑

在 Windows 上，从 TailRemote 窗口打开的电脑还会收到 Alt+Tab、Windows 键及其组合键、Ctrl+Esc、Alt+F4 和 Print Screen。请先点击它的画面。想在本机上使用这些按键时，点击其他窗口或任务栏即可。Ctrl+Alt+Del 和音量键始终作用于本机。两台电脑都需要使用本版本。在浏览器标签页中，以及在 macOS 和 Linux 上，仅在 Chrome 或 Edge 的全屏模式下有效。

## 查看设备之间如何连接

在**我的设备**下，右上角的按钮可在列表和地图之间切换。地图会显示本机、你的其他设备，以及每台设备的响应时间。你可以把设备拖到想要的位置，或拖动空白处旋转整张地图。点击某台设备即可连接它，或更改它的名称和图标。

如果某台设备开启了**直连网络**并处于同一网络中，地图会显示第二条代表 **LAN** 的连线。点击某条线，即可让该设备优先使用这条路径；也可以点击设备，再把路径拖到最上面。当设备在局域网中没有响应时，TailRemote 会改回使用 Tailscale。Tailscale 仍是默认选项，因为它会加密所有内容。通过局域网时，页面和密码在传输中不加密，因此只应在你信任的网络中优先使用它。打开**自动**，让 TailRemote 来选择：它使用更稳定、更快的路径，只在 LAN 明显更快时才使用 LAN。

如果你的另外两台设备处于同一网络，而本机不在其中，地图也会显示它们之间的 **LAN** 线和 **Tailscale** 线以及各自的延迟。正在使用的路径为实线。延迟由其中一台测量，它必须是装有此版本的 Windows 电脑。

## 连接没有 Tailscale 的电脑

如果你的某台 Windows 电脑所在的局域网中有一台不使用 Tailscale 的电脑，列表和地图也会显示它，以及经过的那台电脑。点击**连接**，中间的电脑会转发一切。你不需要其他账号或网站。

- 没有 Tailscale 的电脑需要打开**直连网络**。第一次连接时会要求输入它的访问码。
- 中间的电脑必须开机、运行此版本，并给予你**完全控制**。
- 不想看到它？在地图上选中它并点击**隐藏**。点击设备下方的**显示**可以恢复。

画面、声音和输入全程加密。在局域网内的两台电脑之间，页面和访问码不加密，因此只在你信任的网络中使用。

## 保护你的地址隐私

TailRemote 窗口会模糊显示二维码和地址。点击即可查看，再次点击即可隐藏。打开其他页面后，它们也会重新变模糊。**复制链接**旁边的按钮可以放大二维码。

## 决定谁能做什么

在 TailRemote 中打开**访问权限**，选择有新用户连接时如何处理。

- **完全控制**：对方可以使用电脑。这是安装后的默认设置。
- **仅查看**：对方可以观看和收听。鼠标、键盘、剪贴板、文件和显示设置会被阻止。
- **先询问**：每位新观看者都需要你批准。接受前请核对请求编号。请求在 90 秒后过期。

即使拥有完全控制权限，观看者也无法在 TailRemote 自身的窗口中点击或输入。但完全控制仍涵盖电脑的其他部分，包括终端和任务管理器。对于你不完全信任的人，请选择**仅查看**或**先询问**。

## 在另一台设备上答复 Windows 的确认请求

当 Windows 要求确认时，TailRemote 可以把这个请求显示在你的其他电脑和 Android 手机上。你可以直接在那里输入密码或 PIN，无需先建立连接。

1. 在发出请求的 PC 上，打开**通知**并选择可以答复的设备。同时开启**远程解锁**。
2. 在其他电脑上，打开**通知**并开启**在此 PC 上通知我**。在 Android 应用中，打开 **Requests** 并开启那台 PC。

你的电脑需要为此使用 Tailscale。如果手机与 Windows PC 处于同一 Wi-Fi 或局域网，Android 应用不用 Tailscale 也可以：把 PC 上的 TailRemote 切换到 **LAN / VPN**，用应用扫描二维码，在应用中打开 **Requests**，然后在 PC 的**通知**中允许这部手机。二维码中包含这台 PC 的密钥，因此网络中的其他人无法读取或更改你的答复。从手机更新这台 PC 的方式相同。

只选择你自己的设备，因为它们之后可以批准对整台 PC 的更改。只有当请求是你自己发起的时，才允许它。

## 更新

在 TailRemote 中打开**设置 → 关于 TailRemote**，即可查看本机和其他设备运行的版本，并更新它们。Android 应用在 **Settings → About TailRemote** 下提供同样的功能。在 Windows 上，你可以在那里开启**自动更新**。它会在没有人连接时安装更新。如果 TailRemote 是安装版，请同时开启**远程解锁**，否则 Windows 会要求确认。

TailRemote 从本分支的发布页面查找新版本。2.6.6 及更早版本仍会向原项目查询，因此请手动安装一次 2.7.0 或更新版本。在 Arch Linux 上需要自己构建软件包，因此没有自动更新。

## 命令行

`tailremote` 可在 Windows、macOS 和 Linux 的任何终端中使用。

```sh
tailremote devices             # 列出你的电脑、谁在线以及各自运行的版本
tailremote info <device>       # 显示一台电脑的版本、地址和显示器
tailremote connect <device>    # 打开它的屏幕
tailremote ssh <device>        # 在那台电脑上打开终端（加上命令则只运行该命令）
tailremote update --check      # 检查更新（加上设备则在该设备上检查）
tailremote update <device>     # 在该设备上安装更新（不写名称：本机）
tailremote wake <device>       # 唤醒睡眠中的电脑
tailremote status              # 显示本机的共享状态
tailremote start               # 启动主机端 (Linux: tailremote up)
tailremote stop                # 停止主机端
```

在 Linux 上，用 `systemctl --user stop tailremote-host.service` 停止主机端。

`<device>` 是 `tailremote devices` 显示的名称。这些命令通过 Tailscale 查找其他电脑。

`tailremote ssh` 使用系统自带的 `ssh` 程序以及你现有的密钥或密码。另一台电脑必须接受 SSH 连接：Windows 上需要 **OpenSSH Server**，macOS 上需要**远程登录**，Linux 上需要 SSH 服务器或 `tailscale set --ssh`。

**供 AI 代理和脚本使用：**给 `devices`、`info`、`connect`、`update` 或 `status` 加上 `--json`。在所有系统上，返回结果的字段都相同。退出代码 0 表示完成，1 表示失败，2 表示用法错误。[SKILL.md](../../SKILL.md) 是为代理准备的现成指南。

## 致谢与许可证

TailRemote 由 [Lewis Orton](https://github.com/LewisOrton) 创建。本分支由 [Mailo037](https://github.com/Mailo037) 维护，与原项目及 Tailscale Inc. 均无关联。请不要向原项目报告本分支的问题。

原版的基准测试、网站和原生应用可在 [tailremote.com](https://tailremote.com) 找到。它们描述的是原版，而不是本分支。

与原项目一样采用 [AGPL-3.0](../../LICENSE) 许可证。另见[第三方许可证](../../THIRD_PARTY_LICENSES.md)、[安全说明](../../SECURITY.md)和[如何自行构建](../../BUILD.md)。
