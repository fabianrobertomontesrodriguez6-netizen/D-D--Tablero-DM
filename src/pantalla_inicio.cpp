// Pantalla de inicio: escena fija (orco contra humanos y una elfa arquera) con la cámara
// acercándose y alejándose lentamente. Tras pulsar JUGAR: menú a la izquierda y
// vista previa de la última campaña (o la elegida) a la derecha.
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>

#ifndef VERSION_JUEGO
#define VERSION_JUEGO "dev"
#endif
#include "app.hpp"
#include "aventuras.hpp"
#include "glosario.hpp"
#include "idioma.hpp"
#include "raylib.h"
#include "raymath.h"
#include "render.hpp"
#include "ui.hpp"

using namespace ui;
namespace fs = std::filesystem;

enum VistaInicio { V_INTRO, V_MENU };
enum PanelDerecho { D_PREVIA, D_CREAR, D_ELEGIR };

static struct {
    bool cargado = false;
    Escena suelo;
    Model orco{}, hacha{}, flecha{};
    VistaInicio vista = V_INTRO;
    PanelDerecho der = D_PREVIA;
    float transicion = 0;   // 0 = intro, 1 = menú
    // vista previa
    std::string previaDir;
    bool previaVisible = false;
    Campana previa;
    Escena previaEscena;
    bool previaOk = false;
    RenderTexture2D rt{};
    int rtW = 0, rtH = 0;
    // formulario de creación
    std::string nombreNueva = "Mi campaña";
    int preset = 1;
    int modoCrear = 0;      // 0 = aventura lista para jugar, 1 = campaña en blanco
    int aventura = 0;
    Scroll scrollLista, scrollAventuras;
} S;

static void CargarIntro(App& app) {
    if (S.cargado) return;
    S.cargado = true;
    std::string d = (fs::path(app.dirModelos) / "intro").string();
    S.orco = render::CargarModeloSuelto((fs::path(d) / "orco.glb").string());
    S.hacha = render::CargarModeloSuelto((fs::path(d) / "hacha.glb").string());
    S.flecha = render::CargarModeloSuelto((fs::path(d) / "flecha.glb").string());
    // suelo del claro: hierba con tierra pisada en el centro y algo de relieve
    Escena& e = S.suelo;
    e.Redimensionar(18, 14);
    for (int z = 0; z < e.alto; z++)
        for (int x = 0; x < e.ancho; x++) {
            float dx = x - 8.5f, dz = z - 6.5f;
            float r = std::sqrt(dx * dx * 0.6f + dz * dz);
            Celda& c = e.At(x, z);
            c.terreno = r < 2.6f ? TIERRA : HIERBA;
            if (r > 6.5f) c.altura = (int8_t)std::min(4.0f, (r - 6.5f) * 1.2f);
            if ((x * 7 + z * 13) % 11 == 0 && r > 3.5f && r < 6) c.terreno = PIEDRA;
        }
}

// Dibuja un modelo libre: escala, inclinación (X local), giro (Y) y posición
static void Libre(Model& m, Vector3 pos, float yaw, float esc = 1, float inclinacion = 0, float alabeo = 0) {
    Matrix t = MatrixMultiply(MatrixScale(esc, esc, esc), MatrixRotateX(inclinacion));
    t = MatrixMultiply(t, MatrixRotateZ(alabeo));
    t = MatrixMultiply(t, MatrixRotateY(yaw));
    t = MatrixMultiply(t, MatrixTranslate(pos.x, pos.y, pos.z));
    Matrix antes = m.transform;
    m.transform = MatrixMultiply(antes, t);
    DrawModel(m, {0, 0, 0}, 1, WHITE);
    m.transform = antes;
}

static void LibreCatalogo(const char* id, Vector3 pos, float yaw, float esc = 1, float incl = 0, float alabeo = 0) {
    const ModeloCargado* mc = render::Modelo(id);
    if (!mc->ok) return;
    Libre(const_cast<Model&>(mc->modelo), pos, yaw, esc, incl, alabeo);
}

