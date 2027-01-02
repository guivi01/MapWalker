# MapWalker 1.9.27

[English](README.md) · **Español**

**[Descargar MapWalker para Windows x64 (.msi)](https://github.com/guivi01/MapWalker/releases/download/v1.9.27/MapWalker-1.9.27-x64.msi)** | [Notas de la versión](https://github.com/guivi01/MapWalker/releases/tag/v1.9.27)

> Los botones y mensajes del juego aparecen aquí en inglés para que puedas reconocerlos en pantalla. Antes de ejecutar los comandos, sustituye las rutas, direcciones y nombres de ejemplo cuando se indique. Las guías complementarias enlazadas están en inglés.

En MapWalker puedes recorrer lugares reales a pie o en vehículo, quedar con amigos, seguir hablando con ellos mientras juegas a otros juegos de PC y empezar una partida de Zombie Survival. Puedes modificar el juego con tu asistente de IA favorito aunque nunca hayas programado. **Empieza con un cambio pequeño en tu propio PC.** Para eso no necesitas una web, una cuenta en la nube, una clave de API ni un servidor público.

| Quiero… | Empieza por aquí |
| --- | --- |
| Jugar con una copia que ya tengo | [Primer paseo](#primer-paseo) · [Controles](#jugar-a-mapwalker) · [Vehículos](#vehículos-en-la-sala) · [Steam y Battle.net](#juegos-de-steam-y-battlenet-instalados-en-windows) |
| Crear un personaje | [Kit de creación y Blender](#personajes-personalizados-con-blender). Puedes saltarte las herramientas de programación. |
| Modificar el juego con mi IA favorita | [Conseguir el proyecto](#cómo-conseguir-el-proyecto) → [Dar instrucciones a la IA](#cómo-dar-instrucciones-a-tu-ia) → [Compilar y probar](#compilar-y-probar) → [Primer cambio](#tu-primer-cambio) |
| Resolver un problema | [Solución de problemas](#solución-de-problemas) · [Guardar o deshacer cambios](#guardar-o-deshacer-cambios) |
| Trabajar en el multijugador | [Probar en un PC](#probar-el-multijugador-en-un-pc) · [Cómo funciona](#cómo-funciona-el-multijugador) · [Montar un servidor público](#montar-el-servidor-en-linux) |
| Compartir mi propia versión | [Licencia](#licencia) · [Preparar una versión propia](#preparar-una-versión-propia) · [Publicar para Windows](#compilar-y-publicar-el-cliente-de-windows) |
| Entender el juego | [Mapa del proyecto](#mapa-del-proyecto) · [Mapas](#cargar-un-mapa) · [Tiempo atmosférico](#tiempo-atmosférico-en-directo) · [Supervivencia](#sobrevivir-a-los-encuentros) · [Gráficos y fuentes de datos](#datos-de-los-mapas) |

## Primer paseo

Si tienes un instalador de MapWalker para Windows de una fuente de confianza (un archivo `.msi`), ábrelo, sigue las instrucciones y busca **MapWalker** en Inicio. Si descargaste el código fuente, tienes el proyecto editable. Para convertirlo en un programa que puedas ejecutar, [sigue estos pasos](#cómo-conseguir-el-proyecto).

Al iniciarse, MapWalker busca actualizaciones, carga tu ubicación inicial y trata de entrar en una plaza pública. **El micrófono está abierto de forma predeterminada.** Si lo prefieres, siléncialo antes de entrar y pulsa **F8** para elegir **Muted** (silenciado) o **Hold T to talk** (mantén pulsada T para hablar). Los jugadores cercanos pueden oírte. El servidor recibe las coordenadas del mapa y el personaje que compartas. Para las pruebas, elige un lugar público conocido.

- Muévete con **W A S D**, corre con **Mayús** y cambia de cámara con **V**. Pulsa **L** para abrir la biblioteca, **Locations** para viajar o **MWGames → Zombie Survival → Play solo** para jugar a supervivencia en solitario. **Esc** vuelve atrás en los menús. Cierra la ventana para salir.
- Pulsa **Esc** mientras se carga el mapa inicial para explorar el distrito sin conexión. Así omites la carga del mapa, aunque el juego todavía puede hacer otras solicitudes de red. Para una primera prueba controlada, usa la [vista previa local](#vista-previa-local).
- Si tus amigos usan otro servidor, ve a **L → Server → Save & join**. Antes de cambiar, consulta [cómo afecta a las actualizaciones](#actualizaciones-de-windows).

## Cómo conseguir el proyecto

**¿Ya tienes la carpeta del proyecto?** Abre la que contiene `CMakeLists.txt`, `main.cpp`, `assets` y `server`. Esta es la **raíz del proyecto**, desde donde ejecutarás los comandos de esta guía. Conserva el trabajo pendiente. Antes de editar, revisa `git status --short` con tu asistente.

**¿Empiezas desde GitHub?** Un repositorio contiene el proyecto y su historial de cambios. Un *fork* es tu propia copia en GitHub. Un clon es una copia de trabajo en tu ordenador.

1. Abre la página del proyecto que te han enviado. Si quieres publicar tus cambios más adelante, pulsa **Fork** y abre tu copia. Para experimentar en tu PC puedes clonar el original.
2. Instala [Git para Windows](https://git-scm.com/downloads/win). En la página del repositorio elegido, pulsa **Code → HTTPS** y copia la dirección. En el Explorador de archivos abre la carpeta donde guardas tus proyectos, haz clic derecho dentro de ella y elige **Abrir en Terminal**. Usa PowerShell, la aplicación de Windows donde puedes escribir comandos. Ejecuta estas líneas de una en una.

```powershell
$repo = Read-Host 'Paste the HTTPS address from Code and press Enter'
git clone $repo MapWalker
Set-Location MapWalker
Get-ChildItem -Name
git status --short
```

3. Busca `CMakeLists.txt`, `AGENTS.md`, `distribution.h`, `vehicle.cpp`, `creator_kit.cpp` y `assets/AGENT.md`. Si faltan archivos, comprueba la rama seleccionada y si el autor ha compartido sus últimos cambios. Es normal que `git status --short` no muestre nada justo después de clonar.
4. Abre esa misma carpeta en tu editor o aplicación de programación con IA. Cuando vuelvas a abrir PowerShell, hazlo en esa carpeta. `Get-Location` te indica dónde estás. También puedes descargar un ZIP y elegir **Extraer todo**, pero no tendrás el historial de Git. Guarda una copia intacta o usa un clon para seguir los pasos de Git.

## Cómo dar instrucciones a tu IA

Puedes usar cualquier proveedor que lea texto y te ayude con C++ y Python. El juego no necesita una cuenta de IA ni una clave de API para desarrollarlo. El modelo opcional que analiza el paisaje se ejecuta en tu PC. Tu asistente de programación es una herramienta independiente.

- **Un asistente con acceso a la carpeta** puede examinar y editar archivos y, a veces, ejecutar comandos. Abre solo este proyecto y pídele que explique los cambios antes de aplicarlos.
- **Un asistente que solo funciona por chat** necesita que le des contexto. Empieza con [AGENTS.md](AGENTS.md), la sección correspondiente de esta guía y los archivos del [mapa del proyecto](#mapa-del-proyecto). Pide un cambio cada vez, con el nombre del archivo, el texto exacto que debes buscar y su sustitución. Guarda, ejecuta la prueba y copia el primer error en el chat. Un entorno Linux en la nube no puede comprobar cómo se ve ni cómo suena el juego en tu PC con Windows.
- **Mantén tus datos privados en tu equipo.** Comparte solo los archivos necesarios. Excluye `.env`, `*.key`, `installer/secrets.*`, credenciales, invitaciones, conversaciones privadas, `maps/`, `build/` y personajes personales. Revisa si las capturas y los registros muestran direcciones, nombres de usuario o ubicaciones. Que Git ignore un archivo no impide que el asistente lo lea.

Copia lo siguiente en un chat nuevo y sustituye el texto entre corchetes.

> Estoy aprendiendo a programar. Ayúdame a modificar MapWalker en Windows. Quiero que [qué debería ver o hacer el jugador]. Sabré que funciona cuando [dos resultados observables]. Conserva [comportamiento actual].
>
> Lee README.es.md y el archivo AGENTS.md de la raíz. Si no puedes acceder a ellos, pídeme los fragmentos pertinentes. Comprueba primero la carpeta actual, el estado de Git y las herramientas instaladas. Explícame en lenguaje sencillo cómo funciona ahora y qué archivos lo controlan. Propón un plan breve y respeta mis otros cambios. Comprueba que la versión inicial funciona y haz el cambio mínimo que cumpla el objetivo.
>
> Indícame en qué ventana ejecutar cada comando, qué hace y cómo reconocer que ha funcionado. Si puedes, compila el juego y ejecuta las pruebas pertinentes. Distingue las que hiciste de las que me quedan por hacer. Sin mi permiso expreso, no subas archivos, gastes dinero, modifiques servidores en uso, hagas commits, envíes cambios, crees etiquetas ni publiques versiones. Termina con un resumen que pueda pasar a otro asistente.

## Compilar y probar

**Compilar** significa convertir los archivos editables de C++ en `MapWalker.exe`. **CMake** organiza el trabajo, el **compilador** traduce el código y **vcpkg** instala las bibliotecas que necesita el juego. Esta guía está pensada para **Windows de 64 bits con procesador Intel o AMD**. Conserva las herramientas para futuras compilaciones. Blender, Docker y las herramientas del instalador pueden esperar.

### Instalar las herramientas una sola vez

1. Instala [Visual Studio](https://visualstudio.microsoft.com/downloads/) o sus herramientas de compilación (Build Tools). En Visual Studio Installer selecciona **Desarrollo para el escritorio con C++**, incluidas las herramientas MSVC x64/x86, un SDK de Windows y las herramientas de CMake para C++. Visual Studio Code por sí solo es un editor. El proyecto usa C++17 y CMake 3.20 o posterior.
2. Instala [PowerShell 7](https://learn.microsoft.com/powershell/scripting/install/installing-powershell-on-windows), [CMake](https://cmake.org/download/) si lo necesitas y [Python 3](https://www.python.org/downloads/windows/) para las pruebas y el servidor local. Cuando los instaladores lo ofrezcan, añade los programas a PATH para que la terminal pueda encontrarlos. Abre una ventana **nueva** de PowerShell en la raíz del proyecto.
3. Ejecuta estas comprobaciones. Deberías ver la versión de cada programa. Si funciona `py -3 --version` en lugar de `python --version`, sustituye `python` por `py -3` en los comandos de Windows.

```powershell
git --version
cmake --version
ctest --version
python --version
Test-Path .\CMakeLists.txt
```

La última línea debería devolver `True`. Continúa en la misma ventana. **Detente ante el primer error.** La instalación inicial necesita internet y puede tardar. En los ejemplos usamos una carpeta llamada `mw-deps` en tu carpeta personal de Windows, fuera del repositorio.

```powershell
$deps = "$HOME/mw-deps"
New-Item -ItemType Directory -Force -Path $deps
git clone https://github.com/microsoft/vcpkg.git "$deps/vcpkg"
& "$deps/vcpkg/bootstrap-vcpkg.bat"
& "$deps/vcpkg/vcpkg.exe" install curl:x64-windows libpng:x64-windows libjpeg-turbo:x64-windows boost-property-tree:x64-windows pugixml:x64-windows
```

Si ya tienes [vcpkg](https://learn.microsoft.com/en-us/vcpkg/get_started/get-started-msbuild), ajusta las rutas para reutilizarlo. Usa los paquetes dinámicos `x64-windows`. El juego requiere libjpeg-turbo 3 con TurboJPEG. Conserva la carpeta de vcpkg donde está después de instalarlo.

Descarga **raylib-6.0_win64_msvc16.zip** desde los [archivos de la versión 6.0 de raylib](https://github.com/raysan5/raylib/releases/tag/6.0). Descomprímelo en `mw-deps`. Las tres comprobaciones siguientes deben devolver `True`. Si hay dos carpetas de raylib anidadas, en ambos bloques asigna a `$ray` la que contiene directamente `include` y `lib`.

```powershell
$ray = "$deps/raylib-6.0_win64_msvc16"
Test-Path "$deps/vcpkg/scripts/buildsystems/vcpkg.cmake"
Test-Path "$ray/include/raylib.h"
Test-Path "$ray/lib/raylib.lib"
```

### Crear la primera versión jugable

En un **proyecto nuevo**, empieza con la clasificación local de imágenes desactivada para evitar descargar el modelo adicional. El juego conserva el paisaje generado y los elementos del mapa. Si ya tienes una carpeta `build` configurada, [usa la configuración existente](#volver-a-compilar-después-de-editar) salvo que quieras cambiarla.

```powershell
$deps = "$HOME/mw-deps"
$ray = "$deps/raylib-6.0_win64_msvc16"
cmake -S . -B build -A x64 "-DCMAKE_TOOLCHAIN_FILE=$deps/vcpkg/scripts/buildsystems/vcpkg.cmake" "-DCMAKE_PREFIX_PATH=$ray" -DVCPKG_TARGET_TRIPLET=x64-windows -DMAPWALKER_VISION=OFF
```

Busca el mensaje `Build files have been written to`. Ya está todo preparado. Ejecuta el bloque siguiente para crear y probar el programa.

### Volver a compilar después de editar

Cierra primero la copia de desarrollo del juego. Ejecuta este bloque desde la raíz después de cada cambio en C++.

```powershell
cmake --build build --config Release --target MapWalker
ctest --test-dir build -C Release --output-on-failure
Test-Path .\build\Release\MapWalker.exe
```

Deberías ver `100% tests passed` y `True`. Si falla la compilación, puede seguir ahí el ejecutable anterior. Prueba el cambio solo tras compilar correctamente. Mantén el ejecutable junto a sus DLL, modelos y kit de creación.

### Vista previa local

Una **prueba rápida** abre una vista previa automática y guarda imágenes. Usa una carpeta aparte para no sobrescribir las tuyas. La vista previa de los menús necesita gráficos operativos y omite la sala pública y la comprobación de actualizaciones habituales.

```powershell
$game = (Resolve-Path .\build\Release\MapWalker.exe).Path
New-Item -ItemType Directory -Force -Path .\build\preview
Push-Location .\build\preview
try { & $game --smoke menus-small } finally { Pop-Location }
Get-ChildItem .\build\preview\*.png
```

Abre `build/preview/library.png` y `server.png`. El menú más pequeño debería leerse bien a 800 × 600. Para jugar con la versión de desarrollo ejecuta `.\build\Release\MapWalker.exe` desde la raíz. El acceso directo de Inicio abre la copia instalada. Elige **Later** si aparece una actualización durante las pruebas. Para que el multijugador y las actualizaciones se queden en tu PC, [inicia primero un servidor local](#probar-el-multijugador-en-un-pc). Las solicitudes de mapas reales, meteorología e imágenes son independientes.

Para compilar con todos los detalles del paisaje y crear el paquete MSI en Windows, ejecuta `cmake -S . -B build -DMAPWALKER_VISION=ON` tras la configuración inicial. Vuelve a compilar y a probar. Consulta [visión local](#compilar-con-visión-local) para las descargas y opciones sin conexión. En otros sistemas de escritorio con las dependencias instaladas puedes probar `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release` y `cmake --build build`. Hemos probado el procedimiento en Windows x64.

## Tu primer cambio

Elige un cambio que se aprecie en una captura. En un clon limpio, ejecuta `git switch -c clearer-server-button` para crear una **rama**, una línea de trabajo con nombre que puedes comparar con el original. Si ya tienes cambios, pide al asistente que los identifique primero. Al crear una rama, esos cambios te acompañan.

> En la biblioteca, cambia el texto del botón «Server» a «Game server». Conserva su posición, lo que ocurre al pulsarlo, la dirección guardada, la conexión y los demás textos. Busca el botón en RoomMenu dentro de main.cpp. Enséñame la diferencia propuesta. Después de aplicarla, vuelve a compilar, ejecuta CTest y captura la vista previa menus-small. Comprueba a 800 × 600 que el texto cabe y que los botones vecinos se leen bien. Explícame cómo deshacer solo este cambio.

1. Compara `library.png` antes y después. Guarda la primera imagen con otro nombre. El nuevo texto debe caber en el mismo botón.
2. Abre el juego que acabas de compilar. Pulsa **L**, abre el botón renombrado y pulsa **Esc**. Comprueba que vuelves a la biblioteca y que el servidor sigue siendo el mismo. Una captura por sí sola no comprueba qué ocurre al pulsar.
3. Ejecuta `git diff -- main.cpp`. Solo debería haber cambiado una etiqueta. Pregunta por cualquier otra diferencia antes de aceptarla. Como es un ejercicio, puedes restaurar el texto original y volver a compilar.

Para comunicar un fallo, da al asistente los datos necesarios para reproducirlo.

> Ejecuté [copia instalada o de build/Release, versión] en [versión de Windows]. Empecé en [sin conexión, sala pública, privada o supervivencia] e hice [pasos exactos]. Esperaba [resultado] y vi [resultado real]. Ocurrió [frecuencia] con la cámara [vista]. Adjunto el primer error o una captura recortada. Reproduce el problema en local, explica la causa y añade una prueba para detectarlo. Conserva los demás modos.

## Mapa del proyecto

[AGENTS.md](AGENTS.md) explica cómo modificar el juego conservando su funcionamiento. [assets/AGENT.md](assets/AGENT.md) es otra guía para creadores que usan Blender. Dale a la IA la que corresponda. Un archivo `.cpp` suele contener la implementación. Un `.h` declara elementos compartidos y a veces también incluye código. `main.cpp` conecta las partes.

| Qué quieres cambiar | Dónde empezar | Qué comprobar después |
| --- | --- | --- |
| Menús, atajos y preferencias | [main.cpp](main.cpp), [menu_ui.h](menu_ui.h), [survivor_picker.h](survivor_picker.h) | Pantalla pequeña, ratón, teclado, volver, Esc y reinicio |
| Viajes, carga de mapas, pendientes y edificios | [world.cpp](world.cpp), [streaming.cpp](streaming.cpp), [terrain.cpp](terrain.cpp), [architecture.cpp](architecture.cpp) | `python test_download.py build/Release/MapWalker.exe` y cruzar el límite de una sección en ambos sentidos y con ambas cámaras |
| Tiempo, nieve, iluminación y paisaje | [weather.cpp](weather.cpp), [lighting.cpp](lighting.cpp), [vision.cpp](vision.cpp), [facades.cpp](facades.cpp) | `--smoke snow`, `--check-lighting` y [pruebas gráficas](#pruebas-de-gráficos-y-rendimiento) |
| Conducción, motos y movimiento del jugador | [vehicle.cpp](vehicle.cpp), [character.cpp](character.cpp), [main.cpp](main.cpp) | `--smoke vehicles`, subir y bajar de ambos vehículos y comprobar qué ve otro jugador |
| Importar y compartir personajes de Blender | [creator_kit.cpp](creator_kit.cpp), [export_character.py](assets/export_character.py), [character.cpp](character.cpp) | [Exportar e importar](#personajes-personalizados-con-blender), cancelar, confirmar, reiniciar y probar una incorporación tardía |
| Salas, voz y grupos | [online.cpp](online.cpp), [voice.cpp](voice.cpp), [relay.cpp](relay.cpp), [relay.py](server/relay.py) | [Multijugador local](#probar-el-multijugador-en-un-pc), silenciar, viajar y regresar de supervivencia |
| Biblioteca, Steam y Battle.net | [game_library.h](game_library.h), [steam_library.cpp](steam_library.cpp), [steam_menu.h](steam_menu.h) | `--check-games` y `python assets/test_steam.py build/Release/MapWalker.exe`. Prueba el inicio por separado con un juego que tengas. |
| Supervivencia, enemigos y equipo | [encounter.cpp](encounter.cpp), [zombies.cpp](zombies.cpp), [online.cpp](online.cpp) | Partida en solitario y cooperativa, objetos compartidos, oleadas y vuelta a la sala sin combate |
| Compilación, servidor predeterminado y actualizaciones | [CMakeLists.txt](CMakeLists.txt), [distribution.h](distribution.h), [update.cpp](update.cpp), [instalador](installer/README.md) | Volver a compilar, comprobar [las actualizaciones firmadas](#preparar-una-versión-propia) y probar una instalación limpia por separado |

Las opciones con `--` van después del nombre del programa, por ejemplo `.\build\Release\MapWalker.exe --check-games`. Usa la carpeta de vista previa para comandos que generen imágenes. La prueba de descarga de mapas simula respuestas 404, 503 y 504 a propósito. Consulta `$LASTEXITCODE` justo después. Cero indica que la prueba se completó correctamente.

## Probar el multijugador en un PC

El **cliente** es el juego que se ejecuta en cada ordenador. El **servidor de retransmisión** (*relay*) es un programa pequeño que intercambia mensajes entre los clientes. El juego del anfitrión simula la partida de supervivencia. El servidor no necesita gráficos ni una colección de mapas. Puedes probarlo con dos ventanas de PowerShell en la raíz del proyecto, Python 3.12 y su biblioteca estándar.

**Ventana 1.** Comprueba el servidor y arráncalo. Espera a ver `OK` y un mensaje que indique que está a la escucha. Deja la ventana abierta.

```powershell
python -B server/test_relay.py
python -B server/relay.py
```

**Ventana 2.** Comprueba el cliente. La dirección `127.0.0.1` se refiere exclusivamente a este ordenador. El puerto `8787` identifica el programa que escucha. Esta es la única dirección donde MapWalker acepta HTTP sin cifrar.

```powershell
.\build\Release\MapWalker.exe --test-online
$LASTEXITCODE
```

Busca las comprobaciones marcadas como `passed` y un `0` al final. Para incluir un modelo personalizado, [exporta un personaje de prueba](#personajes-personalizados-con-blender) y ejecuta `.\build\Release\MapWalker.exe --test-online build/Flux.mwc`. Para probar dos ventanas del juego, usa [test_clients.py](server/test_clients.py) desde una carpeta temporal con la ruta completa del ejecutable. Las pruebas automáticas no comprueban si funcionan tus auriculares y tu micrófono.

Para jugar manualmente, ejecuta lo siguiente en la **ventana 2**. Esta variable de entorno es un ajuste temporal que heredan los programas iniciados desde esa terminal. Tiene prioridad sobre el servidor guardado para multijugador y actualizaciones. El servidor Python por sí solo no ofrece actualizaciones. El juego puede seguir solicitando datos del mundo real.

```powershell
$env:MAPWALKER_SERVER = 'http://127.0.0.1:8787'
.\build\Release\MapWalker.exe
```

Para entrar dos veces, repite las dos líneas en una tercera ventana. Usa auriculares o silencia un cliente. Crea una sala privada con uno, copia la invitación y entra con el otro. Comprueba que ambos pueden moverse, verse, salir y volver a entrar. Cierra los juegos y las terminales de prueba para descartar el ajuste temporal. Pulsa **Ctrl+C** en la ventana 1 para detener el servidor. Un amigo en otro PC necesita un servidor HTTPS accesible. No le des la dirección local.

## Guardar o deshacer cambios

Git guarda **commits**, instantáneas del proyecto en tu equipo. Un **push** envía commits a un repositorio remoto. Una **etiqueta** (*tag*) da nombre a un commit concreto. Publicar un instalador o reiniciar un servidor son acciones independientes.

En el ejercicio de un solo archivo, revisa los cambios y selecciona el archivo únicamente si todas sus modificaciones corresponden a la tarea.

```powershell
git status --short
git diff
git diff --check
git add -- main.cpp
git diff --cached
```

Antes de tu primer commit, comprueba en privado `git var GIT_AUTHOR_IDENT` y `git var GIT_COMMITTER_IDENT`. El nombre y el correo de los commits y las etiquetas anotadas viajan con el repositorio. Cada clon tiene su propia configuración. Para mantener tu correo personal en privado, copia tu [dirección de GitHub de tipo no-reply](https://docs.github.com/en/account-and-profile/how-tos/email-preferences/setting-your-commit-email-address) desde los ajustes de correo. En la carpeta del proyecto ejecuta `git config --local user.name "Tu nombre público"` y `git config --local user.email "TU_DIRECCION_NOREPLY"` sustituyendo ambos ejemplos. Comprueba de nuevo las identidades. Estos ajustes solo afectan al trabajo futuro.

Revisa las diferencias preparadas. Si todo está bien, `git commit -m "Clarify the game server button"` guarda el cambio en tu equipo.

- **Antes del commit**, `git restore --staged -- main.cpp` quita el archivo de la selección sin perder tus cambios. Para deshacer el ejemplo, restaura el texto en el editor. Si hay otros cambios en el archivo, pide a la IA que revierta solo el ejercicio.
- **Después del commit**, usa `git log -5 --oneline` para identificarlo. Con una copia de trabajo limpia, `git revert COMMIT_ID` crea otro commit que deshace el anterior. Sustituye `COMMIT_ID` por el identificador corto real. Si Git informa de un conflicto, detente y pide ayuda. Vuelve a compilar y repite las pruebas.
- **Para compartir el código**, comprueba en privado `git remote -v` y confirma que `origin` apunta al repositorio que quieres usar. Si seguiste el ejemplo, `git push -u origin clearer-server-button` sube los commits de esa rama. Revisa los cambios en GitHub antes de fusionarlos. Los archivos marcados con `??` faltarán en un clon hasta que los añadas y hagas commit. Revisa uno por uno los archivos nuevos. Evita añadir todo de golpe, forzar envíos, hacer reinicios destructivos o borrar archivos sin seguimiento.

**Para continuar en otro chat de IA**, pega esta petición antes de salir del actual. Guarda la respuesta en privado con tus notas.

> Prepara un resumen para alguien que no puede ver esta conversación. Incluye el objetivo, la rama y el último commit, los archivos modificados y sin seguimiento, los cambios que ya existían, las decisiones, los comandos exactos de compilación y pruebas, los resultados, los problemas pendientes y el siguiente paso pequeño. Omite rutas privadas, credenciales, datos de acceso y ubicaciones personales. Indica si se hizo algún commit, envío o despliegue.

## Solución de problemas

| Qué ocurre | Qué probar primero |
| --- | --- |
| No se reconoce un comando o CMake no encuentra el compilador | Abre una terminal nueva tras instalar las herramientas. Comprueba las versiones y la carga de trabajo de C++ y el SDK de Windows en Visual Studio Installer. Prueba Developer PowerShell para Visual Studio. |
| CMake no encuentra una biblioteca o las herramientas | Comprueba las tres rutas de [instalación](#instalar-las-herramientas-una-sola-vez) y ejecuta `& "$deps/vcpkg/vcpkg.exe" list`. Busca `x64-windows` en los paquetes. |
| Generador incorrecto, carpeta trasladada o rutas antiguas | Configura en `build/second-try` en vez de `build`. Usa esa nueva carpeta para compilar, probar y ejecutar. Conserva la anterior hasta comprobar que funciona. |
| Falla la descarga del modelo | Usa `-DMAPWALKER_VISION=OFF` durante el desarrollo. Para publicar, resuelve el problema de red o del archivo y mantén las comprobaciones de integridad. |
| No se puede escribir el EXE o no aparecen los cambios | Cierra las copias de desarrollo, recompila y revisa el primer error. Ejecuta el EXE recién creado y conserva los archivos que lo acompañan. |
| El juego arranca sin conexión o falla una búsqueda | Prueba el [distrito sin conexión](#cargar-un-mapa). Aunque funcione el servidor, pueden fallar los servicios externos de mapas o meteorología. Ejecuta la prueba local de descarga antes de editar código. |
| Servidor equivocado, falta una actualización o no aparece una sala privada | Comprueba la dirección guardada, la variable de la terminal y la invitación completa. Usa versiones compatibles. El servidor puede funcionar sin ofrecer [actualizaciones para Windows](#actualizaciones-de-windows). |
| El puerto 8787 está ocupado | Busca otra terminal con el servidor en marcha. Detén esa instancia con Ctrl+C antes de probar las actualizaciones. |
| No hay sonido o no ves a otros jugadores | Empieza con **F8 → Test mic** y **Test speakers**. Comprueba sala, ubicación, modo de micrófono y [alcance de voz](#voz-de-proximidad-en-windows). |

**Protege tus preferencias al experimentar.** El juego instalado y la copia de desarrollo pueden compartir ajustes. Cierra ambos. Escribe `%LOCALAPPDATA%` en el Explorador de archivos y copia los archivos pertinentes que empiezan por `MapWalker-` a una carpeta privada. Sus sufijos son `character.dat`, `plaza.txt`, `lobby.txt`, `server.txt`, `voice.txt` y `steam.txt`. Para restaurarlos, devuelve la copia de seguridad a su ubicación con el juego cerrado. Conserva los proyectos editables de Blender por separado. La caché `maps/` del directorio de trabajo puede revelar ubicaciones buscadas.

Si te atascas, indica a tu asistente el paso que falló, el comando, el primer error y lo que ya has probado. Pide un diagnóstico antes de reinstalar herramientas o borrar archivos.

## Licencia

El código, la documentación y los recursos originales de MapWalker están disponibles bajo la [licencia MIT](LICENSE). Puedes modificar el juego, alojar tu propio servidor, publicar tu versión y vender copias. Conserva el aviso de derechos de autor y el permiso en las copias o partes sustanciales. El instalador de Windows incluye la licencia. Si distribuyes un ZIP o un paquete de servidor independiente, incluye también `LICENSE`.

Los materiales de terceros conservan sus propias condiciones. Mantén los avisos de las bibliotecas incluidas y de [CLIP](assets/CLIP-LICENSE). Revisa los créditos y condiciones de [mapas e imágenes](#datos-de-los-mapas), [datos catastrales de Tenerife](#la-laguna-y-santa-cruz-de-tenerife), [elevación](#elevación-y-pendientes) y [servicios meteorológicos](#tiempo-atmosférico-en-directo) antes de redistribuir datos o prestar un servicio comercial. Pide permiso antes de incluir creaciones de otros jugadores.

## Preparar una versión propia

Elige hasta dónde quieres llegar. Solo necesitas los pasos adicionales que correspondan a tu objetivo.

| Objetivo | Qué necesitas |
| --- | --- |
| Experimentar en un ordenador | Una compilación local que funcione y una rama de prueba |
| Pedir a otros que revisen el código | Un commit revisado en tu repositorio y un enlace a la rama |
| Jugar en privado con amigos | Versiones compatibles y una invitación privada en el mismo servidor. Puedes usar el servicio público existente. |
| Gestionar tu propia comunidad | Un dominio y un [servidor HTTPS público](#montar-el-servidor-en-linux). Los jugadores lo eligen en **L → Server**. |
| Publicar actualizaciones independientes | Identidad propia para tu versión, instalador de Windows, clave de firma y servicio de descarga. Sigue la [guía para publicar un fork independiente](installer/README.md#publishing-an-independent-fork). |

Antes de compartir un repositorio, revisa su historial y sus archivos en busca de credenciales, datos privados, rutas específicas de tu PC y recursos que falten. Comprueba los permisos del código, ilustraciones, datos y servicios de terceros. Conserva los créditos y avisos pertinentes. Prueba un clon nuevo en otra carpeta para detectar dependencias ocultas por archivos locales que Git ignora. **Publicar una versión en GitHub por sí solo no actualiza los juegos instalados.**

Una versión independiente necesita **una primera instalación manual** desde una fuente de confianza. Configura el servidor predeterminado y la clave pública de verificación en [distribution.h](distribution.h). Guarda la clave privada en el equipo de firma. Asigna al instalador una identidad propia antes de distribuirlo para evitar que sustituya al juego original. Revisa las rutas de preferencias compartidas si ambas ediciones convivirán en el mismo PC. Elegir otro servidor cambia dónde se buscan las actualizaciones, pero no concede confianza a una clave de firma nueva.

Antes de publicar, prueba la actualización en otra cuenta de Windows o en una máquina virtual con la versión anterior de tu fork. Prueba **Later**, verifica el origen mostrado, instala la versión siguiente, vuelve a abrir y comprueba preferencias, sala, voz y partida privada. Conserva el código, instalador y configuración anteriores que funcionaban. Si falla la actualización, pausa la distribución e investiga. Una corrección necesita un número de versión superior para llegar a quienes ya actualizaron.

## Jugar a MapWalker

Al iniciarse por primera vez, MapWalker intenta entrar en una sala compartida sin zombis en la **Catedral de La Laguna**. Pulsa **L** desde cualquier lugar o haz clic en la máquina recreativa junto al punto de aparición para abrir la biblioteca. Incluye **Zombie Survival**. Juega en solitario o invita a otros visitantes. Quienes se queden en la sala pueden seguir explorando.

En la vista aérea predeterminada, tu personaje mira hacia el cursor y se mueve de forma independiente. **W** lleva hacia arriba de la pantalla, **A** a la izquierda, **S** hacia abajo y **D** a la derecha, incluso al girar la cámara. Mantén **Mayús** para correr. En Zombie Survival, ataca con el **botón izquierdo**. El punto verde se vuelve rojo al apuntar a un zombi aunque esté fuera de alcance.

Pulsa **V** durante la partida para pasar a primera persona. Mueve el ratón para girar y mirar hacia arriba o abajo. **W/S** avanzan y retroceden, **A/D** desplazan lateralmente y **Mayús** permite correr. Apunta con la mira central y ataca con el botón izquierdo. Puedes disparar en movimiento. **F** recoge suministros y **1–9** seleccionan armas. **Esc** o **M** abre el menú y libera el ratón. Pulsa **V** de nuevo para recuperar el ángulo y el zoom anteriores.

Mantén pulsado el botón central del ratón y mueve el ratón para girar e inclinar la cámara a pie o en cualquier vehículo. En primera persona, suelta el botón para volver a la vista original.

El radar de la sala y de Zombie Survival muestra el norte en dorado, el rumbo en blanco y el agua en azul. Las zonas oscuras aún no se han cargado. Pulsa **+** o **−** en el radar, o usa las teclas **=** y **-**, para cambiar el radio entre 25 y 750 metros. En primera persona, mantén pulsada **Alt izquierda** para usar los botones.

En vista aérea, gira con **Q/E** y ajusta el zoom con la rueda. Pulsa **C** para alternar el primer plano de Flux y **Q/E** para ver su ropa desde distintos ángulos. El reloj sobre el radar sigue la hora local si hay datos de luz diurna. Pulsa `[` o `]` para pasar al modo manual y **F9** para volver a la hora local. Sin conexión empieza a las 09:00. En modo manual o sin conexión, cada segundo real equivale a un minuto de juego activo. Un toque en `[` retrocede 15 minutos y `]` avanza otros tantos. Si mantienes la tecla, tras una breve pausa se recorren tres horas por segundo. El reloj acelerado se detiene en el menú, al cambiar de ventana y tras ganar o perder. Cambiar la hora afecta a la luz y mantiene la velocidad del combate. **M** abre el menú y **Esc** lo abre o cierra. Para salir cierra la ventana. El juego espera a que terminen las solicitudes pendientes. Una petición de mapa puede tardar 40 segundos más un reintento simplificado si falla la red o la respuesta llega incompleta.

En tercera persona, los edificios que tapan la zona del personaje desaparecen automáticamente. Al alejar la cámara, la zona despejada se amplía hasta seis metros por lado. Las siluetas gris pizarra en el suelo indican dónde siguen bloqueando el paso. Los pasajes transitables quedan libres. Los edificios ocultos aún detienen disparos y proyectan sombras. Ejecuta `MapWalker --smoke alley` para ver el efecto en un callejón.

## Vehículos en la sala

En una sala social local, pública o privada, busca un espacio abierto y pulsa **1** para usar un coche compacto o **2** para una moto clásica de campo. Apareces al volante o sobre la moto. Si falta espacio, sal a la calle y vuelve a intentarlo.

| Control | Acción |
| --- | --- |
| W / S | Acelerar o frenar y dar marcha atrás |
| A / D | Girar a la izquierda o derecha |
| Espacio | Frenar hasta detenerte |
| F | Aparcar y bajar o volver a subir junto al vehículo aparcado |
| V | Alternar entre primera persona y la vista exterior anterior |
| Q / E o arrastrar con el botón central | Mirar alrededor en primera persona y soltar para mirar al frente, o girar la cámara exterior |
| Rueda del ratón | Ajustar el zoom exterior |

Cada jugador tiene un vehículo personal. Al elegir otro, sustituyes el aparcado. Los demás ven los vehículos ocupados. Los aparcados solo se ven en tu equipo y desaparecen al cambiar de ubicación o modo. El mapa se amplía al conducir. Si el terreno de delante aún no se ha cargado, espera en el límite. Al bajar recuperas la vista que usabas a pie. En Zombie Survival te desplazas a pie y las teclas de armas conservan su función.

### Street Circuit

Pulsa **L → MWGames → Street Circuit**, elige **Car** (coche) o **Bike** (moto) y selecciona **Play solo** o **Generate access key** para elegir el lugar. **Invite lobby** usa el mapa actual. El anfitrión comparte el recorrido con todos los participantes. Durante la cuenta atrás puedes cambiar al coche con **1** o a la moto con **2**.

Sigue las flechas y cruza las puertas doradas en orden para completar una vuelta. Las azules indican los próximos giros. Usa **W/S** para avanzar o retroceder, **A/D** para girar, **Espacio** para frenar y **V** para cambiar de vista. **F** te devuelve al último punto de control sin detener el cronómetro. Al terminar, el anfitrión o el jugador en solitario puede pulsar **R** para repetir el recorrido.

Hace falta un circuito cerrado de calles transitables dentro de la zona de 500 m elegida. Si no hay ninguno, prueba en un centro urbano cercano o en el distrito sin conexión.

### Juegos de vuelo

Pulsa **L → MWGames** y selecciona **Sky Circuit** o **Dogfight**. Para una carrera individual, elige **Play solo**. Para crear una sala privada, elige **Generate access key**. Busca un lugar, introduce coordenadas o elige el mapa actual o el distrito sin conexión. Empiezas en el aire tras una cuenta atrás, sin necesidad de aeropuerto.

Para jugar con amigos, selecciona **Invite lobby** en una sala pública o comparte la clave de diez caracteres de la sala privada. Los demás pilotos deben usar la misma versión. Para entrar con clave, eligen **Join with key**, pegan la clave o la invitación completa y pulsan **Join room**. El anfitrión pulsa **Start flight** cuando los 2–4 pilotos estén listos.

- **Sky Circuit** genera 14 aros por ronda. Cruza el aro dorado en el sentido del circuito. Los azules indican los próximos giros. **F** te devuelve al último punto de control sin detener el cronómetro. Compite contrarreloj en solitario o llega primero al último aro.
- **Dogfight** requiere al menos dos pilotos. Apunta con la mira y mantén pulsada la **barra espaciadora** para disparar. Tres impactos derriban un avión. Al reaparecer tienes tres segundos de protección sin poder disparar. Gana quien consiga tres derribos.

Usa **V** para cambiar de cámara. **M** pausa la partida en solitario o abre la sala mientras sigue el vuelo en multijugador. Al terminar, el piloto en solitario o el anfitrión puede pulsar **R** para empezar otra ronda.

### Pilotar una avioneta

En una sala social, busca una avioneta de ala alta y una **Cessna 400** de ala baja en las pistas, calles de rodaje o puntos de aeropuerto despejados. Acércate a la cabina de cualquiera de las dos y pulsa **F** para subir a esa avioneta. Junto a la de ala alta, **3** también elige una Cessna 400 en su lugar. Ambas comparten los controles y las velocidades. Después de aparcar, pulsa **F** para volver a subir a la misma avioneta. Los mapas antiguos guardados en caché pueden carecer de datos de aeropuertos.

- Mantén pulsadas **W** y **Flecha abajo** para despegar a unos 65 km/h. Suelta la flecha para mantener el ángulo elegido.
- La **flecha abajo** eleva el morro y la **flecha arriba** lo baja. Mantén pulsada una de ellas para completar un bucle de 360°. Para nivelar el vuelo con las alas en posición normal, pulsa la flecha contraria y suéltala cuando el indicador llegue a **0°**.
- En vuelo, usa las **flechas izquierda y derecha** para girar sobre el eje longitudinal. Una vuelta completa dura tres segundos. Suelta la flecha para mantener la inclinación o combínala con la **flecha abajo** para hacer un tonel volado. Gana altura antes de la maniobra y endereza las alas antes de aterrizar. Los jugadores con el cliente actualizado pueden ver las acrobacias en plazas públicas y salas sociales privadas.
- Usa **W/S** para ajustar la velocidad hasta **230 km/h** y **A/D** para girar. Con el mismo ángulo, a mayor velocidad subes o bajas más rápido. Por debajo de 65 km/h la avioneta pierde altura. La altura máxima es de 5.000 metros sobre el terreno.
- Pulsa **V** para alternar entre la cabina y la vista exterior anterior. En la cabina, mantén pulsada **Q** o **E** o arrastra con el botón central del ratón para mirar alrededor. Suelta para mirar al frente. En la vista exterior, usa **Q/E** para girar la cámara y la rueda para ajustar la distancia.
- Desciende sobre terreno despejado, frena con **Espacio** y pulsa **F** al detenerte. Si tocas el agua, volverás a pie al punto de partida del mapa de la sala.

Al empezar a jugar en un mapa geográfico se carga en segundo plano el relieve de una zona de 80 × 80 km. En primera persona y en vuelo, el terreno visible pierde detalle con la distancia y se funde con la bruma a unos 34 km. Cada cámara descarta lo que queda fuera de su campo de visión. En las secciones cargadas se distinguen tejados y copas de árboles a distancia. Las ventanas, las molduras, las ramas y las piedras de la orilla aparecen según su tamaño en pantalla. El avión sigue volando mientras se cargan los detalles del mapa. El símbolo ~ indica una altura aproximada. Para rodar o aterrizar, necesitas el mapa detallado bajo ambas alas.

Durante el vuelo en mapas geográficos se solicita al proveedor de Overpass configurado una vista regional de unos 16,4 km de lado. Se guarda en `maps/flight/` y se renueva al recorrer unos 4 km en cualquiera de los dos ejes. Una cuadrícula de 8 m muestra carreteras principales, núcleos urbanos, bosques, aguas interiores y alumbrado donde hay datos. Los tejados lejanos son ilustrativos. Solo se usan vías cerradas para las zonas, por lo que pueden faltar polígonos complejos. Si falla la descarga, se conserva el relieve con la vegetación estimada. Esta vista no afecta al aterrizaje, al radar ni a las colisiones.

Las nuevas descargas incluyen farolas de OpenStreetMap (`highway=street_lamp`). Las vías con `lit=yes` reciben iluminación ambiental. Las vías sin etiqueta o con `lit=no` solo reciben luz de las farolas cercanas. Los mapas guardados antes de esta actualización pueden carecer de farolas. Para añadir un inventario municipal local, coloca archivos `.geojson` en `maps/lights/` y reinicia el juego. Usa una FeatureCollection en WGS84 con geometrías Point o MultiPoint en orden longitud, latitud. El juego solo lee las coordenadas y agrupa los puntos a menos de 1,5 m en las secciones detalladas. Los archivos permanecen en tu equipo.

Ejecuta `MapWalker --smoke vehicles` en una carpeta temporal para revisar los modelos y la postura del conductor.

## Juegos de Steam y Battle.net instalados en Windows

Pulsa **L** y después **PC games**. Filtra por Steam o Battle.net, busca por título, pasa de página o elige **Favourites** o **Recent**. Selecciona una tarjeta y pulsa **Play on Steam** o **Play on Battle.net**. La plataforma correspondiente gestiona la cuenta, las actualizaciones y los avisos de inicio. Actualiza la lista tras instalar o quitar juegos.

MapWalker lee los manifiestos locales de las bibliotecas de Steam y usa las portadas de la caché cuando están disponibles. Para Battle.net revisa los registros de instalación de Windows y los archivos locales. Solo ofrece productos cuyo código reconoce. Pueden aparecer herramientas y juegos de otras cuentas. La lista, las portadas y el historial se quedan en tu PC. Los favoritos y las solicitudes de inicio recientes se guardan en `%LOCALAPPDATA%\MapWalker-steam.txt`.

**Hablar mientras juegas**

1. En una sala pública abre **PC games** y selecciona **Invite lobby to voice**. Cualquier visitante puede unirse. Los demás jugadores con v1.9.0 o posterior pulsan **L** y eligen **Join P1 voice party** (el número depende del jugador).
2. Cada persona inicia su propio juego y entra en la misma partida con los controles multijugador de ese juego. La invitación de voz nunca abre el juego de otro jugador.
3. **Open mic** sigue transmitiendo cuando MapWalker se minimiza para Steam o Battle.net, incluso mientras esperas a que se abra el juego. Si elegiste **Hold T to talk**, mantén **F10** en PC games y durante el juego externo. Pulsa **F8** en MapWalker para cambiar de modo o silenciarte. En partidas externas se desactiva la voz de proximidad pública. En salas sociales privadas se mantiene el alcance de 25 metros.
4. MapWalker deja de dibujar la escena al minimizarse y se restaura cuando Steam indica que el juego se ha cerrado. Para Battle.net vuelve desde la barra de tareas. También puedes volver manualmente si cancelas el inicio o no se detecta el cierre. El anfitrión puede elegir **End voice party**.

Para buscar juegos sin abrirlos, ejecuta `MapWalker.exe --check-games` para ambas plataformas o `MapWalker.exe --check-steam` solo para Steam. Ejecuta `python assets/test_steam.py build/Release/MapWalker.exe` para simular bibliotecas en varias unidades.

## Actualizaciones de Windows

Si tienes una versión anterior a la 1.6.0, instala la 1.9.27 manualmente. Mientras se carga el mapa inicial, MapWalker consulta `/downloads/latest.txt` en el servidor multijugador de inicio (por defecto `https://mapwalker.guivi.one`). Descarga el instalador del mismo servidor y muestra el origen en el aviso. Si faltan los datos de actualización o son inválidos, omite la actualización sin cambiar de servidor. Si hay una versión nueva, te pregunta antes de entrar en la sala. Elige **Download & install** para descargarla o **Later** (Esc) para continuar y volver a comprobarlo en el próximo inicio. En v1.9.0, abre **L** y después **Locations** para ver el aviso. Puedes cancelar la descarga. Tras verificarla, el juego se cierra y se abre Windows Installer. Completa la instalación y abre MapWalker de nuevo. Si el servicio falla, puedes jugar sin conexión.

## Plaza pública

MapWalker carga tu ubicación pública inicial y se conecta automáticamente. No necesitas invitación ni cuenta. Cada plaza reúne hasta cuatro personas que eligieron el mismo centro de mapa en el mismo servidor. Cuando se llena se crea otra instancia. Pulsa **Esc** durante la carga inicial para usar el distrito local. Si el servidor no responde, la sala local mantiene la biblioteca y el juego en solitario.

**Viajar juntos o por separado.** En una sala pública pulsa **L**. En una sala social privada pulsa **M**. Elige **Locations** y un lugar predefinido, resultado de búsqueda o coordenadas. Conservas tu plaza, invitaciones y ubicación inicial. Los demás siguen en sus mapas. Elegid el mismo destino para encontraros y hablar a menos de 25 metros. La voz de grupo funciona entre destinos. Las coordenadas se comparten con el servidor y los miembros de la sala. **Lobby map** vuelve al punto de encuentro original. Si cancelas o falla la carga, conservas el mapa anterior.

**Cambiar la ubicación pública inicial.** Viajar no modifica el lugar de inicio. Pulsa **L** y elige **MWGames → Zombie Survival → Play solo** para empezar allí. Para guardar ese lugar, vuelve a **L → Locations** y elige **Save current map and join**. **Reset to La Laguna** restaura el punto original. En Windows se guarda en `%LOCALAPPDATA%\MapWalker-plaza.txt`. Al entrar se envía el centro del mapa al servidor. La preferencia de la sala privada se guarda aparte.

**Jugar juntos.** Abre la biblioteca con **L** o **M** y selecciona la miniatura de un juego de **MWGames**. Pulsa **Invite lobby** y los demás podrán elegir **Join** junto al número del jugador y al título. Cuando estén todos, el organizador elige **Start survival** o **Start flight**. La partida empieza en su mapa, incluso si ha viajado. Pulsa **M** durante la partida para volver a la sala pública. Si sale el líder, termina la partida. Cada jugador vuelve a una sala disponible en su ubicación guardada. Si se llena, pueden acabar en instancias distintas.

**Hablar.** Por defecto, el micrófono está abierto y te oyen los jugadores de la sala pública en un radio de 25 metros. El organizador pasa a voz de grupo cuando entra la primera persona. Los miembros pueden hablar en la sala de espera, en la biblioteca y en la partida a cualquier distancia. Si usas pulsar para hablar, suelta **T** y vuelve a pulsarla tras cambiar de canal. Un micrófono silenciado sigue silenciado. Prueba los dispositivos con **F8**. El archivo .mwc seleccionado se comparte con toda la sala pública y los grupos a los que te unas.

Usa el [servidor actualizado](server/README.md#upgrading-an-existing-relay-for-the-public-plaza). Cualquiera en la plaza puede oír a los jugadores cercanos y unirse a un grupo anunciado. Usa invitaciones privadas para jugar con amigos.

## Sala social privada

Pulsa **L**, elige **Private rooms** y después **Create social lobby**. Al abrir las salas privadas sales de la pública. Copia la invitación, envíala a tus amigos y elige **Enter lobby**. Tus amigos deben pegarla en **Join with an access key** y pulsar **Join room**. Usad clientes compatibles con salas sociales. El servidor admite cuatro personas por sala.

La primera sala privada se abre en la **Catedral de La Laguna**. Para cambiar el lugar predeterminado, carga un distrito, pulsa **M**, abre **Private rooms** y elige **Use current map**. **Reset to La Laguna** restaura la catedral. En Windows se guarda en `%LOCALAPPDATA%\MapWalker-lobby.txt`. Al entrar en otra sala usas el mapa del anfitrión sin cambiar el tuyo. Se guarda la ubicación. Cada sala nueva tiene su propia invitación.

Camina con **WASD**, cambia de vista con **V** y habla con jugadores cercanos sin pulsar teclas de forma predeterminada. **F8** abre el sonido. En la sala no hay zombis, armas, objetos que recoger ni combate. Pulsa **M** para volver al menú de la sala. El anfitrión puede elegir **Start zombie survival here** y después **End match and return to social lobby**. Cada cambio reinicia la partida y traslada a todos al punto de aparición del mismo distrito. La invitación sigue vigente hasta que el anfitrión cierre la sala.

## Cooperativo en línea

Usad clientes MapWalker 1.9.27 compatibles y un [servidor Linux](server/README.md) en marcha. Cada jugador inicia una conexión saliente. El anfitrión puede jugar detrás de un router doméstico sin abrir puertos.

1. Elige personaje. El anfitrión elige ubicación, pulsa **M** y selecciona **Private rooms**. El lugar inicial es la Catedral de La Laguna. Para jugar sin datos geográficos, elige **Offline district**.
2. El anfitrión pulsa **Create survival game** y después **Copy invite**. Empieza una nueva partida de equipo en el distrito actual y comparte la ubicación con el servidor y los invitados. El servidor predeterminado es `mapwalker.guivi.one`. Edita **Relay server** para esta sesión o usa **L → Server** para guardar otro servidor.
3. Los amigos pegan la invitación completa en **Join with an access key** y pulsan **Join room**. Si todos usan el mismo servidor, basta el código de diez caracteres.
4. Cuando todos estén listos, el anfitrión elige **Start match**. Hasta cuatro supervivientes comparten salud, armas desbloqueadas, munición, suministros y oleadas de zombis. El anfitrión controla la hora y puede pulsar **R** para reiniciar tras ganar o perder.

Podéis salir del distrito inicial juntos o separaros. Quien se incorpora a una partida en curso empieza cerca del anfitrión. Pulsa **M** para volver a la sala, copiar la invitación o salir. La partida continúa con el menú abierto. El anfitrión debe permanecer conectado. Al salir vuelves a una sala local. Los visitantes de la plaza pública pueden formar sus propios grupos.

## Voz de proximidad en Windows

Por defecto, el micrófono abierto transmite sin pulsar teclas en salas y partidas cooperativas. Se respetan los ajustes guardados. Elige **Hold T to talk** en **F8** para pulsar y hablar. Los jugadores cercanos oyen a volumen completo
hasta dos metros. El volumen baja con la distancia y desaparece a los 25 metros.
El indicador en pantalla muestra el estado del micrófono. La biblioteca pública y los menús de grupo usan el modo seleccionado. En PC games se usa el mismo modo, con **F10** para hablar. Al abrir los ajustes de sonido se pausa la transmisión. Al cambiar de ventana también se pausa, salvo durante una sesión activa de juego externo.

Abre **Sound** desde el menú del mapa o de la sala, o pulsa **F8**. Usa las flechas para
elegir el micrófono y los altavoces. Habla mientras ajustas la ganancia de entrada y observa
el medidor. Reduce la ganancia si llega al máximo. **Test mic** graba tres segundos
en memoria y los reproduce localmente. **Test speakers** emite un tono breve.
El volumen de voz afecta a ambas pruebas y a las voces recibidas. Pulsa **Refresh** tras
conectar auriculares. Elige silencio, pulsar para hablar o micrófono abierto y cierra con
**Done** o **Esc** para guardar en `%LOCALAPPDATA%/MapWalker-voice.txt`.
Usa auriculares con el micrófono abierto para evitar el eco.

Ambos jugadores necesitan clientes con voz y un [servidor compatible](server/README.md).
El servidor puede acceder al audio. Las salas públicas y privadas usan voz de proximidad. Los grupos de la biblioteca usan voz de grupo. Elige un servidor de confianza.

## Cómo funciona el multijugador

Para [alojar tu propio servidor](server/README.md#public-deployment), despliega la carpeta `server/`. Cada jugador pulsa **L**, elige **Server**, introduce el mismo nombre de servidor HTTPS (por ejemplo `play.example.org` o `play.example.org:8443`) y elige **Save & join**. El juego comprueba el servidor antes de guardar la elección y entrar en su sala pública. Termina primero cualquier grupo activo. Para volver a `mapwalker.guivi.one` pulsa **Use default** y después **Save & join**.

Al iniciar, si la variable de entorno `MAPWALKER_SERVER` tiene contenido, prevalece sobre la dirección de `%LOCALAPPDATA%\MapWalker-server.txt` (en `$HOME` en otras plataformas). Las invitaciones privadas no modifican ese archivo. Si falla la conexión, permaneces sin conexión. El próximo inicio usará la misma elección para las actualizaciones de Windows. Cambiar de servidor conserva la clave de firma de confianza de la versión instalada. Para publicar una edición independiente, consulta [cómo publicar un fork](installer/README.md#publishing-an-independent-fork).

El juego del anfitrión en Windows ejecuta la partida. Una máquina virtual Ubuntu de Oracle Cloud ejecuta el servidor Python y Caddy mediante Docker Compose. No necesita recursos gráficos del juego, tarjeta gráfica ni base de datos. El registro DNS de tipo A de `mapwalker.guivi.one` en one.com apunta a la IPv4 pública de la máquina. Los jugadores realizan solicitudes HTTPS salientes, por lo que nadie necesita redirigir puertos en casa.

```mermaid
flowchart LR
    H[Juego del anfitrión] <-->|HTTPS 443| C
    G[Hasta tres clientes invitados] <-->|HTTPS 443| C
    B[Descarga del instalador] -->|HTTPS GET| C
    subgraph VM[Máquina virtual Ubuntu en Oracle Cloud]
        C[Caddy] <-->|HTTP POST por el puerto interno 8787| R[Servidor Python]
        R --- M[Salas en memoria]
        C -->|Solo lectura| D[Archivos MSI por versión]
    end
    W[Equipo de publicación Windows] -->|SCP por SSH| D
```

### Qué se transmite por la red

[online.cpp](online.cpp) empaqueta posiciones, dirección de apuntado, personajes, armas y acciones en mensajes binarios. El anfitrión envía además la ubicación, el reloj, enemigos, objetos y estado compartido del combate. Cada cliente carga el distrito localmente. Las diferencias de caché pueden cambiar el paisaje. El servidor puede ver la ubicación y los datos de juego compartidos. Elige un lugar que no te importe compartir.

[relay.cpp](relay.cpp) ejecuta las peticiones HTTPS en un hilo de trabajo. Cada jugador intenta sincronizarse cada 50 ms. Las respuestas lentas reducen la frecuencia. [server/relay.py](server/relay.py) conserva solo el último estado de cada plaza y devuelve las novedades de los demás en cada sincronización.

```mermaid
sequenceDiagram
    participant H as Anfitrión
    participant R as Servidor a través de Caddy
    participant G as Invitado
    H->>R: POST /v1/create
    R-->>H: Código de sala y credencial del anfitrión
    H-->>G: Comparte en privado servidor#código
    G->>R: POST /v1/join con código
    R-->>G: Credencial del invitado
    loop Mientras haya conexión
        H->>R: POST /v1/sync o /v1/talk con credencial y estado de la partida
        R-->>H: Últimos cambios del invitado
        G->>R: POST /v1/sync o /v1/talk con credencial y acciones del jugador
        R-->>G: Últimos cambios del anfitrión y los demás jugadores
    end
    H->>R: POST /v1/leave cierra la sala
```

Cada credencial de sesión incluye el código de sala de diez caracteres, un número de plaza y una clave privada de 32 bytes. Comparte solo la invitación. No hay cuentas ni controles antitrampas. Cualquiera con acceso puede crear una sala, hasta 64 simultáneas. Cuando sale un invitado, libera su plaza. Tras 15 segundos sin contacto, la plaza caduca. Si se pierde al anfitrión o se reinicia el servidor, termina la partida.

## Montar el servidor en Linux

Puedes saltarte esta sección para desarrollar en local y jugar normalmente. Un **VPS** o una **máquina virtual (VM)** es un ordenador alquilado que permanece conectado. Un **dominio** le da una dirección fácil de recordar. El **DNS** asocia ese nombre con el ordenador. **SSH** permite escribir comandos en el servidor y **SCP** copia archivos. **Docker Compose** ejecuta el servidor Python y Caddy. Caddy gestiona HTTPS y dirige el tráfico del juego al servidor de retransmisión.

**Usa un servidor nuevo con Ubuntu 24.04 que controles tú.** El dominio, el servidor y el tráfico pueden costar dinero. Antes de contratarlos, decide quién paga, mantiene las copias de seguridad y atiende las incidencias. Para un servicio en funcionamiento, consulta [Actualizar el servidor](#actualizar-el-servidor). Los pasos de una instalación nueva pueden sobrescribir la configuración existente.

1. En el panel de tu proveedor crea una máquina virtual Ubuntu 24.04 x64 con una IPv4 pública. Anota la IP, el nombre de usuario y la huella digital SSH del servidor que te facilite el proveedor. Sigue sus pasos para configurar claves SSH. Si necesitas un par nuevo, en Windows comprueba que existe la carpeta `.ssh` y ejecuta `ssh-keygen -t ed25519 -f "$HOME/.ssh/mapwalker"` con un nombre de archivo nuevo. Elige una frase de contraseña. Entrega al proveedor solo el archivo `.pub`. Guarda el otro en privado. Si creaste este par, usa `$HOME/.ssh/mapwalker` como ruta de clave más abajo.
2. Tanto en la red del proveedor como en el cortafuegos de Ubuntu, permite conexiones entrantes TCP a los puertos 80 y 443 para tráfico web. Limita SSH en el puerto TCP 22 a la IP del administrador cuando puedas. Mantén el 8787 privado. Confirma el acceso SSH antes de restringir las reglas. Comprueba que la subred pública tenga salida a internet.
3. En tu proveedor DNS crea un **registro A** para un nombre como `play` que apunte a la IPv4 de la máquina virtual. Sustituye `play.example.org` en toda la guía por el nombre real. Ejecuta `nslookup play.example.org` en Windows y comprueba que coincide la IP. Elimina cualquier registro IPv6 incorrecto para ese nombre o configura IPv6 correctamente.
4. Abre PowerShell en la raíz del proyecto. Comprueba `ssh -V` y `Get-Command scp`. Si faltan, instala la característica opcional Cliente OpenSSH de Windows. Sustituye el usuario, dominio y ruta de la clave privada en el ejemplo. Antes de aceptar la primera conexión, compara la huella digital del servidor con la que te dio el proveedor. Si no puedes verificarla, detente y consulta al proveedor.

```powershell
$Target = 'ubuntu@play.example.org'
$Key = "$HOME/.ssh/mapwalker"
ssh -i $Key $Target 'mkdir -p ~/mapwalker'
scp -i $Key server/relay.py server/Dockerfile server/Caddyfile server/compose.yaml server/test_relay.py "$($Target):mapwalker/"
ssh -i $Key $Target
```

El último comando SSH abre una terminal en el equipo remoto. Ejecuta allí el bloque siguiente. Usa paquetes de Ubuntu en una máquina nueva. Si ya tienes Docker, comprueba primero `sudo docker compose version` y omite la instalación si funciona. Evita mezclar orígenes de paquetes. La [guía de Docker para Ubuntu](https://docs.docker.com/engine/install/ubuntu/) explica otra instalación.

```bash
sudo apt update
sudo apt install -y python3 docker.io docker-compose-v2
sudo systemctl enable --now docker
cd ~/mapwalker
python3 -B test_relay.py
printf 'MAPWALKER_DOMAIN=%s\n' play.example.org > .env
sudo docker compose config --quiet
sudo docker compose up --build -d
sudo docker compose ps
sudo docker compose logs --tail=30 https relay
```

Las pruebas deben mostrar `OK` y los dos servicios deben aparecer en ejecución. Usa `exit` para volver a Windows. Para diagnosticar problemas más adelante, vuelve a conectarte con `ssh -i $Key $Target`, ejecuta `cd ~/mapwalker` y repite los dos últimos comandos.

Caddy solicita y renueva el certificado HTTPS. Conserva sus volúmenes con nombre entre despliegues. Si caduca el tiempo de validación, revisa el DNS, las reglas de seguridad de la subred y la puerta de enlace a internet. Ambos contenedores pueden estar activos aunque el acceso público esté bloqueado.

Desde Windows, comprueba el servidor público con un código de sala incorrecto a propósito.

```powershell
curl.exe -i --data-binary '0000000000' https://play.example.org/v1/join
```

Deberías recibir HTTP 404 con el cuerpo vacío y la cabecera `X-MapWalker-Relay: 1.8.0`. La versión del servidor es independiente de la del juego. En **L → Server**, introduce tu dominio y elige **Save & join**. Para probar todo el recorrido, crea una sala privada, entra desde un segundo cliente y empieza una partida. Consulta las [pruebas del servidor](server/README.md#checks) para automatizar comprobaciones locales.

### Actualizar el servidor

Guarda en privado una copia de la configuración activa, los archivos del servidor y las descargas. Anota la revisión que funciona. Programa los reinicios entre partidas. Para compartir personajes, incorpora la ruta independiente
`/v1/character` del proxy (65588 bytes) y los límites de memoria y procesos
de [compose.yaml](server/compose.yaml) antes de recompilar. Consulta las
[notas de actualización del servidor](server/README.md) para revisar capacidad y pruebas. Para añadir voz, incorpora primero
`/v1/talk` y el límite de 13037 bytes por solicitud de [Caddyfile](server/Caddyfile)
al proxy en uso y reinicia el servicio HTTPS. Para actualizar Python o Dockerfile, usa las mismas variables de PowerShell y ejecuta desde la raíz del proyecto.

```powershell
scp -i $Key server/relay.py server/Dockerfile server/test_relay.py "$($Target):mapwalker/"
ssh -i $Key $Target 'cd ~/mapwalker && python3 -B test_relay.py && sudo docker compose up -d --build --no-deps relay && sudo docker compose ps'
```

Conserva `.env`, `downloads/` y `compose.override.yaml`. Integra los cambios del proxy en el `Caddyfile` desplegado para mantener la ruta de descarga. Publicar solo un cliente no requiere recompilar el servidor. Si falla un cambio exclusivo del servidor, restaura sus archivos desde la copia de seguridad, repite las pruebas y reconstruye solo ese servicio. Repite la comprobación HTTP y vuelve a entrar en una sala.

## Compilar y publicar el cliente de Windows

Este procedimiento está pensado para quien tenga autorización para publicar versiones. Para una edición propia, sigue antes la [configuración de un fork](installer/README.md#publishing-an-independent-fork), incluido el nombre de tu clave de firma. Si solo quieres un instalador local para probar, detente después de Build. El paso siguiente contacta con el servidor remoto incluso con `-CheckOnly`. El último paso cambia la descarga pública.

### Preparar las herramientas del instalador

Sigue los [requisitos de compilación para Windows](installer/README.md#rebuild). Si solo creaste la vista previa local, activa la visión y vuelve a compilar. **WiX** crea el instalador de Windows y **NuGet** proporciona las herramientas. Si ya tienes los dos archivos que se comprueban al final, omite la restauración. En caso contrario, instala el [SDK de .NET 10](https://dotnet.microsoft.com/download/dotnet/10.0) y abre PowerShell 7 en la raíz del proyecto. Pega todo el bloque de una vez. El pequeño proyecto dentro de `build` solo descarga las dos herramientas.

```powershell
@'
<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup><TargetFramework>net10.0</TargetFramework></PropertyGroup>
  <ItemGroup>
    <PackageDownload Include="WixToolset.Sdk" Version="[6.0.1]" />
    <PackageDownload Include="WixToolset.UI.wixext" Version="[6.0.0]" />
  </ItemGroup>
</Project>
'@ | Set-Content -Encoding utf8 .\build\wix-tools.csproj
dotnet restore .\build\wix-tools.csproj
Test-Path "$HOME/.nuget/packages/wixtoolset.sdk/6.0.1/tools/net472/x64/wix.exe"
Test-Path "$HOME/.nuget/packages/wixtoolset.ui.wixext/6.0.0/wixext6/WixToolset.UI.wixext.dll"
```

Ambas rutas deberían devolver `True`. Si tu caché de NuGet está en otro lugar, compruébalo allí y pasa la ruta a Build.ps1 con `-Packages`.

### Crear un instalador local

El ejemplo muestra la versión actual del proyecto. Antes de publicar, establece una versión nueva en `version.h` y ajusta el ejemplo. Volver a compilar con la misma versión sustituye el MSI local de esa versión. Archiva por separado los paquetes y manifiestos publicados.

```powershell
$Version = '1.9.27'
./installer/Build.ps1 -Version $Version
```

### Publicar en tu servidor

La herramienta de publicación necesita una entrada SSH de confianza para el servidor y un usuario remoto que pueda usar sudo con Docker sin intervención manual. Usa los mismos `$Key` y `$Target` de la configuración del servidor. Confirma el destino. Estos comandos usan el nombre de la clave de firma original. **Para un fork**, añade `-SigningKeyName 'MyFork.UpdateSigning.v1'` a ambas llamadas a Publish.ps1, con el nombre real de tu clave. Ejecuta la comprobación previa en la misma ventana de PowerShell.

```powershell
./installer/Publish.ps1 -Version $Version -Key $Key -Target $Target -CheckOnly
```

Ejecuta el siguiente comando solo cuando quieras publicar en ese servidor.

```powershell
./installer/Publish.ps1 -Version $Version -Key $Key -Target $Target
```

1. **Build** crea `build/dist/MapWalker-1.9.27-x64.msi`. El MSI no está firmado. Define la nueva versión de tres números en `version.h` antes de compilar y conserva el código de actualización de WiX de tu edición.
2. **CheckOnly** firma la versión, el tamaño en bytes y el SHA-256 con la clave de usuario de Windows `MapWalker.UpdateSigning.v1`. Verifica la firma con el cliente compilado y comprueba el archivo local y la configuración remota sin subir nada. Contrasta el dominio configurado en el servidor con `distribution.h` y usa ese nombre para la verificación HTTPS incluso si SSH usa una IP.
3. **Publish** sube el MSI a un archivo temporal mediante SCP y comprueba su SHA-256 en la máquina virtual. La primera vez hace una copia de Caddyfile, añade una ruta de descarga y monta `$HOME/mapwalker/downloads` en Caddy en modo de solo lectura. Haz la primera publicación entre partidas porque Caddy puede reiniciarse brevemente. Si ya existe una configuración complementaria de Compose antes de preparar el servicio, el script se detiene para que la revises.
4. **Verifica y comparte** solo después de ver `Verified download`. El script descarga el MSI público por HTTPS y compara su SHA-256 con el de la copia local. Cualquiera con la URL puede descargarlo. Las versiones anteriores siguen disponibles con sus respectivos nombres.

Si también publicas en el servidor de actualizaciones original, la URL será `https://mapwalker.guivi.one/downloads/MapWalker-1.9.27-x64.msi`. Tras verificar el MSI público, Publish.ps1 sustituye el manifiesto firmado en una sola operación. Selecciona el servidor publicado o configura `MAPWALKER_SERVER` y ejecuta `build/Release/MapWalker.exe --test-update-feed` para descargar y verificar la versión actual sin abrir el instalador. Una etiqueta de Git por sí sola no sube un instalador.

## Cargar un mapa

Una ruta animada acompaña la carga de la Catedral de La Laguna desde la caché o su descarga. Pulsa **Esc** durante el inicio para pasar al distrito sin conexión. El juego también recurre a él si falla el mapa. Tras elegir un lugar, el menú muestra el nombre, tiempo transcurrido y etapa de carga. El punto en movimiento indica actividad y puede repetir el recorrido durante la descarga. Pulsa **Esc** o **Explore while loading** para seguir jugando en el mapa actual. Un indicador pequeño sigue visible hasta cambiar de mapa o recibir un error. Elige **Cancel loading** en Locations para conservar el mapa anterior y los resultados. Los fallos temporales de conexión y las descargas incompletas se reintentan una vez. Los mapas, elevaciones y resultados validados se guardan mediante archivos temporales para proteger la caché existente.

Ejecuta `MapWalker --smoke default` para ver la vista inicial predeterminada. Ejecuta `MapWalker --smoke loading` en una carpeta vacía para capturar el inicio, la carga y la entrada al distrito sin conexión en `startup.png`, `loading.png` y `loaded.png`.

## Tiempo atmosférico en directo

La meteorología en directo está activada por defecto en los mapas geográficos. [Open-Meteo](https://open-meteo.com/) ofrece estimaciones actuales sin clave personal. MapWalker las convierte en iluminación y precipitaciones locales. Los datos se atribuyen bajo [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). El servicio gratuito predeterminado permite [uso no comercial dentro de sus límites](https://open-meteo.com/en/terms).

Para usar OpenWeather, configura `OPENWEATHERMAP_API_KEY` antes de iniciar MapWalker o escribe únicamente la clave en la primera línea de `openweathermap.key` en la carpeta de trabajo. La variable de entorno tiene prioridad. Git ignora la copia de la raíz del proyecto. Excluye la clave de las versiones distribuidas. Reinicia tras cambiarla.

En los mapas geográficos, el panel superior izquierdo muestra las condiciones, los grados Celsius y el proveedor activo. El juego envía las coordenadas del mapa por HTTPS al empezar, cada diez minutos reales o al alejarte dos kilómetros de la última consulta. Las nubes cambian el cielo, la luz directa y las sombras. El viento mueve las nubes, la lluvia y la nieve. La baja visibilidad añade niebla a distancia. La lluvia oscurece las superficies. La nieve se acumula de forma irregular en el suelo y los tejados, menos en pendientes pronunciadas. Al llegar, el primer informe establece la capa existente incluso con cielo despejado. El panel muestra el espesor estimado en centímetros si hay nieve. Open-Meteo estima el espesor incluso si OpenWeather proporciona las condiciones actuales. Con una clave de OpenWeather, ambos servicios reciben la ubicación. El espesor real puede diferir. Si faltan datos, se conserva la capa existente y el juego estima los cambios según las precipitaciones y la temperatura. La acumulación y el deshielo avanzan en tiempo real entre informes. La nieve de los tejados se estima y se funde más deprisa. Los informes siguientes ajustan gradualmente las secciones cargadas. Ejecuta `MapWalker --smoke snow` en una carpeta temporal para capturar seis etapas, desde la nieve inicial hasta la nevada y el deshielo. Cambiar el reloj no consulta datos históricos.

Los jugadores y los zombis de pie dejan huellas alternas. Permanecen mientras la nieve no cambie. Un centímetro de nieve nueva aproximadamente cubre una huella, incluso con el suelo totalmente blanco. El deshielo revela el terreno. El juego conserva hasta 2048 huellas por encuentro y dibuja las cercanas. Ejecuta `MapWalker --smoke footprints` en una carpeta temporal para capturar huellas recientes, parcialmente cubiertas y enterradas.

Desde la raíz ejecuta `./build/Release/MapWalker.exe --weather 28.488871 -16.316197` para probar La Laguna sin abrir el juego. Si aparece «Check API key», comprueba que la clave esté activa y tenga acceso a Current Weather Data. Los errores temporales muestran «Unavailable» y se reintentan a los dos minutos.

## Personajes personalizados con Blender

Abre **Character** y elige **Creator Kit / Import**. **Save Creator Kit** crea una carpeta nueva donde elijas, incluso sin conexión. Incluye Flux.blend, export_character.py, CharacterKit.txt y [AGENT.md](assets/AGENT.md). **Open Creation Guide** abre las instrucciones de Blender. **Copy AGENT.md** las copia al portapapeles para tu asistente de IA. Dale también la carpeta del kit guardado.

Usa **Import Character** para previsualizar un archivo .mwc o arrástralo al selector de personajes. **Espacio** activa o detiene la marcha, **Mayús izquierda** permite ver la carrera mientras camina y **Tab** alterna entre la importación y el elenco. Confirma con **Intro** o cancela con **Esc**. Al confirmar se guarda una copia local del modelo y sus animaciones. Mover el archivo original no afecta a la copia. Para actualizar el modelo, vuelve a importarlo y confírmalo. En salas públicas, grupos de la biblioteca y partidas cooperativas privadas, el .mwc seleccionado se comparte automáticamente con todos, incluso quienes llegan tarde. El proyecto de Blender y su nombre de archivo se quedan en tu equipo. Los demás ven a Flux hasta validar el personaje o si su juego o servidor no permite compartirlo. Usa solo modelos que quieras compartir.

Usa la carpeta **CharacterKit** junto al ejecutable o [sigue la guía de creación](assets/CharacterKit.txt). Guarda una copia de [Flux.blend](assets/Flux.blend), edita las mallas y anima las articulaciones. Ejecuta [export_character.py](assets/export_character.py) en Blender para crear el archivo compartible. El exportador y el juego comprueban el modelo de pie y todos los fotogramas de animación. La estatura admitida es de 1,60 a 2,20 m. El juego usa ciclos personalizados para avanzar sin armas en tercera persona y su propio esqueleto para el combate y otras poses.

Para comprobar que todo sigue funcionando, ejecuta estos comandos desde la raíz con Blender en PATH.

    blender --background --disable-autoexec assets/Flux.blend --python-exit-code 1 --python assets/export_character.py -- build/Flux.mwc
    python assets/test_character.py build/Release/MapWalker.exe build/Flux.mwc

## Elegir personaje

En la sala pública o local, haz clic en **Character** debajo de **Game library** o pulsa **F2** en cualquiera de las vistas. También puedes elegir **Character** en la parte superior de la biblioteca o en **Locations**. Haz clic en un retrato o usa las flechas. Mantén **Q/E** para girar la vista previa y pulsa **Espacio** para activar o detener la marcha. Confirma con **Select** o **Intro**. **Esc** cancela. Reanuda el juego o elige ubicación.

Flux es el personaje predeterminado. Cinder, Vex, Quartz, Zephyr, Onyx, Ember, Sable, Drift, Summit, Helix, Glint, Slate, Prism, Flint y Volt comparten las reglas de movimiento, combate y salud. Al cambiar conservas equipo, salud y progreso. MapWalker recupera la última selección confirmada al iniciar. Elegir un personaje del elenco sustituye el modelo personalizado guardado. Se guarda en `%LOCALAPPDATA%\MapWalker-character.dat` en Windows y en `~/MapWalker-character.dat` en otros sistemas. Si falta el archivo o es inválido, aparece Flux.

Ejecuta `MapWalker --smoke roster` en una carpeta vacía para capturar el selector y el elenco de cuerpo entero en `roster.png` y `lineup.png`.

## Buscar ubicaciones

Al enviar una consulta de texto nueva, el juego la envía a [Photon](https://github.com/komoot/photon) en https://photon.komoot.io/api/. Si obtiene resultados, los guarda en `maps/search/` y los reutiliza para la misma consulta incluso sin conexión. Pueden revelar direcciones buscadas. Si configuras otro servidor Photon, se omite esta caché. No se envían consultas mientras escribes. Asigna a `MAPWALKER_PHOTON` una dirección de confianza compatible con Photon para cambiar de proveedor. Elegir un resultado carga el mapa alrededor de sus coordenadas. Introducir coordenadas directamente evita Photon. La fuente predeterminada admite de forma limitada los alfabetos no latinos.

## Llevar equipo

Flux empieza desarmado. Busca las etiquetas doradas de armas, acércate a menos de 1,5 metros y pulsa **F** para recoger y equipar un arma. Pulsa **1** para ir sin armas, **2** para el bate de béisbol o **3** para el machete. La opción resaltada indica qué lleva Flux. Pulsa **C** para verlo de cerca. Haz un clic izquierdo por golpe. No puedes cambiar de arma hasta terminar la recuperación. En vista aérea también se fija la dirección durante el golpe. Flux golpea bajo automáticamente si tiene a su alcance un zombi que se arrastra. Reiniciar o cambiar de ubicación restablece la selección.

Ejecuta `MapWalker --smoke bat` o `MapWalker --smoke machete` en carpetas vacías distintas para guardar un primer plano de cada objeto en `smoke.png`.

| Arma | Daño | Alcance de pie | Alcance a ras de suelo | Duración del golpe |
| --- | ---: | ---: | ---: | ---: |
| Bate de béisbol | 65 | 1,73 m | 1,37 m | 0,88 s |
| Machete | 45 | 1,54 m | 1,24 m | 0,58 s |

Flux da un paso y golpea con el bate a dos manos, lo que aturde durante 0,55 segundos. El machete corta en diagonal desde el hombro y aturde 0,31 segundos. Contra zombis que se arrastran, Flux flexiona las rodillas y baja el golpe. Cada ataque puede alcanzar a un zombi a mitad del movimiento. Ejecuta `MapWalker --preview-weapons` en una carpeta vacía para capturar ataques altos y bajos a 30 fotogramas por segundo (fps).

## Armas a distancia

Recoge un arma de etiqueta dorada con **F**. Para volver a equiparla, pulsa su número. Apunta con el cursor o con la mira de primera persona. Mantén pulsado el botón izquierdo para disparar en automático con la Lewis o la M249 Minimi, o haz clic para un solo disparo. Las demás armas disparan una vez por clic. Cada disparo consume una bala, cartucho o granada. Arriba a la derecha aparecen la munición cargada, la capacidad y las reservas. Pulsa **R** para recargar, incluso si queda munición. Puedes moverte mientras recargas. Cambiar de arma cancela la recarga. La escopeta introduce un cartucho por ciclo hasta llenarse o agotar las reservas. Conserva los cartuchos introducidos. Tras ganar o perder, **R** reinicia la partida.

Cada jugador tiene un cargador por arma. En cooperativo, el equipo comparte las reservas. La primera vez que recoges un arma viene cargada y con las reservas llenas. Después deja de aparecer en esa partida. Armas, cargadores y reservas pasan de una oleada a otra hasta reiniciar o cambiar de ubicación.

Las **cajas de munición** tienen una etiqueta naranja y tres barras naranjas en el radar. Pulsa **F** a menos de 1,5 metros para sumar la mitad de la capacidad de reserva de cada arma que tengas, hasta su límite. La caja permanece si todas las reservas están llenas o no tienes armas de disparo. Todos necesitan el cliente actualizado. El servidor Linux existente sirve sin cambios.

Usa `--smoke reload` en una carpeta vacía para obtener una secuencia a 24 fps de las seis animaciones de recarga. Usa `--smoke reload-fps` para imágenes en primera persona y `--smoke ammo` para la caja.

| Tecla | Arma | Daño base | Alcance | Tiempo por disparo | Carga | Reserva | Recarga |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| **4** | Pistola | 45 | 30 m | 0,36 s | 12 | 24 | 1,35 s |
| **5** | Escopeta | 40–100 | 12 m | 0,87 s | 5 | 10 | 0,68 s por cartucho |
| **6** | Pistola de balines | 16 | 18 m | 0,16 s | 20 | 60 | 1,55 s |
| **7** | Lanzagranadas | 67–135 | 27 m | 1,35 s | 1 | 4 | 2,10 s |
| **8** | Ametralladora Lewis | 32 | 36 m | 0,15 s | 24 | 48 | 2,65 s |
| **9** | M249 Minimi | 24 | 38 m | 0,10 s | 50 | 100 | 3,25 s |

Los disparos de pistola, Lewis, M249 y balines se detienen en el primer zombi. La escopeta alcanza a los zombis dentro de un cono e inflige más daño de cerca. Los impactos se registran al disparar y unas estelas breves muestran la trayectoria. Las granadas siguen un arco por efecto de la gravedad hasta el punto elegido y explotan al llegar, entre 0,4 y 1,13 segundos después según la distancia. Dañan a los zombis en un radio de 3,4 metros, con mayor efecto en el centro. Los obstáculos bloquean disparos y daños de explosión.

Ejecuta `MapWalker --smoke firstperson` en una carpeta vacía para comprobar la mira y capturar la M249, los puños, el bate y el machete a la altura de los ojos. `MapWalker --smoke guns` guarda los seis modelos de `gun4.png` a `gun9.png`. `MapWalker --smoke minimi` captura dos ráfagas y la recuperación a 60 fps de `minimi000.png` a `minimi149.png`. `MapWalker --smoke projectiles` captura pistola, escopeta y granadas a 60 fps de `projectile000.png` a `projectile215.png`.

## Ataques de Flux sin armas

Apunta y haz clic izquierdo una vez por golpe. Flux comprueba el objeto frontal más cercano a su alcance. Si está como máximo 65 cm por encima de sus pies, pisa con el pie izquierdo o derecho al azar. Ante objetivos más altos o al aire lanza un puñetazo o una patada alta al azar con uno u otro lado. Prueba el pisotón junto a una piedra a orillas del estanque del distrito sin conexión. Los árboles y paredes también cuentan. Usa **C** para ver de cerca. Mantén una tecla de movimiento para continuar al terminar el ataque. Flux mantiene la guardia diez segundos tras el último puñetazo o patada alta y después baja las manos. Al moverse abandona temporalmente la postura. Los pisotones no cambian el temporizador. Los zombis cercanos que tengas delante tienen prioridad sobre el escenario. Solo Flux y los zombis sufren daño.

Ejecuta `MapWalker --preview-guard` en una carpeta vacía para capturar la guardia y su final a 15 fps. `MapWalker --preview-strikes` muestra los seis movimientos a 30 fps de `strike000.png` a `strike191.png`.

## Sobrevivir a los encuentros

Supera diez niveles en el mapa elegido. Cada nivel empieza con ocho segundos para recoger suministros. Abajo a la izquierda se indican el nivel, los zombis restantes, la salud y las bajas totales. Tres segundos después de la última baja empieza el nivel siguiente donde estés. Conservas salud y armas. Elimina a los 95 zombis para ganar. Pulsa **R** tras ganar o perder para empezar otra partida.

El nivel 1 tiene cinco zombis. Cada nivel añade uno y aumenta la velocidad de movimiento un 5 % de la velocidad base. Los zombis de pie ganan 10 puntos de salud (HP) y 2 de daño por nivel. Los que se arrastran ganan 6 HP y 1 de daño. En el nivel 10 hay 14 zombis al 145 % de la velocidad base.

Los zombis se reparten por calles y espacios abiertos cercanos, normalmente a entre 16 y 53 metros. En zonas estrechas pueden aparecer más cerca. Los errantes te ven a 14 metros, las patrullas a 11 y los guardias de suministros a 8. Quienes aún no han visto a nadie abandonan progresivamente sus puestos o recorridos para buscar al jugador más cercano aunque todos estén quietos. En el nivel 1 la primera búsqueda empieza entre 6 y 8,5 segundos después de aparecer. Se suma otro zombi cada 3,5 segundos aproximadamente. Las oleadas posteriores acortan los plazos. Los zombis que buscan caminan o se arrastran, comprueban la posición del jugador más cercano cada 2 a 4 segundos y rodean obstáculos. Si te ven cerca, pueden perseguirte enseguida. Si te alejas más de 115 metros, pueden trasladarse a la nueva zona con la salud restante.

El radar gira con la cámara. Los cuadrados dorados indican armas, los anillos dorados nuevos desbloqueos, las barras naranjas munición, las cruces verdes botiquines y los puntos rojos zombis. Un anillo alrededor de un zombi indica que te persigue. El radar empieza con un radio de 55 metros y mantiene a los enemigos lejanos en el borde. Ejecuta `MapWalker --smoke patrol` para ver una oleada en curso.

Mantén **Mayús** para huir o escóndete tras un edificio. Las barras rojas muestran la salud de los enemigos cercanos. Una amarilla se llena cuando un zombi prepara un ataque. Los de pie arañan, golpean o muerden. Los que se arrastran atacan con un brazo o se lanzan hacia delante. Alternan movimientos en ataques consecutivos. Sal de su alcance o acierta un golpe para interrumpir el ataque.

Los impactos confirmados salpican sangre en la dirección del golpe. Las gotas caen al terreno y desaparecen en tres segundos. Bajo cada personaje caído se extiende un charco. Los de los zombis se reducen durante el último segundo antes de desaparecer el cuerpo. El de Flux permanece hasta reiniciar el encuentro. Ejecuta `MapWalker --preview-blood` en una carpeta vacía para capturar dos ejemplos de combate a 30 fps.

Flux se inclina hacia atrás ante un golpe frontal, hacia delante si le golpean por detrás y se dobla si le ataca un zombi a ras de suelo. Estas reacciones conservan el ritmo de movimiento y ataque. Al agotarse la salud cae de espaldas antes del aviso de derrota. Pulsa **R** para reintentar o **M** para elegir lugar. Ejecuta `MapWalker --preview-damage` en una carpeta vacía para capturar 165 fotogramas a 30 fps.

Flux empieza con 100 HP. En el nivel 1, los zombis de pie tienen 80 HP y hacen 15 de daño. Los puñetazos hacen 32 y las patadas altas 50. Los que se arrastran tienen 50 HP y hacen 10 de daño. Sin armas, el clic izquierdo elige automáticamente un pisotón de 50 de daño contra uno cercano. El golpe requiere una trayectoria despejada y un objetivo al alcance en el instante de contacto. Los de pie retroceden o se tambalean. Un golpe mortal los derriba hacia atrás o de rodillas y después boca abajo. Los que se arrastran se encogen o caen donde están. Los caídos ya no bloquean el paso ni reciben golpes. Los cuerpos desaparecen a los 7–13 segundos o al acabar la oleada. Los eliminados no vuelven a esa oleada.

Pulsa **M** para pausar en solitario. Tras perder, pulsa **R** para reiniciar o vuelve a la sala y elige **Locations** en la biblioteca. Una nueva ubicación reinicia salud, bajas y enemigos. Ejecuta `MapWalker --check-battle` en una carpeta vacía para capturar un encuentro sin conexión.

## Botiquines

Busca cruces verdes a menos de 15 metros. Acércate a menos de 1,5 metros y pulsa **F** para consumir el objeto. El aviso sobre la barra de salud muestra cuántos HP recuperarás. Flux usa el objeto accesible más cercano hasta alcanzar 100 HP. Con la salud completa el objeto permanece en el suelo.

| Material | Recuperación |
| --- | ---: |
| Rollo de venda | 10 HP |
| Vendaje de campaña | 20 HP |
| Bolsa de curas | 30 HP |
| Maletín de primeros auxilios | 40 HP |
| Bolsa de emergencias | 50 HP |

## Progresión por niveles

Empiezas con los puños. Recoge armas con **F** para conservarlas durante la partida. Cada arma nueva aparece a unos 5–9 metros del inicio de la oleada. En el nivel 1 también hay un bate cerca. Las armas que dejes atrás vuelven en niveles posteriores. Cuando ya tienes todas las disponibles, una caja de munición ocupa el lugar más cercano. Los demás suministros pueden estar a 45 metros. En calles estrechas pueden aparecer más cerca.

| Nivel | Armas nuevas | Cajas de munición | Salud disponible | Daño a distancia |
| ---: | --- | ---: | --- | ---: |
| 1 | Bate y pistola de balines | 0 | 10 | Base |
| 2 | Pistola | 1 | 10 | +5% |
| 3 | Machete | 1 | 10 + 20 | +10% |
| 4 | Escopeta | 1 | 10 + 20 | +15% |
| 5 | — | 2 | 20 + 30 | +20% |
| 6 | Ametralladora Lewis | 2 | 20 + 30 | +25% |
| 7 | — | 2 | 30 + 40 | +30% |
| 8 | M249 Minimi | 3 | 30 + 40 | +35% |
| 9 | Lanzagranadas | 3 | 40 + 50 | +40% |
| 10 | — | 3 | 30 + 40 + 50 | +45% |

Cada nivel suma un 5 % del daño base a distancia. El juego aplica la bonificación tras reducir el daño según la distancia al objetivo o al centro de la explosión y redondea al entero más cercano. El daño cuerpo a cuerpo permanece constante. En cooperativo, el anfitrión controla los suministros y el daño de todos.

Ejecuta `MapWalker --smoke packs` o `MapWalker --smoke level` en una carpeta vacía para capturar los modelos de suministros o el comienzo del nivel en `smoke.png`.

## Exploración continua

Puedes desplazarte sin interrupciones en plazas públicas, salas sociales privadas, exploración local y supervivencia individual o multijugador. Jugadores, enemigos, objetos y proyectiles comparten coordenadas a través de los límites entre secciones. Usad versiones compatibles para explorar juntos. El servidor recibe posiciones relativas al punto de inicio para que la voz de proximidad funcione entre secciones.

Al empezar a jugar, se preparan en segundo plano las ocho secciones vecinas de 500 m para cubrir una zona de 1,5 × 1,5 km. Esta zona se desplaza contigo. Al volar, se prepara una sección adicional en la dirección de vuelo. Cada cámara descarta las secciones fuera de su campo de visión y ajusta el detalle de edificios y árboles según su tamaño en pantalla. La pantalla muestra tus coordenadas. Puedes cruzar un borde cargado sin reaparecer ni abrir el menú. El distrito sin conexión se repite sin solicitudes de red.

El juego conserva en memoria la sección actual y hasta ocho vecinas, más una adicional al pilotar. En supervivencia multijugador el anfitrión mantiene además las secciones próximas a cada compañero para gestionar combate y colisiones. Un único proceso de trabajo en segundo plano obtiene secciones próximas y los datos de elevación necesarios. En tierra, una descarga lenta puede detenerte temporalmente en un borde. Puedes seguir caminando en otra dirección. Mientras estés cerca, los fallos se reintentan a los cinco segundos y la espera se duplica hasta un minuto. Al cambiar de destino se descartan resultados obsoletos. La caché permanece en disco hasta que la retires manualmente.

La cuadrícula usa una proyección local centrada en la latitud elegida. En viajes muy largos hacia el norte o sur disminuye gradualmente la precisión de la escala. Siguen vigentes las restricciones de los polos y la línea internacional de cambio de fecha. Las descargas vecinas incluyen un margen de 20 m por lado para captar elementos que cruzan el límite. Las elevaciones coinciden en los bordes, pero las diferencias de cobertura pueden afectar a edificios, árboles y costas.

Ejecuta `MapWalker --smoke edge` para capturar una unión de secciones sin conexión. `MapWalker --check-stream 37.8024 -122.4187` carga San Francisco y su sección oriental, compara todo el borde y lo cruza en ambos sentidos. Puede descargar datos que falten. La prueba HTTP local comprueba los reintentos y la reutilización sin conexión sin contactar con proveedores públicos.

## Datos de los mapas

### Paisaje local

Mientras se carga la elevación de cada sección real, MapWalker busca fotografías de calles en `maps/streets/`. Si no las encuentra, envía el centro de la sección a [KartaView](https://kartaview.org/doc/faq) y solicita hasta cuatro imágenes públicas con difuminado de su red de distribución. Puede hacerlo incluso con mapas antiguos guardados. No hace falta cuenta ni token. Las peticiones de fotos comparten un tiempo límite de cinco segundos. Configura `MAPWALKER_STREETS_OFFLINE=1` para usar solo fotos en caché. Usar un servidor Overpass personalizado desactiva el muestreo de calles. La demostración funciona sin conexión.

Durante la carga del mapa, MapWalker ejecuta [CLIP ViT-B/32](https://huggingface.co/Xenova/clip-vit-base-patch32) en tu equipo. Compara recortes amplios y cerrados de ambos lados de la calle con descripciones de elementos arquitectónicos y formas de árboles. Guarda las puntuaciones según el contenido de la foto en `maps/streets/*.clip2`. En otra visita puede evitar la descarga y el análisis. El juego nunca sube fotos para analizarlas.

Las coincidencias claras influyen en objetos visibles hasta 85 metros en la dirección de la cámara. Pueden aparecer fachadas de ladrillo o piedra con ventanas de guillotina, balcones de hierro, miradores salientes, hileras de casas estucadas, muros cortina y frontones en edificios bajos con cubierta inclinada estimada. Hay palmeras, pinos, árboles columnares y copas anchas redondeadas. Tienen prioridad los datos explícitos del mapa sobre árboles, acabados, plantas de edificios, alturas y cubiertas. Son estimaciones visuales. No permiten confirmar especies, épocas arquitectónicas ni la correspondencia exacta entre una foto y un edificio. Ante la duda se conservan las formas generadas y el muestreo local de color.

Si se conocen la orientación, el campo de visión y la precisión del GPS, el juego también comprueba qué paredes son visibles y adapta fotos bien encuadradas a un máximo de ocho paredes por sección. Supone que la cámara está nivelada a 1,8 m del suelo. Los coches, la vegetación, la luz, los errores de GPS y la inclinación desconocida afectan al resultado. Si falta el campo de visión, se suponen 80 grados al comparar direcciones y se omite la proyección exacta en paredes. Si faltan datos se conserva el paisaje generado.

Pulsa **F7** en el mundo para ver los créditos. Las fotos de calle y texturas rectificadas proceden de colaboradores de KartaView bajo [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) y las [condiciones de KartaView](https://kartaview.org/terms). Al compartir imágenes adaptadas, conserva la atribución y la obligación de compartir bajo la misma licencia.

Cada archivo `.kv` guarda los JPEG elegidos, créditos y metadatos de cámara de una sección, o deja constancia de que no hay cobertura válida. Las solicitudes fallidas pueden repetirse en otras visitas. Estos archivos revelan lugares visitados y no caducan automáticamente. Para actualizar una sección, saca su archivo de la carpeta. `--fetch LAT LON` muestra el estado de la caché, las cantidades de muestras y paredes con proyección y los valores RGB (cero indica que no hay estimación de color). `--check-facades` comprueba la orientación de texturas en la tarjeta gráfica.

Ejecuta `MapWalker --smoke scenery` para generar una calle de prueba y comparar resultados. `--fetch LAT LON` también indica cuántas fotos se clasificaron, cuántas usaron puntuaciones guardadas y cuántos objetos recibieron una forma estimada.

### Compilar con visión local

Con la visión activada, al configurar CMake en Windows x64 se descargan ONNX Runtime 1.22.0 y el modelo de imágenes cuantizado y se comprueba su SHA-256. Se copian junto al ejecutable con los vectores de etiquetas y las licencias. Para recompilar sin conexión conserva `build/ort.zip` y `build/vision.onnx`. Otras plataformas pueden usar `-DMAPWALKER_VISION=ON -DORT_ROOT=/path/to/onnxruntime` con un entorno de ejecución nativo compatible. Usa `-DMAPWALKER_VISION=OFF` para compilar sin el clasificador.

Jugar no requiere instalar Python. Para cambiar las etiquetas, actualiza `assets/scenery_labels.py` y los índices correspondientes en `vision.cpp` y cambia el sufijo de versión de la caché de puntuaciones. Con NumPy, ONNX Runtime y tokenizers instalados, ejecuta `python assets/scenery_labels.py build` tras guardar `tokenizer.json` y `onnx/text_model_quantized.onnx` del mismo repositorio del modelo como `build/tokenizer.json` y `build/text.onnx`. El script verifica ambos archivos mediante sus hashes y genera `assets/scenery.bin`.

### Planos de calles

Al elegir un lugar sin caché, el juego envía los límites de un cuadrado de 500 m de lado. Al acercarte a los bordes envía automáticamente los límites de las secciones cercanas que faltan. Por defecto consulta el [servicio Overpass de VK Maps](https://maps.vk.com/osm/tools/overpass/). Para cambiar de proveedor, asigna a `MAPWALKER_OVERPASS` la URL de un intérprete Overpass de confianza. Los servidores públicos pueden rechazar solicitudes o no estar disponibles. Consulta las [políticas de los servidores](https://wiki.openstreetmap.org/wiki/Overpass_API#Public_Overpass_API_instances) antes de ampliar el despliegue. Para producción usa un proveedor dedicado o tu propia instancia.

El juego conserva las respuestas XML válidas en `maps/` dentro de la carpeta de trabajo. Vuelve a las mismas coordenadas para jugar sin conexión. Los mapas nuevos usan el sufijo `.v2.xml`. Los antiguos `.xml` funcionan sin conexión, aunque pueden faltar partes de edificios. Para actualizar un lugar, mueve ambas versiones de esas coordenadas fuera de `maps/` antes de seleccionarlo. La caché revela las coordenadas visitadas.

Datos cartográficos © [colaboradores de OpenStreetMap](https://www.openstreetmap.org/copyright), disponibles bajo la Open Database License. El distrito sin conexión se genera localmente.

## La Laguna y Santa Cruz de Tenerife

Elige **Iglesia de la Concepción** para ver la plaza peatonal o **Catedral de La Laguna** para la plaza de los Remedios. En **Santa Cruz de Tenerife** empiezas en la plaza de España frente al Cabildo. Aléjate o acerca la cámara para salir del encuadre inicial. La [historia municipal del Cabildo](https://www.santacruzdetenerife.es/web/noticias-y-agenda/cronista-oficial/cronicas/detalle-cronica/bic-xxii-cabildo-insular) y la de la [plaza de España](https://www.santacruzdetenerife.es/web/servicios-municipales/atencion-ciudadana/omic/noticias/noticia/plaza-espana) sirvieron de referencia para las arcadas, la torre del reloj, el monumento y las columnatas.

La Concepción tiene tres naves, cubiertas de capillas, una galería de madera y una torre cuadrada de piedra con cuatro esferas de reloj, campanario abierto y mirador octogonal. El [servicio educativo de Canarias](https://www3.gobiernodecanarias.org/medusa/ecoescuela/recursosdigitales/files/formidable/6/parroquia-de-la-concepcion-la-laguna.pdf) describe la iglesia y la torre. La arquería superior alcanza unos 28 m en el juego, con cubierta y cruz encima. La [descripción de la torre](https://blogdesemi.blogspot.com/2011/03/torre-de-la-concepcion.html) orientó la distribución de los vanos. Las guías municipales de [Nava](https://turismo.aytolalaguna.es/palacio-de-nava/), [Salazar](https://turismo.aytolalaguna.es/palacio-salazar/) y [Lercaro](https://turismo.aytolalaguna.es/palacio-lercaro/) sirvieron de referencia para las calles históricas.

Las plantas, el número de pisos y los años de construcción proceden de la [Dirección General del Catastro del Ministerio de Hacienda de España](https://www.catastro.hacienda.gob.es/INSPIRE/Buildings/38/38023-SAN%20CRISTOBAL%20DE%20LA%20LAGUNA/A.ES.SDGC.BU.38023.zip), autora y propietaria de los datos de edificios INSPIRE de La Laguna (38023) y [Santa Cruz de Tenerife (38900)](https://www.catastro.hacienda.gob.es/INSPIRE/Buildings/38/38900-SANTA%20CRUZ%20DE%20TENERIFE/A.ES.SDGC.BU.38900.zip). MapWalker combina esos registros con OpenStreetMap. Si varios edificios catastrales caben en una manzana grande sin nombre, el juego puede separar las casas y los patios. En otros casos conserva los contornos del mapa y completa las alturas ausentes con el número de plantas predominante. Se estiman las alturas, perfiles de tejados, colores, balcones, ventanas y mobiliario urbano. El levantamiento cubre ambos municipios. Los edificios sin contorno en el mapa pueden aparecer donde su planta catastral no invada otros edificios, agua o vías. Las construcciones auxiliares pequeñas se simplifican u omiten. Las calles siguen cargándose en secciones de 500 m y las secciones sin caché necesitan conexión.

CMake copia `assets/tenerife.bin` junto al ejecutable. Para actualizarlo con Python 3.10 o posterior, pyproj y Shapely 2.1 o posterior, ejecuta `python assets/laguna_survey.py A.ES.SDGC.BU.38023.zip A.ES.SDGC.BU.38900.zip` y recompila. Desde la carpeta que contiene las nueve secciones guardadas en `maps/*.v2.xml`, ejecuta `MapWalker --check-district` para comprobar las mallas de los edificios sin conexión.

Elige **Catedral de La Laguna, Tenerife** para empezar en la plaza frente a la catedral. La vista inicial se amplía para incluir la linterna y ambos campanarios. Aléjate o acerca la cámara para volver al encuadre normal. MapWalker usa el contorno de OpenStreetMap para las colisiones y un modelo exterior original basado en la [fotografía municipal de turismo](https://turismo.aytolalaguna.es/iglesia-catedral-de-san-cristobal-de-la-laguna/). La plaza tiene palmeras de abanico, bancos por parejas, parterres con bordes de piedra y un acceso pavimentado. En la calle de enfrente se usan las plantas del mapa con ventanas, escaparates y la fachada del Ateneo personalizados. La [referencia de la plaza](https://airial.travel/attractions/spain/la-laguna/plaza-de-los-remedios-CZCvTgNj) orientó los acabados. Las alturas de las torres, el mobiliario y los detalles de fachada son aproximaciones visuales. Ejecuta `MapWalker --check-laguna` para comprobar el punto de aparición y proyectar la malla de la catedral en la cámara inicial sin abrir una ventana.

## Elevación y pendientes

Elige **San Francisco** para recorrer las curvas de Lombard Street. La copia de desarrollo de Windows puede tener en caché los mapas y datos de elevación de esta zona, su vecina oriental y París. El distrito ficticio sin conexión permanece plano.

Para una ubicación real, el juego busca teselas de elevación en `maps/`. Solicita las que faltan por su número geográfico al [conjunto de datos AWS Terrain Tiles](https://registry.opendata.aws/terrain-tiles/) con la [codificación PNG Terrarium](https://github.com/tilezen/joerd/blob/master/docs/formats.md). Así el proveedor conoce la zona aproximada incluso si las calles ya estaban en caché. Configura `MAPWALKER_TERRARIUM` como `offline` para usar solo elevaciones guardadas o indica otra URL base de Terrarium de confianza. Cada tesela ausente puede añadir hasta seis segundos por petición. Si la cobertura es incompleta, el juego indica en pantalla que ha recurrido a terreno plano.

La elevación es aproximada. El juego interpola los píxeles originales en una cuadrícula de 10 m sin exageración vertical. Terreno, jugador, carreteras y parques comparten las alturas de los triángulos. La velocidad depende de la distancia a lo largo de la pendiente. Los pisos permanecen horizontales y los cimientos se prolongan cuesta abajo. Los estanques usan la altura media de la orilla con una transición en los márgenes. El mar mantiene el mismo nivel entre secciones. Para los reflejos se usa un nivel de agua visible por fotograma. Las pendientes pronunciadas, muros de contención y escalones pueden diferir de la calle real.

Consulta los [créditos de terreno de Mapzen](https://github.com/tilezen/joerd/blob/master/docs/attribution.md). En EE. UU. se usa USGS 3DEP, con GMTED2010 y SRTM globales por cortesía del Servicio Geológico de Estados Unidos. En Europa se usan capas EU-DEM producidas con datos e información de Copernicus financiados por la Unión Europea. Datos del Reino Unido © Environment Agency, derechos de autor o de base de datos de 2015. Todos los derechos reservados.

## Generación de edificios

Elige **Paris** y aleja la cámara para ver la catedral y las secciones de sus cubiertas. La muestra local de París combina las calles y contornos originales con una extracción independiente de partes de edificios de OpenStreetMap. Las consultas de entradas y relaciones agotaron el tiempo de espera. Las descargas nuevas solicitan ambas. Tras un error de puerta de enlace, la consulta simplificada conserva las partes de edificios y omite entradas y relaciones.

El importador de `architecture.cpp` lee [OpenStreetMap Simple 3D Buildings](https://wiki.openstreetmap.org/wiki/Simple_3D_Buildings). Une anillos de multipolígonos, recorta los patios tanto en los tejados como en la geometría de colisión y conserva las partes elevadas. Las partes a nivel del suelo que cubren al menos el 85 % del contorno en una cuadrícula de muestreo lo sustituyen. Los datos incompletos o superpuestos pueden dejar superficies duplicadas o huecos. Una altura libre de 2,4 m permite pasar bajo secciones elevadas.

La altura indicada en el mapa tiene prioridad sobre las estimaciones por plantas y niveles de cubierta. El generador usa la forma, altura, ángulo, orientación y dirección del tejado cuando son compatibles. Las cubiertas planas, a dos aguas, a un agua, a cuatro aguas, piramidales, de doble pendiente, abuhardilladas, cónicas y las cúpulas son aproximaciones. Las plantas irregulares pueden tener cumbreras simplificadas. Los colores del mapa tiñen la superficie y las etiquetas de material eligen la textura. Los nodos de entrada sitúan las puertas si coinciden con un vértice del contorno.

Cuando faltan etiquetas, MapWalker compara edificios de uso similar en un radio de 120 metros dentro de la sección cargada. Usa la mediana de al menos tres estimaciones de plantas y una mayoría de al menos dos etiquetas coincidentes de material o cubierta. Solo intervienen datos originales del mapa. Las partes de un edificio pueden heredar los acabados de pared del contorno principal.

Los ajustes regionales cubren zonas aproximadas de París, Londres, Edimburgo, Aberdeen, San Francisco, Tokio y Tenerife. Incluyen revestimientos pintados, miradores, piedra, ventanas de guillotina, cubiertas metálicas de junta alzada, revestimiento cerámico y barandillas de balcones. En otras zonas guían el diseño el uso del edificio y los ejemplos cercanos etiquetados. El identificador de cada edificio determina sus variaciones de color. Ventanas, balcones y molduras se generan automáticamente y se ocultan los detalles finos al alejar la cámara. La generación básica funciona sin fotos ni modelos externos de monumentos. La función de [paisaje local](#paisaje-local) puede descargar fotos de calles para mejorar el resultado. El juego aún no modela interiores ni cruces de puentes.

Ejecuta `MapWalker --fetch 48.853 2.3499` para consultar los recuentos de secciones dibujadas, formas de cubierta indicadas, alturas explícitas, huecos de patios y entradas coincidentes de un lugar.

## Materiales y luz solar

Los sombreadores de escritorio GLSL 3.30 de `lighting.cpp` generan a escala métrica acabados de piedra, ladrillo, yeso, madera, hormigón, pizarra, terracota, metal de junta alzada y vidrio. Se usan las etiquetas del mapa si existen y los valores arquitectónicos predeterminados en los demás casos. Estas texturas se generan sin descargar imágenes.

El reloj controla la dirección, altura y color de la luz. Con datos en directo usa el desfase UTC local y el sol sigue las horas de salida y puesta. Si faltan, amanece hacia las 06:00 y anochece hacia las 18:00. En cooperativo el anfitrión controla el reloj y cada cliente consulta el tiempo localmente. La luz lunar, las sombras frías y algunas ventanas cálidas mantienen la visibilidad nocturna. Ejecuta `MapWalker --smoke weather` en una carpeta temporal para capturar pares de vistas en primera persona y aéreas con cielo despejado, nubes, lluvia, nieve, niebla, atardecer y noche lluviosa (weather-0.png a weather-13.png). `MapWalker --smoke night` muestra el radar y la luz a las 22:00. Un mapa de profundidad filtrado de 3072 × 3072 capta exteriores de edificios, árboles y jugador. Los edificios ocultos por la cámara siguen proyectando sombras. Ventanas y molduras reciben luz sin proyectar sombras individuales. Al alejar la cámara disminuye el detalle de las sombras. Si falla la preparación de los sombreadores o el búfer de profundidad, el juego registra un aviso y aplica un tinte a la pantalla al anochecer.

## Paisaje

Las solicitudes nuevas incluyen [líneas de costa de OpenStreetMap](https://wiki.openstreetmap.org/wiki/Tag:natural%3Dcoastline). El juego rellena el lado marítimo de cada costa e impide caminar sobre el agua. En cachés antiguas fuera de Santa Cruz y secciones sin geometría costera aún puede faltar el mar.

El puerto de Santa Cruz usa el extracto incluido `assets/santa-cruz-coast.osm` incluso con calles antiguas en caché. CMake lo copia junto al ejecutable. Fuente © [colaboradores de OpenStreetMap](https://www.openstreetmap.org/copyright), bajo la [Open Database License](https://opendatacommons.org/licenses/odbl/1-0/). La consulta Overpass fue `[out:xml][timeout:20];way[natural=coastline](28.450,-16.265,28.488,-16.215);out geom;`. Ejecuta `MapWalker --smoke harbour` con las secciones de Santa Cruz y del puerto oriental disponibles para comprobar las colisiones del muelle y capturar `harbour.png` y `harbour-overhead.png`.

Elige **Offline district** y camina hacia el noreste desde el cruce inicial para encontrar un estanque de jardín. El sombreado distingue adoquines, caminos de grava, asfalto, césped y tierra. Las etiquetas de superficie reconocidas de OpenStreetMap prevalecen sobre los valores predeterminados de las vías.

Las descargas completas solicitan árboles individuales, bosques y zonas de césped. Las cachés antiguas y los reintentos simplificados pueden carecer de estos datos. Tienen prioridad las posiciones, alturas y etiquetas de hojas aciculares del mapa. El juego completa las zonas verdes poco cartografiadas con árboles en posiciones reproducibles que evitan vías, edificios y agua. Tanto los troncos del mapa como los generados bloquean el paso. Puedes caminar bajo las copas. Un tocón corto señala el punto de colisión cuando las hojas ocultarían al jugador.

El agua visible refleja la geometría cercana a media resolución, con ondulaciones animadas y destellos solares. Rocas y hierba decoran las orillas de los parques. Las colisiones con el agua se basan en los polígonos del mapa. Todavía no se importan ríos y lagos grandes representados únicamente mediante relaciones multipolígono.

Ejecuta `MapWalker --smoke pond` para una captura del jardín sin conexión en una ventana oculta o `MapWalker --check-water` para comprobar en la GPU los reflejos y la animación.

## Pruebas de gráficos y rendimiento

Ejecuta `MapWalker --benchmark` en una carpeta vacía para medir el tiempo por fotograma sin límite de fps en la calle, el estanque, la vista general, una avenida en primera persona y un vuelo. Las dos últimas vistas usan nueve secciones cargadas. Cada vista usa seis fotogramas de preparación, mide 36 a 1280 × 800 y guarda una captura. Los tiempos de dibujo y sombras miden el envío de trabajo desde la CPU, incluidas las esperas del controlador. La prueba excluye combates en curso y descargas de red. El juego normal mantiene el límite de 60 fps.

Usa `--smoke streetlights` para ver una calle de noche. Ejecuta `--smoke region` y `--smoke region-night` en carpetas separadas para comparar un vuelo de día y de noche sobre un mapa sintético. `--check-flight-overview LAT LON` mide la cobertura y puede descargar una vista regional si no está en la caché.

Ejecuta `MapWalker --check-layers` con un entorno gráfico disponible para comprobar píxeles de carreteras y aceras en 24 vistas aéreas. También comprueba que en primera persona las carreteras queden ocultas tras las crestas y visibles en pendientes abiertas. La prueba muestrea asfalto en seis recorridos en primera persona cerca de bordes de teselas, incluidas carreteras lejanas, para detectar destellos del pavimento inferior. Usa `MapWalker --smoke 44.2704946 -71.3033045 0.58 firstperson -0.32` para revisar el terreno desde la cima de Nuevo Hampshire con giro horizontal e inclinación en radianes. `MapWalker --smoke 48.853 2.3499 0.58 115` captura París con el giro en radianes y la altura de la vista ortográfica en metros.

Ejecuta `MapWalker --check-lighting` para verificar en la GPU direcciones opuestas de luz solar, contraste de sombras y una pared de piedra con textura. Un último argumento opcional de `--smoke` fija el ángulo solar en radianes. Por ejemplo, `MapWalker --smoke 48.853 2.3499 -1.05 180 -2.15` muestra una vista amplia de la catedral.

## Editar a Flux

Flux camina a 1,8 m/s y corre a 5,6 m/s con Mayús. Acorta la zancada al desplazarse de lado o hacia atrás y cambia el peso antes de golpear. El juego ajusta los pies a la pendiente y controla cuatro tramos elásticos de cada faldón del abrigo según la zancada y la velocidad de giro. Para repetir una comprobación visual, ejecuta `MapWalker --preview-gait` en una carpeta vacía. Genera 165 fotogramas, de `gait000.png` a `gait164.png`, a 30 fps, con un giro y una parada.

Abre `assets/Flux.blend` y pulsa Espacio para ver el esqueleto básico. Edita las mallas y los colores de los materiales del visor manteniendo cada malla vinculada a su articulación original. Aplica los modificadores antes de exportar. El juego controla sus propios ciclos de marcha y carrera en `character.cpp`.

Guarda la escena y ejecuta estos comandos desde la carpeta del proyecto con Blender en PATH.

```sh
blender --background assets/Flux.blend --python-exit-code 1 --python assets/export_flux.py
cmake --build build --config Release
```

El juego incorpora la malla generada. Los jugadores no necesitan Blender. Ejecuta `MapWalker --smoke flux` para guardar una vista previa sin conexión en `smoke.png`. El generador independiente `assets/flux.py` recrea la escena original y **sobrescribe tanto el archivo de Blender como la malla**.

## Biblioteca de zombis

Abre `ZombieGallery.cmd` junto al ejecutable de Windows o ejecuta `MapWalker --zombies`. Pulsa **P** para alternar entre los ocho personajes y un primer plano de los tres agentes. **1**, **2** y **3** muestran Walk (caminar), Run (correr) y Crawl (arrastrarse). Los ataques de pie son **4** Swipe (zarpazo), **5** Slam (golpe) y **6** Bite (mordisco). Para ataques a ras de suelo usa **7** Rake (arañazo) y **8** Snap (embestida). Pulsa **Tab** para ver reacciones. Usa **1** Recoil (retroceso), **2** Stagger (tambaleo) y **3** Flinch (sacudida) para impactos, o **4** Fall (caída), **5** Buckle (caer de rodillas) y **6** Collapse (desplome) para muertes. Elige **7** Idle para guardias de pie u **8** Rest para zombis inmóviles en el suelo. Mantén **Q/E** para girar, pulsa **Espacio** para pausar y **Esc** para salir. La galería se ejecuta aparte del mapa en juego.

| Personaje | Marcha | Carrera | Arrastre |
| --- | --- | --- | --- |
| Shiver | Cojea y arrastra el pie izquierdo | Carga irregular | Tirón corto con la izquierda |
| Haze | Encorvado y nervioso | Extiende los brazos alternativamente a gran velocidad | Avance rápido y abierto |
| Chime | Rígido con los brazos extendidos | Pasos cortos y rígidos | Se impulsa con ambas manos |
| Shroud | Zancada vacilante | Carrera a saltos | Tirones largos alternos |
| Murk | Balanceo marcado de hombros | Carga con pisadas fuertes | Arrastre amplio y oscilante |
| Municipal Patrol | Avanza con el brazo izquierdo | Carga rápida y sesgada | Avance asimétrico |
| Metropolitan Response | Postura con los codos doblados | Se inclina hacia delante | Avance corto con apoyo firme |
| Rural Guard | Balanceo desigual de brazos | Carga larga y pesada | Tirones largos con torsión |

Los tres agentes infectados pertenecen a unidades ficticias con uniformes y emblemas propios de MapWalker. Cada nivel mezcla los ocho tipos. Cualquier agente puede aparecer desde el nivel uno. Cuando la oleada llega a ocho zombis aparecen todos los tipos. Los tres agentes mantienen los mismos cinco ataques, con poses y tiempos distintos alrededor del fotograma de contacto común. Municipal Patrol usa un revés, golpe diagonal de martillo, agarre del cuello de la ropa, arañazo lateral y embestida lateral. Metropolitan Response usa un codazo, empujón a dos manos, mordisco con agarre, arañazo recto y embestida frontal. Rural Guard usa un corte ascendente, golpe a dos puños, mordisco con giro, arañazo ascendente y embestida con torsión.

En `assets/zombies` cada personaje tiene un esqueleto editable de Blender y un GLB con tres ciclos de movimiento, dos de reposo, cinco ataques, tres reacciones a impactos y tres muertes. Cada ataque dura un segundo y el contacto ocurre en el fotograma 14 de 30. Abre un archivo de Blender, selecciona la armadura y elige una acción en el editor de acciones de la hoja de tiempos (Dope Sheet → Action Editor). La línea de tiempo comienza en cero y usa inicialmente la duración de Walk. Ajusta el final al último fotograma clave de la acción elegida para ver el ciclo completo. Exporta todas las acciones con colores de vértices a 30 fps. Ejecutar `blender --background --factory-startup --python-exit-code 1 --python assets/zombies.py` **regenera y sobrescribe los ocho pares**. Añade `-- MunicipalPatrol MetropolitanResponse RuralGuard` para regenerar solo los agentes. Recompila para copiar los GLB junto al ejecutable.

El juego usa un objeto `Zombie` por cada instancia con pose independiente y un contexto gráfico activo. Llama una vez a `load` con el tipo y un sombreador compatible, a `pose` con el movimiento y el tiempo transcurrido en segundos y a `draw` con la posición y la orientación en grados. El código que llama controla el desplazamiento. Mantén el sombreador hasta destruir las instancias.

Ejecuta `python assets/test_zombies.py` para verificar los 128 clips exportados y comparar los ataques de los agentes. `MapWalker --check-officers` muestra primeros planos de los tres esqueletos nuevos. Con un contexto gráfico, `MapWalker --check-zombies` genera un PNG por modo. `MapWalker --preview-zombies` escribe 768 PNG numerados a 24 fps. Usa `MapWalker --preview-reactions` para generar solo los 288 fotogramas de impactos y muertes. Ejecuta estas pruebas en una carpeta de salida vacía.
