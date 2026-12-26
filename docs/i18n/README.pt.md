<div align="center">

<br />

<img src="../assets/logo.png" width="88" height="88" alt="TailRemote" />

# TailRemote (fork)

**Veja e controle seu computador de qualquer navegador, pelo Tailscale ou pela sua rede local.**

Um fork não oficial do [TailRemote de Lewis Orton](https://github.com/LewisOrton/tailremote), com uma janela de desktop compartilhada, controle de acesso dos espectadores e um app para Android.

**[Baixar](https://github.com/Mailo037/tailremote/releases/latest)** &nbsp;·&nbsp; **[Registro de alterações](../../CHANGELOG.md)** &nbsp;·&nbsp; **[Projeto original](https://github.com/LewisOrton/tailremote)**

<sub>
<a href="../../README.md">English</a> · <a href="README.de.md">Deutsch</a> · <a href="README.fr.md">Français</a> · <a href="README.es.md">Español</a> · <b>Português</b> · <a href="README.ja.md">日本語</a> · <a href="README.ko.md">한국어</a> · <a href="README.zh-CN.md">简体中文</a> · <a href="README.zh-TW.md">繁體中文</a>
</sub>

</div>

<br />

Instale o TailRemote no computador que você quer controlar. Depois abra o link dele ou escaneie o código QR em outro computador, tablet ou celular. Imagem e som vão direto entre os dois aparelhos, sem conta do TailRemote e sem servidor na nuvem no meio.

## O que este fork acrescenta

Este fork começou a partir do TailRemote 2.4.0.

- **Uma única janela de desktop:** o Hub tem o mesmo design e o mesmo código no Windows, macOS e Linux.
- **Acesso dos espectadores:** escolha entre Controle total, Somente ver e Perguntar antes. Você pode alterar ou desconectar um espectador a qualquer momento.
- **App para Android:** salve seus computadores, escaneie códigos QR, veja quem está online, responda às confirmações do Windows, desligue e acorde seus computadores e atualize seus computadores e o app.
- **Ver seu celular (beta):** compartilhe a tela de um celular Android e veja-a no navegador de outro dispositivo na mesma rede Wi-Fi ou pelo Tailscale. Por enquanto, só para ver e sem som.
- **Novo design do visualizador:** cinza e preto tranquilos, com uma barra de ferramentas que você pode mover ou encaixar em qualquer borda.
- **Seus nomes e ícones de dispositivos:** escolha um nome, um ícone ou sua própria imagem para cada computador.

O núcleo rápido de vídeo, áudio e rede vem do projeto original.

## Download

Pegue os arquivos na [versão mais recente](https://github.com/Mailo037/tailremote/releases/latest).

| Sistema | Precisa de | Arquivo | Tamanho |
| :--- | :--- | :--- | ---: |
| **Windows** | Windows 10 ou 11 (x64) | `windows-x64-setup.exe`, ou o `.zip` portátil | 2,5 MB |
| **macOS** | macOS 13 ou mais recente, Apple Silicon | `macos-arm64.dmg` | 4,1 MB |
| **Linux** | Ubuntu 24.04+ ou Debian com Wayland (amd64, arm64) | `.deb` | 2,5 MB |
| **Android** (visualizador, compartilhamento de tela em beta) | Android 8 ou mais recente | `android.apk` | 0,6 MB |

Os tamanhos são da versão 2.11.0.

## Primeiros passos

1. **Instale o host** no computador que você quer controlar.
   - **Windows:** execute o arquivo de instalação.
   - **macOS:** arraste o TailRemote para Aplicativos e depois permita **Gravação de Tela** e **Acessibilidade**.
   - **Linux:** instale o `.deb` e execute `systemctl --user enable --now tailremote-host.service`. Veja em [linux/README.md](../../linux/README.md) os desktops compatíveis.
2. **Escolha uma conexão.**
   - **Tailscale:** ative os certificados HTTPS no [console de administração do Tailscale](https://login.tailscale.com/admin/dns). Os dois aparelhos precisam de acesso à sua tailnet.
   - **LAN / VPN:** coloque o TailRemote neste modo para a sua rede de casa, Headscale, NetBird, ZeroTier ou WireGuard.
3. **Conecte.** Abra o link mostrado no TailRemote ou escaneie o código QR. Qualquer navegador moderno funciona.

Se a conexão travar por causa de regras rígidas do Tailscale ou de um firewall, libere `tcp:7443` e `udp:*` do visualizador para o host.

## O que ele faz

- Transmite a tela com HEVC ou H.264 por hardware, a até 120 fps
- Toca o som do computador
- Compartilha a área de transferência e envia arquivos arrastando e soltando
- Controles de toque para celulares e tablets
- Adiciona telas virtuais, também para computadores sem monitor
- Suspende, desliga e acorda de novo seus outros computadores, pela janela de desktop e pelo app para Android
- Desbloqueia remotamente a tela de bloqueio no Windows e no macOS

Alguns recursos dependem do seu sistema e da sua placa de vídeo.

Para acordar um computador, é usado o Wake-on-LAN. Funciona melhor a partir da suspensão. Depois de desligado, o Wake-on-LAN precisa estar ativado no BIOS do computador, e muitos só acordam então por cabo de rede. Um Mac desligado não pode ser acordado. Para acordar um computador de outro lugar, outro computador com TailRemote precisa estar ligado na rede dele.

## Decida quem pode fazer o quê

Abra **Acesso** no TailRemote e escolha o que acontece quando alguém novo se conecta.

- **Controle total:** a pessoa pode usar o computador. É a configuração após a instalação.
- **Somente ver:** ela pode assistir e ouvir. Mouse, teclado, área de transferência, arquivos e configurações de tela ficam bloqueados.
- **Perguntar antes:** você aprova cada novo espectador. Compare o número da solicitação antes de aceitar. As solicitações expiram após 90 segundos.

Os espectadores não podem clicar nem digitar nas janelas do próprio TailRemote, mesmo com controle total. O controle total ainda abrange o resto do computador, inclusive o terminal e o gerenciador de tarefas. Escolha **Somente ver** ou **Perguntar antes** para pessoas em quem você não confia totalmente.

## Atualizações

O TailRemote procura novas versões nos releases deste fork. A versão 2.6.6 e as anteriores ainda consultam o projeto original, então instale a 2.7.0 ou mais nova manualmente uma vez. No Arch Linux você mesmo compila o pacote, por isso não há atualizações automáticas.

## Linha de comando

```sh
tailremote status              # Mostrar endereço, telas e dispositivos
tailremote start               # Iniciar o host (Linux: tailremote up)
tailremote stop                # Parar o host (Linux: systemctl --user stop tailremote-host.service)
tailremote wake <device>       # Acordar um computador em suspensão
```

## Compile você mesmo

Veja [docs/DEVELOPMENT.md](../../docs/DEVELOPMENT.md) para o host, [hub/README.md](../../hub/README.md) para a janela de desktop e [tailrtc/README.md](../../tailrtc/README.md) para a conexão de vídeo.

## Créditos e licença

O TailRemote foi criado por [Lewis Orton](https://github.com/LewisOrton). Este fork é mantido por [Mailo037](https://github.com/Mailo037) e não tem ligação com o projeto original nem com a Tailscale Inc. Por favor, não relate problemas deste fork ao projeto original.

Você encontra os benchmarks, o site e os apps nativos originais em [tailremote.com](https://tailremote.com). Eles descrevem a versão original, não este fork.

Licenciado sob [AGPL-3.0](../../LICENSE), como o original. Veja também as [licenças de terceiros](../../THIRD_PARTY_LICENSES.md) e a [segurança](../../SECURITY.md).