static float Hacia(Vector3 de, Vector3 a) { return std::atan2(a.x - de.x, a.z - de.z); }

static void DibujarEscenaIntro() {
    render::OpcionesDibujo op;
    op.cuadricula = false;
    render::DibujarTablero(S.suelo, op);

    Vector3 orco{7.6f, 0, 6.6f};
    Vector3 h1{9.3f, 0, 5.9f}, h2{9.1f, 0, 7.6f}, caido{8.9f, 0.12f, 4.6f};
    Vector3 elfa{12.6f, 0, 9.4f};
    float yawOrco = Hacia(orco, {9.3f, 0, 6.8f});

    // orco (más grande de lo normal), inclinado hacia delante cargando el golpe
    const float esc = 1.3f;
    Libre(S.orco, orco, yawOrco, esc, 0.12f);
    // hacha en alto, a punto de caer sobre los humanos
    Vector3 mano{0.3125f * esc, 0.437f * esc, 0};
    Matrix t = MatrixMultiply(MatrixScale(esc, esc, esc), MatrixRotateX(-0.55f));
    t = MatrixMultiply(t, MatrixRotateZ(-0.25f));
    t = MatrixMultiply(t, MatrixTranslate(mano.x, mano.y + 0.15f, mano.z));
    t = MatrixMultiply(t, MatrixRotateX(0.12f));
    t = MatrixMultiply(t, MatrixRotateY(yawOrco));
    t = MatrixMultiply(t, MatrixTranslate(orco.x, orco.y, orco.z));
    Matrix antes = S.hacha.transform;
    S.hacha.transform = t;
    DrawModel(S.hacha, {0, 0, 0}, 1, WHITE);
    S.hacha.transform = antes;

    // humanos: uno echándose atrás con el escudo, otro lanzándose al ataque, otro derribado
    LibreCatalogo("guerrero", h1, Hacia(h1, orco), 1, -0.22f);
    LibreCatalogo("guerrero", h2, Hacia(h2, orco) + 0.2f, 1, 0.28f);
    LibreCatalogo("guerrero", caido, Hacia(caido, orco) + 2.6f, 1, -1.5f);
    // elfa arquera disparando hacia el orco
    LibreCatalogo("elfo", elfa, Hacia(elfa, orco) - 0.5f, 1.05f, -0.05f);

    // flechas congeladas en vuelo (parábola de la elfa al orco)
    Vector3 a{elfa.x - 0.3f, 0.85f, elfa.z - 0.25f}, b{orco.x + 0.15f, 1.15f, orco.z + 0.1f};
    const float ts[] = {0.18f, 0.47f, 0.74f, 0.96f};
    for (int i = 0; i < 4; i++) {
        float s = ts[i];
        Vector3 p = Vector3Lerp(a, b, s);
        p.y += 1.6f * s * (1 - s) + (i == 1 ? 0.25f : 0);
        p.x += (i % 2 ? 0.25f : -0.2f) * s * (1 - s) * 4;
        float vy = 1.6f * (1 - 2 * s) + (b.y - a.y);
        Vector3 d = Vector3Subtract(b, a);
        float yaw = std::atan2(d.x, d.z);
        float horiz = std::sqrt(d.x * d.x + d.z * d.z);
        float pitch = -std::atan2(vy, horiz);
        Libre(S.flecha, p, yaw, 1, pitch);
    }

    // decorado del claro
    const struct { const char* id; float x, z, rot, esc; } deco[] = {
        {"pino", 2, 2, 0, 1.3f},    {"pino", 3.5f, 11.5f, 1, 1.5f}, {"arbol", 14.5f, 2.5f, 0, 1.4f},
        {"pino", 16, 11, 2, 1.2f},  {"pino", 1.2f, 7.5f, 0, 1.6f},  {"arbol", 5, 1.2f, 1, 1.1f},
        {"roca", 11.5f, 3.2f, 0, 1}, {"roca", 4.6f, 9.5f, 2, 0.8f}, {"barril", 5.3f, 5, 0, 1},
        {"hoguera", 4.2f, 7.2f, 0, 1}, {"antorcha", 6.2f, 3.6f, 0, 1}, {"pino", 13.8f, 12.8f, 1, 1.3f},
        {"muro", 15.5f, 6, 1.57f, 1}, {"muro", 15.5f, 7, 1.57f, 1}, {"columna", 15.4f, 4.6f, 0, 1},
    };
    for (auto& d : deco) {
        float y = S.suelo.AlturaCelda((int)d.x, (int)d.z);
        LibreCatalogo(d.id, {d.x, y, d.z}, d.rot, d.esc);
    }
}

