<div align="center">

<br />

<img src="../assets/logo.png" width="88" height="88" alt="TailRemote" />

# TailRemote (フォーク)

**Tailscale やローカルネットワーク経由で、どのブラウザからでもコンピュータを表示・操作できます。**

[Lewis Orton の TailRemote](https://github.com/LewisOrton/tailremote) の非公式フォークです。共通のデスクトップウィンドウ、閲覧者のアクセス管理、Android アプリを備えています。

**[ダウンロード](https://github.com/Mailo037/tailremote/releases/latest)** &nbsp;·&nbsp; **[変更履歴](../../CHANGELOG.md)** &nbsp;·&nbsp; **[オリジナルプロジェクト](https://github.com/LewisOrton/tailremote)**

<sub>
<a href="../../README.md">English</a> · <a href="README.de.md">Deutsch</a> · <a href="README.fr.md">Français</a> · <a href="README.es.md">Español</a> · <a href="README.pt.md">Português</a> · <b>日本語</b> · <a href="README.ko.md">한국어</a> · <a href="README.zh-CN.md">简体中文</a> · <a href="README.zh-TW.md">繁體中文</a>
</sub>

</div>

<br />

操作したいコンピュータに TailRemote をインストールします。そして、別のコンピュータ、タブレット、スマートフォンでそのリンクを開くか、QR コードを読み取ります。映像と音声は 2 台のデバイス間で直接やり取りされ、TailRemote のアカウントもクラウドサーバーも必要ありません。

## このフォークで追加されたもの

このフォークは TailRemote 2.4.0 から始まりました。

- **1 つのデスクトップウィンドウ:** Hub は Windows、macOS、Linux で同じデザインと同じコードです。
- **閲覧者のアクセス:** フル操作、表示のみ、承認制から選べます。閲覧者の権限はいつでも変更でき、切断もできます。
- **Android アプリ:** コンピュータを保存し、QR コードを読み取り、誰がオンラインかを確認し、Windows の確認に応答し、コンピュータの電源を切ったり起こしたりし、コンピュータとアプリを更新できます。
- **スマートフォンの画面を見る（ベータ版）:** Android スマートフォンの画面を共有し、同じ Wi-Fi または Tailscale 経由で、ほかのデバイスのブラウザから見られます。今のところ閲覧のみで、音声はありません。
- **新しいビューアのデザイン:** 落ち着いたグレーと黒で、ツールバーは移動したり、好きな端にドッキングしたりできます。
- **自分で決めるデバイス名とアイコン:** コンピュータごとに名前、アイコン、または自分の画像を選べます。

高速な映像・音声・ネットワークの中核部分は、オリジナルプロジェクトのものです。

## ダウンロード

ファイルは[最新リリース](https://github.com/Mailo037/tailremote/releases/latest)から入手できます。

| システム | 必要な環境 | ファイル | サイズ |
| :--- | :--- | :--- | ---: |
| **Windows** | Windows 10 または 11 (x64) | `windows-x64-setup.exe`、またはポータブル版の `.zip` | 2.5 MB |
| **macOS** | macOS 13 以降、Apple Silicon | `macos-arm64.dmg` | 4.1 MB |
| **Linux** | Ubuntu 24.04+ または Debian と Wayland (amd64, arm64) | `.deb` | 2.5 MB |
| **Android** (ビューア、画面共有はベータ版) | Android 8 以降 | `android.apk` | 0.6 MB |

サイズはバージョン 2.11.0 のものです。

## はじめに

1. 操作したいコンピュータに**ホストをインストール**します。
   - **Windows:** セットアップファイルを実行します。
   - **macOS:** TailRemote を「アプリケーション」にドラッグし、**画面収録**と**アクセシビリティ**を許可します。
   - **Linux:** `.deb` をインストールして、`systemctl --user enable --now tailremote-host.service` を実行します。対応するデスクトップは [linux/README.md](../../linux/README.md) を参照してください。
2. **接続方法を選びます。**
   - **Tailscale:** [Tailscale 管理コンソール](https://login.tailscale.com/admin/dns)で HTTPS 証明書を有効にします。両方のデバイスが tailnet にアクセスできる必要があります。
   - **LAN / VPN:** ホームネットワーク、Headscale、NetBird、ZeroTier、WireGuard では、TailRemote をこのモードに切り替えます。
3. **接続します。** TailRemote に表示されるリンクを開くか、QR コードを読み取ります。最新のブラウザならどれでも使えます。

厳しい Tailscale のルールやファイアウォールのために接続が止まる場合は、ビューアからホストへの `tcp:7443` と `udp:*` を許可してください。

## できること

- ハードウェア HEVC または H.264 で、最大 120 fps の画面配信
- コンピュータの音声の再生
- クリップボードの共有と、ドラッグ&ドロップでのファイル送信
- スマートフォンやタブレット向けのタッチ操作
- 仮想ディスプレイの追加 (モニターのないコンピュータでも可)
- デスクトップウィンドウと Android アプリから、ほかのコンピュータをスリープ、シャットダウンし、再び起こす
- Windows と macOS のロック画面をリモートで解除する

一部の機能は、お使いのシステムとグラフィックカードによって異なります。

コンピュータを起こすには Wake-on-LAN を使います。スリープからが最も確実です。シャットダウン後は、コンピュータの BIOS で Wake-on-LAN を有効にしておく必要があり、多くのコンピュータは有線接続でしか起動しません。シャットダウンした Mac は起こせません。別の場所から起こすには、同じネットワークで TailRemote の入った別のコンピュータが動作している必要があります。

## 誰に何を許可するかを決める

TailRemote で**アクセス**を開き、新しい人が接続したときの動作を選びます。

- **フル操作:** コンピュータを使えます。インストール直後はこの設定です。
- **表示のみ:** 画面を見て音を聞くことができます。マウス、キーボード、クリップボード、ファイル、ディスプレイ設定はブロックされます。
- **承認制:** 新しい閲覧者を 1 人ずつ承認します。承認する前にリクエスト番号を見比べてください。リクエストは 90 秒で期限切れになります。

閲覧者は、フル操作でも TailRemote 自身のウィンドウではクリックや入力ができません。それでもフル操作は、ターミナルやタスクマネージャーを含むコンピュータのほかの部分すべてに及びます。完全には信頼できない相手には、**表示のみ**か**承認制**を選んでください。

## アップデート

TailRemote は、このフォークのリリースから新しいバージョンを探します。バージョン 2.6.6 以前はまだオリジナルプロジェクトに問い合わせるため、2.7.0 以降を一度手動でインストールしてください。Arch Linux ではパッケージを自分でビルドするため、自動アップデートはありません。

## コマンドライン

```sh
tailremote status              # アドレス、ディスプレイ、デバイスを表示
tailremote start               # ホストを起動 (Linux: tailremote up)
tailremote stop                # ホストを停止 (Linux: systemctl --user stop tailremote-host.service)
tailremote wake <device>       # スリープ中のコンピュータを起こす
```

## 自分でビルドする

ホストは [docs/DEVELOPMENT.md](../../docs/DEVELOPMENT.md)、デスクトップウィンドウは [hub/README.md](../../hub/README.md)、映像接続は [tailrtc/README.md](../../tailrtc/README.md) を参照してください。

## クレジットとライセンス

TailRemote は [Lewis Orton](https://github.com/LewisOrton) が作りました。このフォークは [Mailo037](https://github.com/Mailo037) が保守しており、オリジナルプロジェクトや Tailscale Inc. とは関係ありません。このフォークの問題をオリジナルプロジェクトに報告しないでください。

オリジナルのベンチマーク、ウェブサイト、ネイティブアプリは [tailremote.com](https://tailremote.com) にあります。そこで説明されているのはオリジナル版で、このフォークではありません。

オリジナルと同じく [AGPL-3.0](../../LICENSE) でライセンスされています。[サードパーティライセンス](../../THIRD_PARTY_LICENSES.md)と[セキュリティ](../../SECURITY.md)もご覧ください。
