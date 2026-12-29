<div align="center">

<br />

<img src="../assets/logo.png" width="88" height="88" alt="TailRemote" />

# TailRemote (포크)

**Tailscale이나 로컬 네트워크를 통해 어떤 브라우저에서든 컴퓨터를 보고 제어하세요.**

[Lewis Orton의 TailRemote](https://github.com/LewisOrton/tailremote)를 바탕으로 한 비공식 포크입니다. 하나의 공통 데스크톱 창, 뷰어 접근 관리, Android 앱을 제공합니다.

**[다운로드](https://github.com/Mailo037/tailremote/releases/latest)** &nbsp;·&nbsp; **[변경 내역](../../CHANGELOG.md)** &nbsp;·&nbsp; **[원본 프로젝트](https://github.com/LewisOrton/tailremote)**

<sub>
<a href="../../README.md">English</a> · <a href="README.de.md">Deutsch</a> · <a href="README.fr.md">Français</a> · <a href="README.es.md">Español</a> · <a href="README.pt.md">Português</a> · <a href="README.ja.md">日本語</a> · <b>한국어</b> · <a href="README.zh-CN.md">简体中文</a> · <a href="README.zh-TW.md">繁體中文</a>
</sub>

</div>

<br />

제어하려는 컴퓨터에 TailRemote를 설치하세요. 그런 다음 다른 컴퓨터, 태블릿, 휴대전화에서 링크를 열거나 QR 코드를 스캔하세요. 화면과 소리는 두 기기 사이에서 직접 오가며, TailRemote 계정도 중간의 클라우드 서버도 없습니다.

## 이 포크에서 추가된 것

이 포크는 TailRemote 2.4.0에서 시작했습니다.

- **하나의 데스크톱 창:** Hub는 Windows, macOS, Linux에서 디자인과 코드가 같습니다.
- **뷰어 접근 권한:** 전체 제어, 보기 전용, 승인 필요 중에서 고르세요. 언제든지 뷰어의 권한을 바꾸거나 연결을 끊을 수 있습니다.
- **Android 앱:** 컴퓨터를 저장하고, QR 코드를 스캔하고, 누가 온라인인지와 휴대전화가 Tailscale에 연결되어 있는지 확인하고, Windows 승인 요청에 응답하고, 컴퓨터를 끄고 깨우고, 컴퓨터와 앱을 업데이트할 수 있습니다.
- **휴대폰 화면 보기(베타):** Android 휴대폰의 화면을 공유하고, 같은 Wi-Fi나 Tailscale을 통해 다른 기기에서 볼 수 있습니다. Windows PC의 목록에서 휴대전화의 **연결**을 클릭하면 휴대전화가 허용할지 묻습니다. Android 접근성 서비스를 켜면 조작할 수 있습니다. Android 10 이상에서는 재생 소리도 공유할 수 있습니다.
- **네트워크 지도:** 저장한 컴퓨터 중 어느 것이 휴대전화나 이 PC와 같은 LAN에 있는지 Android 앱과 데스크톱 Hub에서 볼 수 있습니다.
- **휴대전화 표시(베타):** 저장한 Windows PC의 기기 목록과 네트워크 지도에 휴대전화가 나타나게 하고, 앱이 닫혀 있어도 알림으로 화면 공유를 요청할 수 있게 합니다.
- **새 뷰어 디자인:** 차분한 회색과 검정이며, 도구 모음을 옮기거나 원하는 가장자리에 붙일 수 있습니다.
- **나만의 기기 이름과 아이콘:** 컴퓨터마다 이름, 아이콘 또는 직접 고른 이미지를 지정하세요.

빠른 영상, 오디오, 네트워크 핵심 부분은 원본 프로젝트에서 왔습니다.

## 다운로드

[최신 릴리스](https://github.com/Mailo037/tailremote/releases/latest)에서 파일을 받으세요.

| 시스템 | 필요 사항 | 파일 | 크기 |
| :--- | :--- | :--- | ---: |
| **Windows** | Windows 10 또는 11 (x64) | `windows-x64-setup.exe` 또는 포터블 `.zip` | 2.5 MB |
| **macOS** | macOS 13 이상, Apple Silicon | `macos-arm64.dmg` | 4.1 MB |
| **Linux** | Ubuntu 24.04+ 또는 Wayland를 쓰는 Debian (amd64, arm64) | `.deb` | 2.5 MB |
| **Android** (뷰어, 화면 공유는 베타) | Android 8 이상 | `android.apk` | 0.6 MB |

크기는 버전 2.11.0 기준입니다.

## 시작하기

1. 제어하려는 컴퓨터에 **호스트를 설치**하세요.
   - **Windows:** 설치 파일을 실행하세요.
   - **macOS:** TailRemote를 응용 프로그램으로 끌어다 놓은 다음 **화면 기록**과 **손쉬운 사용**을 허용하세요.
   - **Linux:** `.deb`를 설치하고 `systemctl --user enable --now tailremote-host.service`를 실행하세요. 지원하는 데스크톱은 [linux/README.md](../../linux/README.md)를 참고하세요.
2. **연결 방식을 고르세요.**
   - **Tailscale:** [Tailscale 관리 콘솔](https://login.tailscale.com/admin/dns)에서 HTTPS 인증서를 켜세요. 두 기기 모두 tailnet에 접근할 수 있어야 합니다.
   - **LAN / VPN:** 가정 네트워크, Headscale, NetBird, ZeroTier, WireGuard에서는 TailRemote를 이 모드로 전환하세요.
3. **연결하세요.** TailRemote에 표시된 링크를 열거나 QR 코드를 스캔하세요. 최신 브라우저라면 무엇이든 됩니다.

엄격한 Tailscale 규칙이나 방화벽 때문에 연결이 멈추면, 뷰어에서 호스트로 가는 `tcp:7443`과 `udp:*`를 허용하세요.

## 할 수 있는 일

- 하드웨어 HEVC 또는 H.264로 최대 120 fps 화면 스트리밍
- 컴퓨터 소리 재생
- 클립보드 공유와 끌어다 놓기로 파일 보내기
- 휴대전화와 태블릿용 터치 조작
- 모니터가 없는 컴퓨터를 포함해 가상 디스플레이 추가
- 데스크톱 창과 Android 앱에서 다른 컴퓨터를 절전 모드로 전환하고, 종료하고, 다시 깨우기
- Windows와 macOS의 잠금 화면 원격 해제
- 터미널에서 컴퓨터 목록 보기, 열기, 업데이트하기 (AI 에이전트로도 가능)
- 뷰어나, 다른 컴퓨터와 Android 휴대전화의 알림에서 비밀번호나 PIN 입력을 포함해 Windows 승인 요청(UAC)에 응답하기

일부 기능은 시스템과 그래픽 카드에 따라 다릅니다.

기기를 두 번 클릭하면 연결합니다. 꺼져 있으면 TailRemote가 먼저 깨우고, 켜지는 즉시 연결합니다. 깨우기만 하려면 기기의 메뉴를 사용하세요.

컴퓨터를 깨울 때는 Wake-on-LAN을 사용합니다. 절전 상태에서 가장 잘 작동합니다. 종료한 뒤에는 컴퓨터의 BIOS에서 Wake-on-LAN이 켜져 있어야 하며, 많은 컴퓨터는 이때 유선 네트워크로만 깨어납니다. 종료된 Mac은 깨울 수 없습니다. 다른 곳에서 컴퓨터를 깨우려면 같은 네트워크에 TailRemote가 설치된 다른 컴퓨터가 켜져 있어야 합니다.

## 단축키는 상대 컴퓨터로 갑니다

Windows에서 TailRemote 창으로 연 컴퓨터에는 Alt+Tab, Windows 키와 그 단축키, Ctrl+Esc, Alt+F4, Print Screen도 전달됩니다. 먼저 그 화면 안을 클릭하세요. 이 컴퓨터에서 다시 쓰려면 다른 창이나 작업 표시줄을 클릭하세요. Ctrl+Alt+Del과 볼륨 키는 항상 이 컴퓨터에 남습니다. 두 컴퓨터 모두 이 버전이 필요합니다. 브라우저 탭, macOS, Linux에서는 Chrome이나 Edge의 전체 화면에서만 작동합니다.

## 기기가 어떻게 연결되어 있는지 보기

**내 기기**에서 오른쪽 위 버튼으로 목록과 지도를 전환합니다. 지도에는 이 컴퓨터, 다른 기기, 각 기기의 응답 시간이 표시됩니다. 기기를 원하는 곳으로 끌어 놓거나, 빈 공간을 끌어 지도 전체를 돌리세요. 기기를 클릭하면 연결하거나 이름과 아이콘을 바꿀 수 있습니다.

기기의 **직접 연결**이 켜져 있고 같은 네트워크에 있으면, 지도에 **LAN**용 두 번째 선이 나타납니다. 선을 클릭하면 그 기기에 그 경로를 우선 사용합니다. 기기를 클릭한 다음 경로를 맨 위로 끌어도 됩니다. 기기가 LAN에서 응답하지 않으면 TailRemote는 Tailscale로 돌아갑니다. Tailscale은 모든 것을 암호화하므로 계속 기본값입니다. LAN에서는 페이지와 접근 코드가 암호화 없이 전송되므로, 믿을 수 있는 네트워크에서만 우선 사용하세요. **자동**을 켜면 TailRemote가 경로를 고릅니다. 더 안정적이고 빠른 경로를 사용하며, LAN은 확실히 빠를 때만 사용합니다.

다른 기기 두 대가 같은 네트워크에 있고 이 컴퓨터는 거기에 없으면, 지도에 두 기기 사이의 **LAN** 선과 **Tailscale** 선도 응답 시간과 함께 표시됩니다. 사용 중인 경로는 실선입니다. 시간은 두 기기 중 하나가 측정하며, 그 기기는 이 버전이 설치된 Windows PC여야 합니다.

## Tailscale이 없는 컴퓨터에 연결하기

Windows PC의 로컬 네트워크에 Tailscale을 쓰지 않는 컴퓨터가 있으면, 목록과 지도에 경유하는 PC와 함께 표시됩니다. **연결**을 클릭하면 중간 PC가 모든 것을 전달합니다. 다른 계정이나 웹사이트는 필요 없습니다.

- Tailscale이 없는 컴퓨터에서 **직접 연결**를 켜야 합니다. 처음에는 접속 코드를 묻습니다.
- 중간 PC는 켜져 있고, 이 버전을 실행하며, **전체 제어** 권한을 주어야 합니다.
- 보고 싶지 않다면 지도에서 선택하고 **숨기기**를 클릭하세요. 기기 아래의 **표시**로 다시 볼 수 있습니다.

화면, 소리, 입력은 전체 구간에서 암호화됩니다. 로컬 네트워크의 두 컴퓨터 사이에서는 페이지와 접속 코드가 암호화되지 않으므로, 신뢰하는 네트워크에서만 사용하세요.

## 주소를 비공개로 유지하기

TailRemote 창은 QR 코드와 주소를 흐리게 가립니다. 클릭하면 보이고, 다시 클릭하면 숨겨집니다. 다른 페이지를 열어도 다시 흐려집니다. **링크 복사** 옆의 버튼으로 QR 코드를 크게 볼 수 있습니다.

## 누가 무엇을 할 수 있는지 정하기

TailRemote에서 **접근 권한**을 열고, 새로운 사람이 연결할 때 어떻게 할지 고르세요.

- **전체 제어:** 컴퓨터를 사용할 수 있습니다. 설치 직후의 설정입니다.
- **보기 전용:** 보고 들을 수만 있습니다. 마우스, 키보드, 클립보드, 파일, 디스플레이 설정은 차단됩니다.
- **승인 필요:** 새 뷰어를 한 명씩 승인합니다. 수락하기 전에 요청 번호를 비교하세요. 요청은 90초 후 만료됩니다.

뷰어는 전체 제어 상태에서도 TailRemote 자체 창에서는 클릭하거나 입력할 수 없습니다. 하지만 전체 제어는 터미널과 작업 관리자를 포함해 컴퓨터의 나머지 모든 부분에 적용됩니다. 완전히 믿지 않는 사람에게는 **보기 전용**이나 **승인 필요**를 선택하세요.

## 다른 기기에서 Windows 승인 요청에 응답하기

Windows가 승인을 요청하면 TailRemote는 그 요청을 다른 컴퓨터와 Android 휴대전화에 보여 줄 수 있습니다. 먼저 연결하지 않고 거기에서 비밀번호나 PIN을 입력합니다.

1. 요청하는 PC에서 **알림**을 열고 응답할 수 있는 기기를 고르세요. **원격 잠금 해제**도 켜세요.
2. 다른 컴퓨터에서 **알림**을 열고 **이 PC에서 알림 받기**를 켜세요. Android 앱에서는 **Requests**를 열고 해당 PC를 켜세요.

이 기능을 쓰려면 컴퓨터에 Tailscale이 필요합니다. Android 앱은 Windows PC와 같은 Wi-Fi나 LAN에 있으면 Tailscale 없이도 작동합니다. PC의 TailRemote를 **LAN / VPN**으로 전환하고, 앱으로 QR 코드를 스캔하고, 앱에서 **Requests**를 연 다음, PC의 **알림**에서 휴대전화를 허용하세요. QR 코드에는 PC의 키가 들어 있어서 네트워크의 다른 사람은 응답을 읽거나 바꿀 수 없습니다. 휴대전화에서 PC를 업데이트할 때도 같습니다.

본인의 기기만 고르세요. 고른 기기는 PC 전체에 대한 변경을 승인할 수 있습니다. 직접 시작한 작업의 요청만 허용하세요.

## 업데이트

TailRemote에서 **설정 → TailRemote 정보**를 열면 이 컴퓨터와 다른 기기의 버전을 확인하고 업데이트할 수 있습니다. Android 앱에서는 **Settings → About TailRemote**에 같은 기능이 있습니다. Windows에서는 거기에서 **자동 업데이트**를 켤 수 있습니다. 연결된 사람이 없을 때 업데이트를 설치합니다. TailRemote가 설치되어 있다면 **원격 잠금 해제**도 켜세요. 그렇지 않으면 Windows가 승인을 요청합니다.

TailRemote는 이 포크의 릴리스에서 새 버전을 찾습니다. 버전 2.6.6 이하는 아직 원본 프로젝트에 확인하므로, 2.7.0 이상은 한 번 직접 설치하세요. Arch Linux에서는 패키지를 직접 빌드하므로 자동 업데이트가 없습니다.

## 명령줄

`tailremote`는 Windows, macOS, Linux의 어떤 터미널에서든 작동합니다.

```sh
tailremote devices             # 내 컴퓨터, 온라인 상태, 버전 목록 표시
tailremote info <device>       # 컴퓨터의 버전, 주소, 디스플레이 표시
tailremote connect <device>    # 그 화면 열기
tailremote ssh <device>        # 거기에서 터미널 열기 (명령을 덧붙이면 그것만 실행)
tailremote update --check      # 업데이트 확인 (기기를 덧붙이면 그 기기에서 확인)
tailremote update <device>     # 그 기기에 설치 (이름이 없으면: 이 컴퓨터)
tailremote wake <device>       # 절전 중인 컴퓨터 깨우기
tailremote status              # 이 컴퓨터의 공유 상태 표시
tailremote start               # 호스트 시작 (Linux: tailremote up)
tailremote stop                # 호스트 중지
```

Linux에서는 `systemctl --user stop tailremote-host.service`로 호스트를 중지하세요.

`<device>`는 `tailremote devices`에 표시되는 이름입니다. 이 명령들은 Tailscale로 다른 컴퓨터를 찾습니다.

`tailremote ssh`는 시스템의 `ssh` 프로그램과 기존 키나 비밀번호를 사용합니다. 상대 컴퓨터가 SSH를 받아야 합니다. Windows는 **OpenSSH Server**, macOS는 **Remote Login**, Linux는 SSH 서버나 `tailscale set --ssh`가 필요합니다.

**AI 에이전트와 스크립트용:** `devices`, `info`, `connect`, `update`, `status`에 `--json`을 덧붙이세요. 응답의 항목은 모든 시스템에서 같습니다. 종료 코드 0은 완료, 1은 실패, 2는 잘못된 사용입니다. [SKILL.md](../../SKILL.md)는 에이전트를 위한 안내서입니다.

## 크레딧과 라이선스

TailRemote는 [Lewis Orton](https://github.com/LewisOrton)이 만들었습니다. 이 포크는 [Mailo037](https://github.com/Mailo037)이 관리하며 원본 프로젝트나 Tailscale Inc.와 관련이 없습니다. 이 포크의 문제를 원본 프로젝트에 신고하지 마세요.

원본 벤치마크, 웹사이트, 네이티브 앱은 [tailremote.com](https://tailremote.com)에서 볼 수 있습니다. 이는 이 포크가 아니라 원본 버전을 설명합니다.

원본과 같이 [AGPL-3.0](../../LICENSE) 라이선스를 따릅니다. [서드파티 라이선스](../../THIRD_PARTY_LICENSES.md)와 [보안](../../SECURITY.md), [직접 빌드하는 방법](../../BUILD.md)도 참고하세요.