// ----------------------------------------------------------- vista previa
// Se renderiza ANTES de BeginDrawing (render a textura fuera del frame principal).
void InicioPreRender(App& app) {
    (void)app;
    if (app.pantalla != P_INICIO || !S.previaVisible || S.rtW <= 0) return;
    S.previaVisible = false;
    if (S.rt.id == 0 || S.rt.texture.width != S.rtW || S.rt.texture.height != S.rtH) {
        if (S.rt.id) UnloadRenderTexture(S.rt);
        S.rt = LoadRenderTexture(S.rtW, S.rtH);
    }
    const Escena& e = S.previaEscena;
    if (e.celdas.empty()) return;
    Camera3D cam{};
    float ang = (float)GetTime() * 0.12f;
    float dist = std::max(e.ancho, e.alto) * 0.95f;
    cam.target = {e.ancho * 0.5f, 0, e.alto * 0.5f};
    cam.position = {cam.target.x + dist * std::sin(ang), dist * 0.75f, cam.target.z + dist * std::cos(ang)};
    cam.up = {0, 1, 0};
    cam.fovy = 40;
    cam.projection = CAMERA_PERSPECTIVE;
    BeginTextureMode(S.rt);
    ClearBackground(Color{16, 17, 22, 255});
    render::PrepararFrame(cam);
    BeginMode3D(cam);
    render::OpcionesDibujo op;
    op.vistaJugadores = true;
    render::DibujarTablero(e, op);
    EndMode3D();
    EndTextureMode();
}

static void CargarPrevia(App& app, const std::string& dir) {
    if (S.previaDir == dir) return;
    S.previaDir = dir;
    S.previaOk = !dir.empty() && S.previa.Cargar(dir);
    S.previaEscena = Escena{};
    if (S.previaOk) {
        std::string esc = (dir == app.ultimaCampana) ? app.ultimoEscenario : "";
        auto lista = S.previa.Escenarios();
        if (esc.empty() && !lista.empty()) esc = lista.back();
        if (!esc.empty()) S.previaEscena.Cargar(S.previa.RutaEscenario(esc));
    }
}

