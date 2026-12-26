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
- **App para Android:** guarda tus ordenadores, escanea códigos QR, mira quién está en línea, responde a las confirmaciones de Windows, apaga y despierta tus ordenadores y actualiza tus ordenadores y la app.
- **Ver tu móvil (beta):** comparte la pantalla de un móvil Android y mírala en el navegador de otro dispositivo en la misma Wi-Fi o a través de Tailscale. Por ahora solo para ver y sin sonido.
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

Algunas funciones dependen de tu sistema y tu tarjeta gráfica.

Para despertar un ordenador se usa Wake-on-LAN. Funciona mejor desde la suspensión. Tras apagarlo, Wake-on-LAN debe estar activado en la BIOS del ordenador, y muchos solo se despiertan entonces por cable de red. Un Mac apagado no se puede despertar. Para despertar un ordenador desde otro lugar, debe haber otro ordenador con TailRemote encendido en su red.

## Decide quién puede hacer qué

Abre **Acceso** en TailRemote y elige qué pasa cuando se conecta alguien nuevo.

- **Control total:** puede usar el ordenador. Es el ajuste tras la instalación.
- **Solo ver:** puede ver y escuchar. El ratón, el teclado, el portapapeles, los archivos y los ajustes de pantalla están bloqueados.
- **Preguntar antes:** apruebas a cada espectador nuevo. Compara el número de la solicitud antes de aceptar. Las solicitudes caducan a los 90 segundos.

Los espectadores no pueden hacer clic ni escribir en las ventanas de TailRemote, ni siquiera con control total. El control total sí abarca el resto del ordenador, incluidos el terminal y el administrador de tareas. Elige **Solo ver** o **Preguntar antes** para las personas en las que no confíes del todo.

## Actualizaciones

TailRemote busca versiones nuevas en las publicaciones de este fork. La versión 2.6.6 y las anteriores todavía consultan el proyecto original, así que instala la 2.7.0 o una más nueva a mano una vez. En Arch Linux compilas el paquete tú mismo, así que no hay actualizaciones automáticas.

## Línea de comandos

```sh
tailremote status              # Mostrar la dirección, las pantallas y los dispositivos
tailremote start               # Iniciar el host (Linux: tailremote up)
tailremote stop                # Detener el host (Linux: systemctl --user stop tailremote-host.service)
tailremote wake <device>       # Despertar un ordenador en suspensión
```

## Compílalo tú mismo

Consulta [docs/DEVELOPMENT.md](../../docs/DEVELOPMENT.md) para el host, [hub/README.md](../../hub/README.md) para la ventana de escritorio y [tailrtc/README.md](../../tailrtc/README.md) para la conexión de vídeo.

## Créditos y licencia

TailRemote fue creado por [Lewis Orton](https://github.com/LewisOrton). Este fork lo mantiene [Mailo037](https://github.com/Mailo037) y no está afiliado al proyecto original ni a Tailscale Inc. Por favor, no informes de problemas de este fork al proyecto original.

Puedes encontrar los benchmarks, la web y las apps nativas originales en [tailremote.com](https://tailremote.com). Describen la versión original, no este fork.

Con licencia [AGPL-3.0](../../LICENSE), como el original. Consulta también las [licencias de terceros](../../THIRD_PARTY_LICENSES.md) y la [seguridad](../../SECURITY.md).
