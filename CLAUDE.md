# Notas para Claude — DnD-Tablero

## Al terminar una mejora: publicar versión
Hacerlo SIEMPRE cuando se termine de mejorar el juego (petición del usuario):

1. Subir `VERSION` en `CMakeLists.txt` (`project(TableroDnD VERSION x.y.z ...)`; `VERSION_ETIQUETA` = "beta" o vacío).
2. Actualizar `NOTAS-VERSION.md` con los cambios (español e inglés).
3. Compilar y probar: `herramientas/empaquetar.sh` (Linux + Windows en `dist/`).
4. `git commit -am "Versión x.y.z"` · `git tag vx.y.z` · `git push origin main vx.y.z`
   - Repo público: https://github.com/fabianrobertomontesrodriguez6-netizen/D-D--Tablero-DM (GPL-3.0)
   - El push requiere credenciales del usuario: si falla, pedirle que haga el push con `! git ...`
     o que inicie sesión una vez con `! ~/.local/bin/gh auth login`.
5. `.github/workflows/release.yml` compila y crea la release (Latest, no pre-release) con nombres FIJOS:
   `TableroDnD-windows-x64.zip`, `TableroDnD-linux-x64.tar.gz`, `SHA256SUMS.txt`.
   No cambiar esos nombres ni marcar la release como pre-release: la tienda dejaría de encontrarla.
6. Comprobar la release: `curl -s https://api.github.com/repos/fabianrobertomontesrodriguez6-netizen/D-D--Tablero-DM/releases/latest`

## Tienda Florat Studio
- Proyecto: `/home/rocko/Escritorio/PROYECTOS/Florat Studio` (GitHub Pages, repo `Florat-Studio`).
- El juego está en `data/juegos.json` (id 2) y destacado en `data/home.json`.
- Los botones usan `releases/latest/download/<archivo>`: se actualizan solos con cada release.
  Solo hay que tocar la tienda si cambian el tamaño de descarga ("tamaño"/"nota") o la descripción.

## Requisitos del usuario
- Todo texto visible en español e inglés (`tr()` + `assets/idioma/en.txt`; comprobar con un script de claves).
- Gratis y open source (GPL-3.0); donaciones voluntarias.
- Animaciones y arte sencillos ("no es Baldur's Gate 3").