static void DibujarPrevia(App& app, Rectangle r, bool esUltima) {
    Panel(r);
    float x = r.x + 22, w = r.width - 44, y = r.y + 18;
    if (!S.previaOk) {
        TextoCentrado(tr("Aún no hay ninguna campaña."), {r.x, r.y + r.height / 2 - 40, r.width, 30}, 22, TENUE);
        if (Boton({r.x + r.width / 2 - 120, r.y + r.height / 2, 240, 44}, tr("Crear la primera"), true)) S.der = D_CREAR;
        return;
    }
    Texto(esUltima ? tr("ÚLTIMA CAMPAÑA") : tr("CAMPAÑA"), x, y, 14, ORO, true);
    y += 22;
    Texto(S.previa.nombre, x, y, 30, TEXTO, true);
    y += 40;
    Texto(tr(S.previa.ambientacion), x, y, 16, TENUE);
    y += 30;
    // miniatura 3D del escenario girando despacio
    int tw = (int)w, th = (int)std::min(r.height * 0.45f, w * 0.55f);
    S.rtW = tw;
    S.rtH = th;
    const Escena& e = S.previaEscena;
    S.previaVisible = true;
    if (!e.celdas.empty() && S.rt.id) {
        DrawTextureRec(S.rt.texture, {0, 0, (float)tw, (float)-th}, {x, y}, WHITE);
        DrawRectangleLinesEx({x, y, (float)tw, (float)th}, 1, BORDE);
    } else {
        DrawRectangleRounded({x, y, (float)tw, (float)th}, 0.03f, 4, PANEL2);
        TextoCentrado(tr("Esta campaña todavía no tiene escenarios"), {x, y, (float)tw, (float)th}, 17, TENUE);
    }
    y += th + 16;
    // personajes
    Texto(tr("Personajes") + " (" + std::to_string(S.previa.personajes.size()) + ")", x, y, 17, TEXTO, true);
    Texto(std::to_string(S.previa.Escenarios().size()) + tr(" escenarios · nivel inicial ") +
              std::to_string(S.previa.nivelInicial),
          x + w - 260, y + 2, 15, TENUE);
    y += 28;
    float colW = (w - 10) / 2;
    int i = 0;
    for (auto& p : S.previa.personajes) {
        float px = x + (i % 2) * (colW + 10), py = y + (i / 2) * 30;
        if (py > r.y + r.height - 100) break;
        Texto("• " + p.nombre, px, py, 16, TEXTO);
        Texto(tr(p.raza) + " " + tr(p.clase) + " " + std::to_string(p.nivel), px + 14, py + 16, 12, TENUE);
        i++;
    }
    std::string et = esUltima ? tr("▶ Continuar campaña") : tr("Abrir campaña");
    if (Boton({x, r.y + r.height - 64, w, 46}, et, true)) {
        std::string dir = S.previaDir;
        bool continuar = esUltima && !app.ultimoEscenario.empty();
        std::string esc = app.ultimoEscenario;
        app.AbrirCampana(dir);
        if (continuar && app.hayCampana) {
            auto lista = app.campana.Escenarios();
            if (std::find(lista.begin(), lista.end(), esc) != lista.end()) app.AbrirEscenario(esc);
        }
    }
}

