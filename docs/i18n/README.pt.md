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
- **App para Android:** salve seus computadores, escaneie códigos QR, veja quem está online e se o seu celular está conectado ao Tailscale, responda às confirmações do Windows, desligue e acorde seus computadores e atualize seus computadores e o app.
- **Ver seu celular (beta):** compartilhe a tela de um celular Android e veja-a em outro dispositivo na mesma rede Wi-Fi ou pelo Tailscale. Clique em **Conectar** no celular na lista do seu PC com Windows, e o celular pede que você permita. Ative a acessibilidade do Android para controlar o celular. O Android 10 ou mais recente também pode compartilhar o som reproduzido.
- **Mapa de rede:** veja quais computadores salvos estão na mesma LAN que o celular ou este PC, no app para Android e no Hub de desktop.
- **Presença do celular (beta):** deixe seus PCs com Windows salvos mostrarem o celular na lista de dispositivos e no mapa de rede, e pedirem a tela dele com uma notificação enquanto o app está fechado.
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
- Lista, abre e atualiza seus computadores pelo terminal, também com agentes de IA
- Responde às confirmações do Windows (UAC) pelo visualizador ou por uma notificação nos seus outros computadores e no seu celular Android, inclusive a senha ou o PIN

Alguns recursos dependem do seu sistema e da sua placa de vídeo.

Clique duas vezes em um dispositivo para se conectar a ele. Se estiver desligado, o TailRemote o acorda primeiro e se conecta assim que ele ligar. Para apenas acordá-lo, use o menu dele.

Para acordar um computador, é usado o Wake-on-LAN. Funciona melhor a partir da suspensão. Depois de desligado, o Wake-on-LAN precisa estar ativado no BIOS do computador, e muitos só acordam então por cabo de rede. Um Mac desligado não pode ser acordado. Para acordar um computador de outro lugar, outro computador com TailRemote precisa estar ligado na rede dele.

## Os atalhos vão para o outro computador

No Windows, um computador que você abre pela janela do TailRemote também recebe Alt+Tab, a tecla Windows e os atalhos dela, Ctrl+Esc, Alt+F4 e Print Screen. Primeiro clique na tela dele. Para voltar a usá-los neste computador, clique em outra janela ou na barra de tarefas. Ctrl+Alt+Del e as teclas de volume sempre ficam neste computador. Os dois computadores precisam desta versão. Em uma aba do navegador, e no macOS e no Linux, isso só funciona em tela cheia no Chrome ou no Edge.

## Veja como seus dispositivos estão conectados

Em **Meus dispositivos**, o botão no canto superior direito alterna entre a lista e um mapa. O mapa mostra este computador, seus outros dispositivos e quanto tempo cada um leva para responder. Arraste os dispositivos para onde quiser, ou arraste o espaço vazio para girar o mapa inteiro. Clique em um dispositivo para se conectar a ele ou para mudar o nome e o ícone.

Se um dispositivo está com a **Rede direta** ativada e na mesma rede, o mapa mostra uma segunda linha para **LAN**. Clique em uma linha para preferir esse caminho para o dispositivo, ou clique no dispositivo e arraste o caminho para o topo. O TailRemote volta ao Tailscale quando o dispositivo não responde pela LAN. O Tailscale continua sendo o padrão porque criptografa tudo. Pela LAN, a página e o código de acesso são enviados sem criptografia, então prefira-a só em redes em que você confia. Ative **Automático** para deixar a escolha com o TailRemote: ele usa o caminho mais estável e rápido, e LAN só se for claramente mais rápido.

Se dois dos seus outros dispositivos estão na mesma rede, mas este computador não, o mapa também mostra as linhas **LAN** e **Tailscale** entre eles, com seus tempos. O caminho usado é contínuo. Os tempos vêm de um dos dois, que precisa ser um PC com Windows e esta versão.

## Acesse computadores sem Tailscale

Se um dos seus PCs com Windows tem na rede local um computador que não usa Tailscale, sua lista e o mapa também o mostram, com o PC por onde se chega a ele. Clique em **Conectar** e o PC intermediário repassa tudo. Você não precisa de outra conta nem de outro site.

- O computador sem Tailscale precisa ter **Rede direta** ativado. Na primeira vez, ele pede o código de acesso.
- O PC intermediário precisa estar ligado, ter esta versão e dar a você **Controle total**.
- Não quer vê-lo? Selecione-o no mapa e clique em **Ocultar**. **Mostrar**, abaixo dos dispositivos, traz ele de volta.

Imagem, som e comandos ficam criptografados em todo o caminho. A página e o código não são criptografados entre os dois computadores na rede local, então use isso só em redes confiáveis.

## Mantenha seus endereços em sigilo

A janela do TailRemote desfoca códigos QR e endereços. Clique em um para vê-lo, e clique de novo para ocultá-lo. Eles também são desfocados outra vez quando você abre outra página. O botão ao lado de **Copiar link** aumenta um código QR.

## Decida quem pode fazer o quê

