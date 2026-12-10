# Tablero D&D

**Tablero virtual 3D para Game Masters de Dungeons & Dragons 5e.** Prepara tus campañas, monta los escenarios
y dirige la partida moviendo figuras 3D animadas sobre el mapa. Gratis y de código abierto (GPL-3.0).
Windows y Linux, sin instalar nada. En español e inglés.

> **Beta.** Haz copia de seguridad de las carpetas `campanas/` y `personajes/` que se crean junto al programa.

![Figuras en el tablero](docs/capturas/figuras.jpg)

## Qué incluye

- **Aventuras listas para jugar**: 5 aventuras con mapas, enemigos, personajes pregenerados y notas para el DM
  (texto para leer, trucos, recompensas). Elige una, lee de qué trata y a jugar.
- **Mundos**: D&D clásico (SRD 5.2.1) y *World of Warcraft 5e* (conversión fan-made): 21 razas y subrazas
  y 13 clases (chamán, caballero de la muerte, cazador...). También puedes crear el tuyo.
- **18 razas en 3D** con sus rasgos físicos (orejas élficas, colmillos de orco, cuernos, hocicos, colas...),
  en versión masculina y femenina, con **equipo visible** que cambias desde la ficha: armaduras de tela,
  cuero, malla o placas, cascos, capuchas, capas, escudo y 8 armas.
- **Animaciones**: caminar al mover la ficha, atacar, recibir golpes, caer a 0 PG, hablar e interactuar.
- **Fichas con las reglas del SRD 5.2.1**: características, habilidades, CA, PG, subida de nivel,
  salvaciones de muerte, cansancio, estados.
- **Combate**: iniciativa, turnos, movimiento con terreno difícil, regla de medir, daño y curación.
- **Dados 3D** que ruedan por el tablero.
- **Editor de mapas**: terrenos, alturas, árboles, muros, puertas y objetos; vista del DM y vista de jugadores.
- **Personajes entre campañas**: un personaje puede viajar a otra campaña (vuelve al nivel inicial y solo si
  su raza existe en ese mundo). El visor muestra a qué campañas ha asistido cada uno, con su retrato.
- **Glosario de reglas (F2)** con buscador: 195 entradas para resolver dudas en mitad de la partida.

| | |
|---|---|
| ![Aventuras](docs/capturas/aventuras.jpg) | ![Tablero](docs/capturas/tablero.jpg) |
| ![Ficha](docs/capturas/ficha.jpg) | ![Glosario](docs/capturas/glosario.jpg) |

![Razas con equipo](docs/capturas/razas.jpg)

## Descargar y jugar

Descarga la última versión desde **Releases**:

- **Windows 10/11** (64 bits): `TableroDnD-windows-x64.zip` → descomprime y abre `TableroDnD.exe`.
  Si SmartScreen avisa, pulsa *Más información* → *Ejecutar de todas formas* (el ejecutable no está firmado).
- **Linux** (64 bits): `TableroDnD-linux-x64.tar.gz` → descomprime y ejecuta `./TableroDnD`.
  Necesita OpenGL 3.3.

Teclas: **F1** ayuda · **F2** glosario · **N** notas del DM · **V** vista de jugadores · **G** cuadrícula.

---

# Para desarrolladores

## Tecnología
- **Motor:** C++17 + [raylib](https://www.raylib.com/) (ligero y rápido, carga glTF directamente)
- **Modelos:** Blender 5.x, estilo low-poly, exportados a `.glb`
- **Compilación:** CMake
  - Linux: gcc/g++
  - Windows: compilación cruzada desde Linux con mingw-w64 (genera `.exe`)

## Estructura prevista
```
DnD-Tablero/
├── manuales/      SRD 5.2.1 (reglas D&D 2024/2025, CC-BY-4.0) EN + ES
├── assets/        modelos .glb exportados de Blender
├── blender/       scripts Python que generan los modelos low-poly
├── src/           código C++
└── build/         linux/ y windows/
```

## Dependencias de compilación (Ubuntu)
```
sudo apt install cmake ninja-build mingw-w64 \
  libgl1-mesa-dev libx11-dev libxrandr-dev libxi-dev libxcursor-dev libxinerama-dev libasound2-dev
```

## Licencias
- `manuales/*SRD_CC_v5.2.1.pdf`: System Reference Document 5.2.1 de Wizards of the Coast, licencia CC-BY-4.0.

## Publicar una versión (GitHub)

Al subir una etiqueta `v*`, `.github/workflows/release.yml` compila Linux + Windows y crea la *release*
en este mismo repositorio con `TableroDnD-windows-x64.zip`, `TableroDnD-linux-x64.tar.gz` y `SHA256SUMS.txt`
(nombres fijos, para que los enlaces de descarga de la tienda apunten siempre a la última versión).

```
# 1. subir VERSION en CMakeLists.txt y editar NOTAS-VERSION.md
git commit -am "Versión 0.2.0"
git tag v0.2.0
git push origin main v0.2.0
```
Paquetes en local: `herramientas/empaquetar.sh` (deja todo en `dist/`).

## Regenerar las figuras 3D

```
blender -b --factory-startup --python blender/generar_personajes.py -- assets/personajes exportar [razas...]
```
Requiere los cuerpos base CC0 de Quaternius en `terceros/quaternius/` (no se suben al repositorio).

## Licencia

Código y recursos propios bajo **GNU GPL-3.0** (ver `LICENSE`). Componentes de terceros y atribuciones
(raylib, Quaternius CC0, SRD 5.2.1 CC-BY-4.0, mundo WoW 5e fan-made) en `LICENCIAS-TERCEROS.md`.