static void DibujarCrear(App& app, Rectangle r) {
    Panel(r);
    float x = r.x + 26, w = r.width - 52, y = r.y + 22;
    Texto(tr("CREAR CAMPAÑA"), x, y, 14, ORO, true);
    y += 30;
    float bw = (w - 10) / 2;
    if (Boton({x, y, bw, 40}, tr("Aventura lista para jugar"), S.modoCrear == 0)) S.modoCrear = 0;
    if (Boton({x + bw + 10, y, bw, 40}, tr("Campaña en blanco"), S.modoCrear == 1)) S.modoCrear = 1;
    y += 58;
    if (S.modoCrear == 0) {
        auto lista = Aventuras();
        S.aventura = std::clamp(S.aventura, 0, (int)lista.size() - 1);
        // lista de aventuras
        Rectangle in{x, y, w, 236};
        DrawRectangleRec(in, PANEL2);
        ComenzarScroll(in, S.scrollAventuras);
        float yy = in.y - ScrollY(S.scrollAventuras);
        for (int i = 0; i < (int)lista.size(); i++) {
            Rectangle f{in.x + 4, yy + 4, in.width - 8, 52};
            bool sel = i == S.aventura;
            bool encima = CheckCollisionPointRec(GetMousePosition(), f) && CheckCollisionPointRec(GetMousePosition(), in);
            DrawRectangleRounded(f, 0.15f, 4, sel ? Color{70, 58, 30, 255} : encima ? Color{44, 46, 56, 255} : PANEL);
            Texto(lista[i].nombre, f.x + 12, f.y + 6, 18, sel ? ORO : TEXTO, true);
            Texto(lista[i].mundo + "  ·  " + lista[i].niveles, f.x + 12, f.y + 30, 14, TENUE);
            if (encima && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) S.aventura = i;
            yy += 58;
        }
        TerminarScroll(in, S.scrollAventuras, lista.size() * 58.0f + 8);
        y += 250;
        Texto(tr("De qué trata"), x, y, 15, ORO, true);
        y += 24;
        TextoAjustado(lista[S.aventura].resumen, {x, y, w, r.y + r.height - 90 - y}, 16, TEXTO);
        if (Boton({x, r.y + r.height - 70, w, 48}, tr("Crear y empezar a jugar"), true)) {
            std::string dir = CrearAventura(app.dirCampanas, S.aventura);
            if (dir.empty()) {
                Aviso(tr("No se pudo crear la carpeta de la campaña"), ROJO);
            } else {
                app.AbrirCampana(dir);
                app.CargarBiblioteca();
                auto esc = app.campana.Escenarios();
                if (!esc.empty()) app.AbrirEscenario(esc[0]);
                Aviso(tr("Aventura creada: ") + lista[S.aventura].nombre, VERDE);
            }
        }
        return;
    }
    Texto(tr("Nombre"), x, y, 16, TENUE);
    CampoTexto({x, y + 22, w, 40}, S.nombreNueva, 60);
    y += 80;
    Texto(tr("Mundo / ambientación"), x, y, 16, TENUE);
    // orden del selector -> preset
    static const PresetCampana orden[] = {PRESET_WOW, PRESET_CLASICA, PRESET_FACCIONES, PRESET_VACIA};
    std::vector<std::string> presets = {"World of Warcraft 5e", tr("D&D clásico (SRD 5.2.1)"), tr("Mundo de facciones"),
                                        tr("Vacía")};
    S.preset = std::clamp(S.preset, 0, 3);
    Selector({x, y + 22, w, 40}, presets, S.preset);
    y += 80;
    std::string desc[] = {
        tr("Azeroth según el manual WoW 5e: 21 razas y subrazas (orcos, tauren, elfos de sangre, huargen...) y sus "
           "13 clases (chamán, caballero de la muerte, cazador...)."),
        tr("Las 9 especies y las 12 clases del documento de referencia oficial."),
        tr("Dos grandes facciones en guerra. Razas: humanos, enanos, gnomos, elfos, orcos, trols, hombres-toro, "
           "no-muertos y goblins, con reglas basadas en el SRD. Puedes renombrarlas y ajustar sus rasgos."),
        tr("Sin razas predefinidas: las creas tú en el editor de campaña.")};
    y += TextoAjustado(desc[S.preset], {x, y, w, 120}, 16, TENUE) + 20;
    TextoAjustado(tr("Los personajes que traigas de otras campañas empezarán en el nivel inicial de esta, y solo "
                     "podrán unirse si su raza existe en este mundo."),
                  {x, y, w, 100}, 15, TENUE);
    if (Boton({x, r.y + r.height - 70, w, 48}, tr("Crear campaña"), true) && !S.nombreNueva.empty()) {
        Campana c = CrearCampana(app.dirCampanas, S.nombreNueva, orden[S.preset]);
        if (c.Guardar()) {
            app.AbrirCampana(c.carpeta);
            app.CargarBiblioteca();
            Aviso(tr("Campaña creada: ") + c.nombre, VERDE);
        } else {
            Aviso(tr("No se pudo crear la carpeta de la campaña"), ROJO);
        }
    }
}

