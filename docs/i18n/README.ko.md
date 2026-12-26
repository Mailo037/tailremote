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
- **Android 앱:** 컴퓨터를 저장하고, QR 코드를 스캔하고, 누가 온라인인지 확인하고, Windows 승인 요청에 응답하고, 컴퓨터를 끄고 깨우고, 컴퓨터와 앱을 업데이트할 수 있습니다.
- **휴대폰 화면 보기(베타):** Android 휴대폰의 화면을 공유하고, 같은 Wi-Fi나 Tailscale을 통해 다른 기기의 브라우저에서 볼 수 있습니다. 지금은 보기만 가능하며 소리는 없습니다.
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

일부 기능은 시스템과 그래픽 카드에 따라 다릅니다.

컴퓨터를 깨울 때는 Wake-on-LAN을 사용합니다. 절전 상태에서 가장 잘 작동합니다. 종료한 뒤에는 컴퓨터의 BIOS에서 Wake-on-LAN이 켜져 있어야 하며, 많은 컴퓨터는 이때 유선 네트워크로만 깨어납니다. 종료된 Mac은 깨울 수 없습니다. 다른 곳에서 컴퓨터를 깨우려면 같은 네트워크에 TailRemote가 설치된 다른 컴퓨터가 켜져 있어야 합니다.

## 누가 무엇을 할 수 있는지 정하기

TailRemote에서 **접근 권한**을 열고, 새로운 사람이 연결할 때 어떻게 할지 고르세요.

- **전체 제어:** 컴퓨터를 사용할 수 있습니다. 설치 직후의 설정입니다.
- **보기 전용:** 보고 들을 수만 있습니다. 마우스, 키보드, 클립보드, 파일, 디스플레이 설정은 차단됩니다.
- **승인 필요:** 새 뷰어를 한 명씩 승인합니다. 수락하기 전에 요청 번호를 비교하세요. 요청은 90초 후 만료됩니다.

뷰어는 전체 제어 상태에서도 TailRemote 자체 창에서는 클릭하거나 입력할 수 없습니다. 하지만 전체 제어는 터미널과 작업 관리자를 포함해 컴퓨터의 나머지 모든 부분에 적용됩니다. 완전히 믿지 않는 사람에게는 **보기 전용**이나 **승인 필요**를 선택하세요.

## 업데이트

TailRemote는 이 포크의 릴리스에서 새 버전을 찾습니다. 버전 2.6.6 이하는 아직 원본 프로젝트에 확인하므로, 2.7.0 이상은 한 번 직접 설치하세요. Arch Linux에서는 패키지를 직접 빌드하므로 자동 업데이트가 없습니다.

## 명령줄

```sh
tailremote status              # 주소, 디스플레이, 기기 표시
tailremote start               # 호스트 시작 (Linux: tailremote up)
tailremote stop                # 호스트 중지 (Linux: systemctl --user stop tailremote-host.service)
tailremote wake <device>       # 절전 중인 컴퓨터 깨우기
```

## 직접 빌드하기

호스트는 [docs/DEVELOPMENT.md](../../docs/DEVELOPMENT.md), 데스크톱 창은 [hub/README.md](../../hub/README.md), 영상 연결은 [tailrtc/README.md](../../tailrtc/README.md)를 참고하세요.

## 크레딧과 라이선스

TailRemote는 [Lewis Orton](https://github.com/LewisOrton)이 만들었습니다. 이 포크는 [Mailo037](https://github.com/Mailo037)이 관리하며 원본 프로젝트나 Tailscale Inc.와 관련이 없습니다. 이 포크의 문제를 원본 프로젝트에 신고하지 마세요.

원본 벤치마크, 웹사이트, 네이티브 앱은 [tailremote.com](https://tailremote.com)에서 볼 수 있습니다. 이는 이 포크가 아니라 원본 버전을 설명합니다.

원본과 같이 [AGPL-3.0](../../LICENSE) 라이선스를 따릅니다. [서드파티 라이선스](../../THIRD_PARTY_LICENSES.md)와 [보안](../../SECURITY.md)도 참고하세요.