Abra **Acesso** no TailRemote e escolha o que acontece quando alguém novo se conecta.

- **Controle total:** a pessoa pode usar o computador. É a configuração após a instalação.
- **Somente ver:** ela pode assistir e ouvir. Mouse, teclado, área de transferência, arquivos e configurações de tela ficam bloqueados.
- **Perguntar antes:** você aprova cada novo espectador. Compare o número da solicitação antes de aceitar. As solicitações expiram após 90 segundos.

Os espectadores não podem clicar nem digitar nas janelas do próprio TailRemote, mesmo com controle total. O controle total ainda abrange o resto do computador, inclusive o terminal e o gerenciador de tarefas. Escolha **Somente ver** ou **Perguntar antes** para pessoas em quem você não confia totalmente.

## Responda às confirmações do Windows de outro dispositivo

Quando o Windows pede confirmação, o TailRemote pode mostrá-la nos seus outros computadores e no seu celular Android. Você digita a senha ou o PIN ali, sem se conectar antes.

1. No PC que pergunta, abra **Notificações** e escolha os dispositivos que podem responder. Ative também o **Desbloqueio remoto**.
2. Nos outros computadores, abra **Notificações** e ative **Notificar neste PC**. No app para Android, abra **Requests** e ative o PC.

Seus computadores precisam do Tailscale para isso. O app para Android também funciona sem ele, na mesma rede Wi-Fi ou LAN de um PC com Windows: coloque o TailRemote no PC em **LAN / VPN**, escaneie o código QR com o app, abra **Requests** no app e depois permita o celular no PC em **Notificações**. O código QR contém a chave do PC, então ninguém mais na rede pode ler nem mudar suas respostas. Atualizar o PC pelo celular funciona do mesmo jeito.

Escolha apenas os seus próprios dispositivos: eles poderão aprovar alterações no PC inteiro. Permita uma confirmação apenas se foi você que a provocou.

## Atualizações

Abra **Ajustes → Sobre o TailRemote** no TailRemote para ver qual versão está neste computador e nos seus outros dispositivos, e para atualizá-los. O app para Android tem o mesmo em **Settings → About TailRemote**. No Windows, você pode ativar ali **Atualizar automaticamente**. Ele instala as atualizações quando ninguém está conectado. Se o TailRemote estiver instalado, ative também o **Desbloqueio remoto**, porque senão o Windows pede confirmação.

O TailRemote procura novas versões nos releases deste fork. A versão 2.6.6 e as anteriores ainda consultam o projeto original, então instale a 2.7.0 ou mais nova manualmente uma vez. No Arch Linux você mesmo compila o pacote, por isso não há atualizações automáticas.

## Linha de comando

`tailremote` funciona em qualquer terminal no Windows, macOS e Linux.

```sh
tailremote devices             # Lista seus computadores, quem está online e qual versão eles usam
tailremote info <device>       # Mostra versão, endereço e telas de um computador
tailremote connect <device>    # Abre a tela dele
tailremote ssh <device>        # Abre um terminal lá (adicione um comando para só executá-lo)
tailremote update --check      # Procura uma atualização (adicione um dispositivo para olhar lá)
tailremote update <device>     # Instala naquele dispositivo (sem nome: aqui)
tailremote wake <device>       # Acorda um computador em suspensão
tailremote status              # Mostra como o compartilhamento funciona neste computador
tailremote start               # Inicia o host (Linux: tailremote up)
tailremote stop                # Para o host
```

No Linux, pare o host com `systemctl --user stop tailremote-host.service`.

`<device>` é o nome mostrado por `tailremote devices`. Esses comandos encontram outros computadores pelo Tailscale.

`tailremote ssh` usa o programa `ssh` do seu sistema e suas chaves ou sua senha de sempre. O outro computador precisa aceitar SSH: **OpenSSH Server** no Windows, **Login Remoto** no macOS, um servidor SSH ou `tailscale set --ssh` no Linux.

**Para agentes de IA e scripts:** adicione `--json` a `devices`, `info`, `connect`, `update` ou `status`. A resposta tem os mesmos campos em todos os sistemas. O código de saída 0 significa feito, 1 falhou, 2 uso errado. [SKILL.md](../../SKILL.md) é um guia pronto para agentes.

## Créditos e licença

O TailRemote foi criado por [Lewis Orton](https://github.com/LewisOrton). Este fork é mantido por [Mailo037](https://github.com/Mailo037) e não tem ligação com o projeto original nem com a Tailscale Inc. Por favor, não relate problemas deste fork ao projeto original.

Você encontra os benchmarks, o site e os apps nativos originais em [tailremote.com](https://tailremote.com). Eles descrevem a versão original, não este fork.

Licenciado sob [AGPL-3.0](../../LICENSE), como o original. Veja também as [licenças de terceiros](../../THIRD_PARTY_LICENSES.md), a [segurança](../../SECURITY.md) e [como compilá-lo você mesmo](../../BUILD.md).