static void DibujarElegir(App& app, Rectangle r) {
    static std::vector<std::string> dirs;
    static std::map<std::string, std::pair<std::string, std::string>> info;
    static double leido = -10;
    static std::string elegida;
    if (GetTime() - leido > 2) {
        dirs = ListarCampanas(app.dirCampanas);
        info.clear();
        for (auto& d : dirs) {
            Campana c;
            if (c.Cargar(d))
                info[d] = {c.nombre, tr(c.ambientacion) + " · " + std::to_string(c.personajes.size()) + tr(" personajes")};
        }
        leido = GetTime();
    }
    float lw = 380;
    Rectangle lista{r.x, r.y, lw, r.height};
    Panel(lista);
    Texto(tr("ELEGIR CAMPAÑA"), lista.x + 20, lista.y + 18, 14, ORO, true);
    Rectangle in{lista.x + 10, lista.y + 48, lista.width - 20, lista.height - 58};
    ComenzarScroll(in, S.scrollLista);
    float y = in.y - ScrollY(S.scrollLista);
    if (dirs.empty()) Texto(tr("No hay campañas."), in.x + 10, y + 6, 17, TENUE);
    for (auto& d : dirs) {
        Rectangle b{in.x, y, in.width - 10, 62};
        if (Boton(b, "", elegida == d)) elegida = d;
        bool sel = elegida == d;
        Texto(info[d].first, b.x + 14, b.y + 9, 19, sel ? FONDO : TEXTO, true);
        Texto(info[d].second, b.x + 14, b.y + 36, 14, sel ? FONDO : TENUE);
        y += 70;
    }
    TerminarScroll(in, S.scrollLista, y + ScrollY(S.scrollLista) - in.y);
    if (elegida.empty() && !dirs.empty()) elegida = dirs[0];
    CargarPrevia(app, elegida);
    DibujarPrevia(app, {r.x + lw + 14, r.y, r.width - lw - 14, r.height}, elegida == app.ultimaCampana);
}

void InicioIrAMenu() {
    S.vista = V_MENU;
    S.transicion = 1;
    S.previaDir = "#";
}

