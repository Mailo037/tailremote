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
- **Android 应用**：保存你的电脑、扫描二维码、查看谁在线、答复 Windows 的确认请求、关闭和唤醒电脑，并更新你的电脑和应用。
- **观看手机屏幕（测试版）**：共享 Android 手机的屏幕，并在同一 Wi-Fi 中或通过 Tailscale 在其他设备的浏览器里观看。目前只能观看，没有声音。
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

部分功能取决于你的系统和显卡。

唤醒电脑使用 Wake-on-LAN，从睡眠状态唤醒最可靠。关机后，必须在电脑的 BIOS 中开启 Wake-on-LAN，而且许多电脑此时只能通过网线唤醒。已关机的 Mac 无法唤醒。要从其他地方唤醒电脑，它所在的网络中必须有另一台装有 TailRemote 的电脑处于开机状态。

## 决定谁能做什么

在 TailRemote 中打开**访问权限**，选择有新用户连接时如何处理。

- **完全控制**：对方可以使用电脑。这是安装后的默认设置。
- **仅查看**：对方可以观看和收听。鼠标、键盘、剪贴板、文件和显示设置会被阻止。
- **先询问**：每位新观看者都需要你批准。接受前请核对请求编号。请求在 90 秒后过期。

即使拥有完全控制权限，观看者也无法在 TailRemote 自身的窗口中点击或输入。但完全控制仍涵盖电脑的其他部分，包括终端和任务管理器。对于你不完全信任的人，请选择**仅查看**或**先询问**。

## 更新

TailRemote 从本分支的发布页面查找新版本。2.6.6 及更早版本仍会向原项目查询，因此请手动安装一次 2.7.0 或更新版本。在 Arch Linux 上需要自己构建软件包，因此没有自动更新。

## 命令行

```sh
tailremote status              # 显示地址、显示器和设备
tailremote start               # 启动主机端 (Linux: tailremote up)
tailremote stop                # 停止主机端 (Linux: systemctl --user stop tailremote-host.service)
tailremote wake <device>       # 唤醒睡眠中的电脑
```

## 自行构建

主机端见 [docs/DEVELOPMENT.md](../../docs/DEVELOPMENT.md)，桌面窗口见 [hub/README.md](../../hub/README.md)，视频连接见 [tailrtc/README.md](../../tailrtc/README.md)。

## 致谢与许可证

TailRemote 由 [Lewis Orton](https://github.com/LewisOrton) 创建。本分支由 [Mailo037](https://github.com/Mailo037) 维护，与原项目及 Tailscale Inc. 均无关联。请不要向原项目报告本分支的问题。

原版的基准测试、网站和原生应用可在 [tailremote.com](https://tailremote.com) 找到。它们描述的是原版，而不是本分支。

与原项目一样采用 [AGPL-3.0](../../LICENSE) 许可证。另见[第三方许可证](../../THIRD_PARTY_LICENSES.md)和[安全说明](../../SECURITY.md)。
