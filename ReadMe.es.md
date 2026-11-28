<div align="center">

# Julve CFW

**Custom Firmware para Flipper Zero basado en [Momentum Firmware](https://github.com/Next-Flip/Momentum-Firmware)**

[![Build Status](https://img.shields.io/github/actions/workflow/status/DonJulve/Julve-Firmware/build.yml?branch=dev&label=Build)](https://github.com/DonJulve/Julve-Firmware/actions)
[![Latest Release](https://img.shields.io/github/v/release/DonJulve/Julve-Firmware?label=Release)](https://github.com/DonJulve/Julve-Firmware/releases/latest)
[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](LICENSE)

**Idioma:** [English](ReadMe.md) | **Español** | [Descargar](https://github.com/DonJulve/Julve-Firmware/releases/latest)

</div>

---

**Julve CFW** es un custom firmware basado en **[Momentum Firmware](https://github.com/Next-Flip/Momentum-Firmware)** (y sobre la base del firmware oficial de Flipper Devices y Unleashed), personalizado y ampliado con mejoras pensadas para ofrecer modo consola/arcade discreto, personalización visual retro, perfiles completos independientes y utilidades del sistema desde el propio dispositivo.

---

### Novedades y funciones exclusivas de Julve CFW

#### Interfaz, Estilos y Barra de Estado
- **Menu Style `Julve` (Cartuchos NES):** nuevo estilo de menú principal con cabecera HUD invertida (modo activo, hora y `%` de batería), cartucho central estilo NES con estrías laterales, etiqueta centrada, flecha de inserción y conector con pines, además de mini-cartuchos laterales `<` `>`.
- **Menu Style `Julve Classic`:** variante clásica adaptada para el selector de estilos.
- **Battery Icon `Julve`:** medidor vertical de batería de 5 niveles con porcentaje y estado de carga invertido.
- **Mode Badge:** indicador compacto en la barra de estado (`A` = Arcade, `G` = Games Only, `K` = Kid Mode).
- **Boot Chime & LED:** melodía chiptune y destello LED al arranque normal del Flipper (respeta automáticamente *Stealth Mode*).
- **Idle Screensaver:** salvapantallas de reloj minimalista en negro tras un tiempo configurable de inactividad (`OFF`, `30s`, `60s`, `2m`, `5m`) con fecha, batería y desplazamiento sutil; despierta al instante con cualquier botón.

#### Perfiles completos (`Normal` / `Arcade`)
- **Pensado para pasar desapercibido:** el **Modo Arcade** está diseñado para que tu Flipper Zero **parezca una simple mini consola portátil retro** en público o delante de otras personas, ocultando las herramientas RF/hacking tras una interfaz de juegos con cartuchos NES y manteniendo intacta toda tu configuración habitual en el perfil **Normal**.
- Alterna en 1 clic desde **Julve CFW Settings -> CFW Profile**.
- **Cada perfil guarda sus propios ajustes completos** en `/ext/julve_profiles/` (interfaz, estilo de menú, volumen, brillo, vibración, LEDs, Desktop, atajos/keybinds, ajustes de batería/energía, RGB backlight y Mainmenu) y los restaura automáticamente al cambiar de modo.

#### Modo Consola y Gestor de Juegos (`Games Menu`)
- **Orden alfabético real `A -> Z`** en el menú de juegos.
- **Soporte recursivo de subcarpetas** (hasta 3 niveles de profundidad dentro de `/ext/apps/Games/`).
- **Gestión avanzada en `Interface -> Mainmenu`:**
  - **Add Game** con rutas relativas y detección de duplicados.
  - **Rename Game** (sintaxis `ruta|Nombre` en `games_menu.txt`; dejar vacío vuelve al nombre original).
  - **Toggle Favorite `[*]`** para destacar juegos favoritos.
  - **Diálogos de confirmación (`DialogEx`)** antes de ejecutar **Add All Games (A-Z)** o **Delete All Games**.
  - Regeneración automática A-Z si `games_menu.txt` no existe.
- **Atajos rápidos con el D-Pad:** al abrir empieza en el primer juego de la lista (sin cargar el último por defecto):
  - **Flecha Arriba:** selecciona un juego aleatorio sin abrirlo.
  - **Flecha Abajo:** selecciona el último juego jugado (`.last_game.txt`) sin abrirlo.
- **Arcade Play Timer:** límite de tiempo configurable por partida (`OFF`, `5m`, `10m`, `15m`, `30m`, `60m`) para apps/juegos externos; al agotarse vibra, parpadea en rojo, cierra la app y muestra `Play Time Over!`.

#### Seguridad, Diagnóstico y Backup
- **Kid / Guest Mode con PIN obligatorio:** fuerza el menú solo juegos, bloquea Archive, Settings y aplicaciones fuera de `/ext/apps/Games/`, y protege `Julve CFW Settings` con el PIN del Flipper. Si intentas activarlo sin tener un PIN configurado, te pide crear uno (4-10 direcciones con el D-Pad) en ese mismo momento.
- **System Pulse (`Misc -> System Pulse`):** telemetría en vivo cada segundo (batería `%`, voltaje, corriente `mA`, temperatura `°C`, RAM heap libre/total, espacio libre en SD, uptime y modo activo).
- **CFW Backup / Restore (`Misc -> CFW Backup / Restore`):** copia de seguridad y restauración completa en `/ext/julve_backup/` que incluye toda la configuración activa, `games_menu.txt`, `favorites.txt`, ajustes Sub-GHz **y ambos perfiles (`normal` y `arcade`)**.

---

### Instalación (para usuarios)

1. **Con qFlipper (recomendado):**
   - Descarga el paquete `flipper-z-f7-update-*.tgz` desde [Releases](https://github.com/DonJulve/Julve-Firmware/releases/latest) (o desde los artefactos de GitHub Actions).
   - Abre **qFlipper** con tu Flipper conectado por USB.
   - Pulsa **Install from file**, selecciona el `.tgz` y espera a que termine la actualización.

2. **Desde la tarjeta SD (`.zip`):**
   - Descomprime el archivo `flipper-z-f7-update-*.zip` dentro de `SD/update/`.
   - En el Flipper abre el gestor de archivos (Flecha Abajo), entra en `update/<carpeta>` y ejecuta **`Update`**.

---

### Compilar desde el código fuente

Requisitos previos: `git`, `python3` y herramientas estándar de compilación (`fbt` descarga automáticamente su propio toolchain).

```bash
# 1. Clonar el repositorio CON sus submódulos
git clone --recursive --jobs 8 https://github.com/DonJulve/Julve-Firmware.git
cd Julve-Firmware

# 2. Compilar el paquete completo de actualización (.tgz en dist/)
./fbt updater_package

# O flashear directamente por USB (con qFlipper cerrado)
./fbt flash_usb_full

# O compilar/lanzar una app concreta (por ejemplo Julve CFW Settings)
./fbt launch APPSRC=julve_app
```

*(Si clonaste sin `--recursive`, ejecuta antes: `git submodule update --init --recursive`)*

---

### Créditos y Licencia

- Basado en **[Momentum Firmware](https://github.com/Next-Flip/Momentum-Firmware)** de Next-Flip.
- Construido sobre **[Flipper Zero Official Firmware](https://github.com/flipperdevices/flipperzero-firmware)** y **[Unleashed Firmware](https://github.com/DarkFlippers/unleashed-firmware)**.
- Licenciado bajo **GNU General Public License v3.0 (GPLv3)** — ver [LICENSE](LICENSE).
