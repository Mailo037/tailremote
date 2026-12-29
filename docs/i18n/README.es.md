<div align="center">

<br />

<img src="../assets/logo.png" width="88" height="88" alt="TailRemote" />

# TailRemote (fork)

**Ve y controla tu ordenador desde cualquier navegador, por Tailscale o por tu red local.**

Un fork no oficial de [TailRemote de Lewis Orton](https://github.com/LewisOrton/tailremote), con una ventana de escritorio compartida, control de acceso de los espectadores y una app para Android.

**[Descargar](https://github.com/Mailo037/tailremote/releases/latest)** &nbsp;·&nbsp; **[Registro de cambios](../../CHANGELOG.md)** &nbsp;·&nbsp; **[Proyecto original](https://github.com/LewisOrton/tailremote)**

<sub>
<a href="../../README.md">English</a> · <a href="README.de.md">Deutsch</a> · <a href="README.fr.md">Français</a> · <b>Español</b> · <a href="README.pt.md">Português</a> · <a href="README.ja.md">日本語</a> · <a href="README.ko.md">한국어</a> · <a href="README.zh-CN.md">简体中文</a> · <a href="README.zh-TW.md">繁體中文</a>
</sub>

</div>

<br />

Instala TailRemote en el ordenador que quieres controlar. Después abre su enlace o escanea su código QR en otro ordenador, tableta o teléfono. La imagen y el sonido van directamente entre los dos dispositivos, sin cuenta de TailRemote ni servidor en la nube de por medio.

## Qué añade este fork

Este fork partió de TailRemote 2.4.0.

- **Una sola ventana de escritorio:** el Hub tiene el mismo diseño y el mismo código en Windows, macOS y Linux.
- **Acceso de los espectadores:** elige entre Control total, Solo ver y Preguntar antes. Puedes cambiar o desconectar a un espectador en cualquier momento.
- **App para Android:** guarda tus ordenadores, escanea códigos QR, mira quién está en línea y si tu móvil está conectado a Tailscale, responde a las confirmaciones de Windows, apaga y despierta tus ordenadores y actualiza tus ordenadores y la app.
- **Ver tu móvil (beta):** comparte la pantalla de un móvil Android y mírala en otro dispositivo en la misma Wi-Fi o a través de Tailscale. Haz clic en **Conectar** junto al móvil en la lista de tu PC con Windows y el móvil te pedirá permiso. Puedes controlarlo tras activar la accesibilidad de Android. Desde Android 10 también se puede compartir el sonido reproducido.
- **Mapa de red:** mira qué ordenadores guardados están en la misma LAN que el móvil o este PC, en la app para Android y en el Hub de escritorio.
- **Presencia del móvil (beta):** deja que tus PC con Windows guardados muestren el móvil en su lista de dispositivos y en el mapa de red, y que pidan ver su pantalla con una notificación mientras la app está cerrada.
- **Nuevo diseño del visor:** gris y negro tranquilos, con una barra de herramientas que puedes mover o acoplar a cualquier borde.
- **Tus propios nombres e iconos:** elige un nombre, un icono o tu propia imagen para cada ordenador.

El núcleo rápido de vídeo, audio y red viene del proyecto original.

## Descarga

Descarga los archivos de la [última versión](https://github.com/Mailo037/tailremote/releases/latest).

| Sistema | Necesita | Archivo | Tamaño |
| :--- | :--- | :--- | ---: |
| **Windows** | Windows 10 u 11 (x64) | `windows-x64-setup.exe`, o el `.zip` portable | 2,5 MB |
| **macOS** | macOS 13 o posterior, Apple Silicon | `macos-arm64.dmg` | 4,1 MB |
| **Linux** | Ubuntu 24.04+ o Debian con Wayland (amd64, arm64) | `.deb` | 2,5 MB |
| **Android** (visor, pantalla compartida en beta) | Android 8 o posterior | `android.apk` | 0,6 MB |

Los tamaños son de la versión 2.11.0.

## Primeros pasos

1. **Instala el host** en el ordenador que quieres controlar.
   - **Windows:** ejecuta el archivo de instalación.
   - **macOS:** arrastra TailRemote a Aplicaciones y luego permite **Grabación de pantalla** y **Accesibilidad**.
   - **Linux:** instala el `.deb` y ejecuta `systemctl --user enable --now tailremote-host.service`. Consulta [linux/README.md](../../linux/README.md) para ver los escritorios compatibles.
2. **Elige una conexión.**
   - **Tailscale:** activa los certificados HTTPS en la [consola de administración de Tailscale](https://login.tailscale.com/admin/dns). Los dos dispositivos necesitan acceso a tu tailnet.
   - **LAN / VPN:** pon TailRemote en este modo para tu red de casa, Headscale, NetBird, ZeroTier o WireGuard.
3. **Conéctate.** Abre el enlace que muestra TailRemote o escanea el código QR. Sirve cualquier navegador moderno.

Si la conexión se queda colgada por reglas estrictas de Tailscale o un cortafuegos, permite `tcp:7443` y `udp:*` del visor al host.

## Qué puede hacer

- Transmitir la pantalla con HEVC o H.264 por hardware, hasta 120 fps
- Reproducir el sonido del ordenador
- Compartir el portapapeles y enviar archivos arrastrando y soltando
- Controles táctiles para teléfonos y tabletas
- Añadir pantallas virtuales, también para ordenadores sin monitor
- Suspender, apagar y volver a despertar tus otros ordenadores desde la ventana de escritorio y la app para Android
- Desbloquear a distancia la pantalla de bloqueo en Windows y macOS
- Listar, abrir y actualizar tus ordenadores desde el terminal, también con agentes de IA
- Responder a las confirmaciones de Windows (UAC) desde el visor o desde una notificación en tus otros ordenadores y tu móvil Android, incluida la contraseña o el PIN

Algunas funciones dependen de tu sistema y tu tarjeta gráfica.

Haz doble clic en un dispositivo para conectarte a él. Si está apagado, TailRemote lo despierta primero y se conecta en cuanto se enciende. Para solo despertarlo, usa su menú.

Para despertar un ordenador se usa Wake-on-LAN. Funciona mejor desde la suspensión. Tras apagarlo, Wake-on-LAN debe estar activado en la BIOS del ordenador, y muchos solo se despiertan entonces por cable de red. Un Mac apagado no se puede despertar. Para despertar un ordenador desde otro lugar, debe haber otro ordenador con TailRemote encendido en su red.

## Los atajos van al otro ordenador

En Windows, un ordenador que abres desde la ventana de TailRemote también recibe Alt+Tab, la tecla Windows y sus atajos, Ctrl+Esc, Alt+F4 e Impr Pant. Primero haz clic en su pantalla. Para volver a usarlos en este ordenador, haz clic en otra ventana o en la barra de tareas. Ctrl+Alt+Supr y las teclas de volumen siempre se quedan en este ordenador. Los dos ordenadores necesitan esta versión. En una pestaña del navegador, y en macOS y Linux, esto solo funciona en pantalla completa en Chrome o Edge.

## Mira cómo están conectados tus dispositivos

En **Mis dispositivos**, el botón de arriba a la derecha cambia entre la lista y un mapa. El mapa muestra este ordenador, tus otros dispositivos y cuánto tarda cada uno en responder. Arrastra los dispositivos adonde quieras, o arrastra el espacio vacío para girar todo el mapa. Haz clic en un dispositivo para conectarte a él o para cambiar su nombre e icono.

Si un dispositivo tiene **Red directa** activada y está en la misma red, el mapa muestra una segunda línea para **LAN**. Haz clic en una línea para preferir ese camino para el dispositivo, o haz clic en el dispositivo y arrastra el camino arriba del todo. TailRemote vuelve a Tailscale cuando el dispositivo no responde por LAN. Tailscale sigue siendo la opción por defecto porque lo cifra todo. Por LAN, la página y el código de acceso se envían sin cifrar, así que prefiérela solo en redes en las que confíes. Activa **Automático** para que TailRemote elija: usa la ruta más estable y rápida, y LAN solo si es claramente más rápida.

Si dos de tus otros dispositivos están en la misma red, pero este ordenador no, el mapa también muestra las líneas **LAN** y **Tailscale** entre ellos, con sus tiempos. La ruta que usan es continua. Los tiempos los da uno de los dos, que debe ser un PC con Windows y esta versión.

## Accede a ordenadores sin Tailscale

Si uno de tus PC con Windows tiene en su red local un ordenador que no usa Tailscale, tu lista y el mapa también lo muestran, junto con el PC por el que se llega. Haz clic en **Conectar** y el PC intermedio lo transmite todo. No necesitas otra cuenta ni otra web.

- El ordenador sin Tailscale debe tener activada la **Red directa**. La primera vez pide su código de acceso.
- El PC intermedio debe estar encendido, tener esta versión y darte **Control total**.
- ¿No quieres verlo? Selecciónalo en el mapa y haz clic en **Ocultar**. **Mostrar**, debajo de los dispositivos, lo recupera.

La imagen, el sonido y las entradas van cifrados todo el camino. La página y el código no van cifrados entre los dos ordenadores de la red local, así que úsalo solo en redes de confianza.

## Mantén tus direcciones en privado

La ventana de TailRemote difumina los códigos QR y las direcciones. Haz clic en uno para verlo, y vuelve a hacer clic para ocultarlo. También se difuminan de nuevo cuando abres otra página. El botón junto a **Copiar enlace** agranda un código QR.

## Decide quién puede hacer qué

Abre **Acceso** en TailRemote y elige qué pasa cuando se conecta alguien nuevo.

- **Control total:** puede usar el ordenador. Es el ajuste tras la instalación.
- **Solo ver:** puede ver y escuchar. El ratón, el teclado, el portapapeles, los archivos y los ajustes de pantalla están bloqueados.
- **Preguntar antes:** apruebas a cada espectador nuevo. Compara el número de la solicitud antes de aceptar. Las solicitudes caducan a los 90 segundos.

Los espectadores no pueden hacer clic ni escribir en las ventanas de TailRemote, ni siquiera con control total. El control total sí abarca el resto del ordenador, incluidos el terminal y el administrador de tareas. Elige **Solo ver** o **Preguntar antes** para las personas en las que no confíes del todo.

## Responde a las confirmaciones de Windows desde otro dispositivo

Cuando Windows pide confirmación, TailRemote puede mostrarla en tus otros ordenadores y en tu móvil Android. Escribes allí la contraseña o el PIN, sin conectarte antes.

1. En el PC que pregunta, abre **Notificaciones** y elige los dispositivos que pueden responder. Activa también **Desbloqueo remoto**.
2. En los otros ordenadores, abre **Notificaciones** y activa **Avisarme en este PC**. En la app para Android, abre **Requests** y activa el PC.

Tus ordenadores necesitan Tailscale para esto. La app para Android también funciona sin él, en la misma Wi-Fi o LAN que un PC con Windows: pon TailRemote en el PC en **LAN / VPN**, escanea el código QR con la app, abre **Requests** en la app y luego permite el móvil en el PC en **Notificaciones**. El código QR contiene la clave del PC, así que nadie más en la red puede leer ni cambiar tus respuestas. Actualizar el PC desde el móvil funciona igual.

Elige solo tus propios dispositivos: podrán aprobar cambios en todo el PC. Permite una confirmación solo si la has provocado tú.

## Actualizaciones

Abre **Ajustes → Acerca de TailRemote** en TailRemote para ver qué versión hay en este ordenador y en tus otros dispositivos, y para actualizarlos. La app para Android tiene lo mismo en **Settings → About TailRemote**. En Windows puedes activar allí **Actualizar automáticamente**. Instala las actualizaciones cuando no hay nadie conectado. Si TailRemote está instalado, activa también **Desbloqueo remoto**, porque si no Windows pide confirmación.

TailRemote busca versiones nuevas en las publicaciones de este fork. La versión 2.6.6 y las anteriores todavía consultan el proyecto original, así que instala la 2.7.0 o una más nueva a mano una vez. En Arch Linux compilas el paquete tú mismo, así que no hay actualizaciones automáticas.

## Línea de comandos

`tailremote` funciona en cualquier terminal en Windows, macOS y Linux.

```sh
tailremote devices             # Lista tus ordenadores, quién está en línea y qué versión tienen
tailremote info <device>       # Muestra versión, dirección y pantallas de un ordenador
tailremote connect <device>    # Abre su pantalla
tailremote ssh <device>        # Abre un terminal allí (añade un comando para solo ejecutarlo)
tailremote update --check      # Busca una actualización (añade un dispositivo para mirar allí)
tailremote update <device>     # La instala en ese dispositivo (sin nombre: aquí)
tailremote wake <device>       # Despierta un ordenador en suspensión
tailremote status              # Muestra cómo funciona el uso compartido en este ordenador
tailremote start               # Inicia el host (Linux: tailremote up)
tailremote stop                # Detiene el host
```

En Linux, detén el host con `systemctl --user stop tailremote-host.service`.

`<device>` es el nombre que muestra `tailremote devices`. Estos comandos encuentran otros ordenadores por Tailscale.

`tailremote ssh` usa el programa `ssh` de tu sistema y tus claves o tu contraseña de siempre. El otro ordenador debe aceptar SSH: **OpenSSH Server** en Windows, **Sesión remota** en macOS, un servidor SSH o `tailscale set --ssh` en Linux.

**Para agentes de IA y scripts:** añade `--json` a `devices`, `info`, `connect`, `update` o `status`. La respuesta tiene los mismos campos en todos los sistemas. El código de salida 0 significa hecho, 1 fallo, 2 uso incorrecto. [SKILL.md](../../SKILL.md) es una guía lista para agentes.

## Créditos y licencia

TailRemote fue creado por [Lewis Orton](https://github.com/LewisOrton). Este fork lo mantiene [Mailo037](https://github.com/Mailo037) y no está afiliado al proyecto original ni a Tailscale Inc. Por favor, no informes de problemas de este fork al proyecto original.

Puedes encontrar los benchmarks, la web y las apps nativas originales en [tailremote.com](https://tailremote.com). Describen la versión original, no este fork.

Con licencia [AGPL-3.0](../../LICENSE), como el original. Consulta también las [licencias de terceros](../../THIRD_PARTY_LICENSES.md), la [seguridad](../../SECURITY.md) y [cómo compilarlo tú mismo](../../BUILD.md).