void PantallaInicio(App& app) {
    CargarIntro(app);
    float W = (float)GetScreenWidth(), H = (float)GetScreenHeight();
    float t = (float)GetTime();

    // cámara que avanza y retrocede despacio (efecto de profundidad)
    Camera3D cam{};
    Vector3 objetivo{9.6f, 0.9f, 7.2f};
    float dist = 8.2f + 1.6f * std::sin(t * 0.32f);
    float yaw = 0.42f + 0.07f * std::sin(t * 0.21f);
    float alto = 2.0f + 0.35f * std::sin(t * 0.27f + 1);
    cam.target = objetivo;
    cam.position = {objetivo.x + dist * std::sin(yaw) * -1, objetivo.y + alto, objetivo.z + dist * std::cos(yaw)};
    cam.up = {0, 1, 0};
    cam.fovy = 42;
    cam.projection = CAMERA_PERSPECTIVE;
    render::PrepararFrame(cam);
    BeginMode3D(cam);
    DibujarEscenaIntro();
    EndMode3D();

    // viñeta y oscurecido al pasar al menú
    float objetivoT = S.vista == V_MENU ? 1.0f : 0.0f;
    S.transicion += (objetivoT - S.transicion) * std::min(1.0f, GetFrameTime() * 6);
    DrawRectangleGradientV(0, 0, (int)W, (int)(H * 0.35f), Fade(BLACK, 0.55f), Fade(BLACK, 0));
    DrawRectangleGradientV(0, (int)(H * 0.6f), (int)W, (int)(H * 0.4f) + 1, Fade(BLACK, 0), Fade(BLACK, 0.75f));
    DrawRectangle(0, 0, (int)W, (int)H, Fade(BLACK, 0.45f * S.transicion));

    if (S.vista == V_INTRO) {
        float a = 1 - S.transicion;
        TextoCentrado("TABLERO D&D", {0, H * 0.10f, W, 90}, 76, Fade(ORO, a), true);
        TextoCentrado(tr("Mesa 3D del Game Master"), {0, H * 0.10f + 86, W, 30}, 22, Fade(TEXTO, a));
        Rectangle b{W / 2 - 170, H * 0.74f, 340, 86};
        float pulso = 0.5f + 0.5f * std::sin(t * 2.4f);
        DrawRectangleRounded({b.x - 6, b.y - 6, b.width + 12, b.height + 12}, 0.4f, 8, Fade(ORO, 0.18f + 0.15f * pulso));
        bool h = CheckCollisionPointRec(GetMousePosition(), b);
        DrawRectangleRounded(b, 0.35f, 8, h ? Color{240, 190, 70, 255} : ORO);
        DrawRectangleRoundedLinesEx(b, 0.35f, 8, 2, Color{120, 80, 20, 255});
        TextoCentrado(tr("JUGAR"), b, 46, Color{40, 26, 10, 255}, true);
        if ((h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
            S.vista = V_MENU;
            S.der = D_PREVIA;
            S.previaDir = "#";  // fuerza recarga
        }
        Texto(tr("Reglas: SRD 5.2.1 (CC-BY-4.0)"), 16, H - 28, 14, Fade(TENUE, a));
        return;
    }

    // ------------------------------------------------------------- menú
    float a = S.transicion;
    Rectangle menu{40, 40, 360, H - 80};
    DrawRectangleRounded(menu, 0.03f, 6, Fade(Color{20, 21, 27, 255}, 0.92f * a));
    DrawRectangleRoundedLinesEx(menu, 0.03f, 6, 1, Fade(BORDE, a));
    RegistrarZona(menu);
    Texto("TABLERO D&D", menu.x + 30, menu.y + 30, 34, ORO, true);
    Texto(tr("Menú principal") + "  ·  v" VERSION_JUEGO, menu.x + 32, menu.y + 72, 16, TENUE);
    float y = menu.y + 130, bw = menu.width - 60;
    bool hayUltima = !app.ultimaCampana.empty();
    if (Boton({menu.x + 30, y, bw, 56}, tr("▶ Continuar campaña"), S.der == D_PREVIA, ORO, hayUltima)) {
        S.der = D_PREVIA;
        S.previaDir = "#";
    }
    y += 68;
    if (Boton({menu.x + 30, y, bw, 56}, tr("Elegir campaña"), S.der == D_ELEGIR)) S.der = D_ELEGIR;
    y += 68;
    if (Boton({menu.x + 30, y, bw, 56}, tr("Crear campaña"), S.der == D_CREAR)) S.der = D_CREAR;
    y += 68;
    if (Boton({menu.x + 30, y, bw, 56}, tr("Glosario de reglas"), glosario::Visible())) glosario::Alternar();
    y += 68;
    if (Boton({menu.x + 30, y, bw, 56}, tr("Visor de personajes"))) {
        app.CargarBiblioteca();
        app.pantalla = P_VISOR;
        return;
    }
    y += 90;
    {
        float lw = (bw - 8) / 2, ly = menu.y + menu.height - 196;
        if (Boton({menu.x + 30, ly, lw, 40}, "Español", IdiomaActual() == IDIOMA_ES)) {
            FijarIdioma(IDIOMA_ES);
            app.GuardarConfig();
        }
        if (Boton({menu.x + 38 + lw, ly, lw, 40}, "English", IdiomaActual() == IDIOMA_EN)) {
            FijarIdioma(IDIOMA_EN);
            app.GuardarConfig();
        }
    }
    if (Boton({menu.x + 30, menu.y + menu.height - 140, bw, 44}, tr("← Volver a la intro"))) S.vista = V_INTRO;
    if (Boton({menu.x + 30, menu.y + menu.height - 86, bw, 44}, tr("Salir"), false, ROJO)) app.salir = true;

    Rectangle der{menu.x + menu.width + 24, 40, W - menu.width - 104, H - 80};
    switch (S.der) {
        case D_PREVIA:
            CargarPrevia(app, app.ultimaCampana);
            DibujarPrevia(app, der, true);
            break;
        case D_CREAR: DibujarCrear(app, {der.x, der.y, std::min(der.width, 640.0f), der.height}); break;
        case D_ELEGIR: DibujarElegir(app, der); break;
    }
    if (IsKeyPressed(KEY_ESCAPE) && !EscribiendoTexto()) S.vista = V_INTRO;
}

void InicioCrear() { S.der = D_CREAR; }
