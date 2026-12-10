// Editor de campaña: datos generales, razas del mundo, personajes y escenarios.
#include <algorithm>
#include <filesystem>
#include <map>

#include "app.hpp"
#include "idioma.hpp"
#include "retratos.hpp"
#include "ui.hpp"

using namespace ui;
namespace fs = std::filesystem;

static std::vector<std::string> NombresModelosFicha() {
    std::vector<std::string> v;
    for (auto& m : Catalogo())
        if (m.ficha) v.push_back(m.id);
    return v;
}

static int IndiceDe(const std::vector<std::string>& v, const std::string& s) {
    auto it = std::find(v.begin(), v.end(), s);
    return it == v.end() ? 0 : (int)(it - v.begin());
}

// ------------------------------------------------------------------ General
static void TabGeneral(App& app, Rectangle r) {
    Campana& c = app.campana;
    float x = r.x + 24, w = 560;
    float y = r.y + 20;
    Texto(tr("Nombre de la campaña"), x, y, 16, TENUE);
    CampoTexto({x, y + 22, w, 36}, c.nombre, 80);
    y += 72;
    Texto(tr("Ambientación"), x, y, 16, TENUE);
    CampoTexto({x, y + 22, w, 36}, c.ambientacion, 80);
    y += 72;
    Texto(tr("Descripción (Mayús+Intro para nueva línea)"), x, y, 16, TENUE);
    CampoTexto({x, y + 22, w, 160}, c.descripcion, 2000, true);
    y += 200;
    Texto(tr("Nivel inicial de los personajes"), x, y, 16, TENUE);
    Numero({x, y + 22, 160, 36}, c.nivelInicial, 1, 20);
    TextoAjustado(tr("Los personajes creados o importados en esta campaña empiezan en este nivel."),
                  {x + 180, y + 26, w - 180, 40}, 14, TENUE);

    float x2 = r.x + 640;
    y = r.y + 20;
    Texto(tr("Clases permitidas"), x2, y, 20, TEXTO, true);
    y += 36;
    for (auto& cl : CLASES) {
        bool on = c.ClasePermitida(cl.nombre);
        std::string et = tr(cl.nombre) + "  ·  d" + std::to_string(cl.dadoGolpe) + "  ·  " +
                         tr(NOMBRE_CAR[cl.principal]);
        if (Casilla({x2, y, 400, 28}, et, on)) {
            if (on) c.clases.push_back(cl.nombre);
            else c.clases.erase(std::remove(c.clases.begin(), c.clases.end(), std::string(cl.nombre)), c.clases.end());
        }
        y += 32;
    }
    y += 16;
    Texto(tr("Carpeta: ") + c.carpeta, x2, y, 13, TENUE);
}

// -------------------------------------------------------------------- Razas
static void TabRazas(App& app, Rectangle r) {
    Campana& c = app.campana;
    static int sel = 0;
    static Scroll scroll;
    static int especieSRD = 0;
    Rectangle lista{r.x + 16, r.y + 16, 300, r.height - 140};
    ComenzarScroll(lista, scroll);
    float y = lista.y - ScrollY(scroll);
    for (int i = 0; i < (int)c.razas.size(); i++) {
        if (Boton({lista.x, y, lista.width - 10, 36}, tr(c.razas[i].nombre), i == sel)) sel = i;
        y += 42;
    }
    TerminarScroll(lista, scroll, y + ScrollY(scroll) - lista.y);
    float by = r.y + r.height - 116;
    if (Boton({lista.x, by, 300, 34}, tr("+ Raza nueva"))) {
        Raza nr;
        nr.nombre = tr("Raza nueva");
        c.razas.push_back(nr);
        sel = (int)c.razas.size() - 1;
    }
    std::vector<std::string> esp;
    for (auto& e : ESPECIES_SRD) esp.push_back(tr(e.nombre));
    Selector({lista.x, by + 40, 190, 34}, esp, especieSRD);
    if (Boton({lista.x + 196, by + 40, 104, 34}, tr("+ del SRD"))) {
        const Especie& e = ESPECIES_SRD[especieSRD];
        if (c.BuscarRaza(e.nombre)) {
            Aviso(tr("Ya existe esa raza"), ROJO);
        } else {
            c.razas.push_back({e.nombre, e.tamano, e.velocidad, e.vision, e.pvExtraPorNivel, e.rasgos, "guerrero"});
            sel = (int)c.razas.size() - 1;
        }
    }
    if (c.razas.empty()) return;
    sel = std::clamp(sel, 0, (int)c.razas.size() - 1);
    Raza& rz = c.razas[sel];

    float x = r.x + 350, w = 520;
    y = r.y + 16;
    Texto(tr("Nombre"), x, y, 16, TENUE);
    CampoTexto({x, y + 22, w, 36}, rz.nombre, 40);
    y += 72;
    static const std::vector<std::string> tams = {"Pequeño", "Mediano", "Mediano o Pequeño", "Grande"};
    std::vector<std::string> tamsVer;
    for (auto& t : tams) tamsVer.push_back(NombreTamano(t));
    int it = IndiceDe(tams, rz.tamano);
    Texto(tr("Tamaño"), x, y, 16, TENUE);
    if (Selector({x, y + 22, 250, 36}, tamsVer, it)) rz.tamano = tams[it];
    Texto(tr("Modelo 3D de la ficha"), x + 270, y, 16, TENUE);
    auto modelos = NombresModelosFicha();
    int im = IndiceDe(modelos, rz.modelo);
    if (Selector({x + 270, y + 22, 250, 36}, modelos, im)) rz.modelo = modelos[im];
    y += 72;
    Texto(tr("Velocidad (m)"), x, y, 16, TENUE);
    NumeroF({x, y + 22, 160, 36}, rz.velocidad, 0, 30, 1.5f);
    Texto(tr("Visión oscuridad (m)"), x + 180, y, 16, TENUE);
    NumeroF({x + 180, y + 22, 160, 36}, rz.vision, 0, 60, 6);
    Texto(tr("PG extra / nivel"), x + 360, y, 16, TENUE);
    Numero({x + 360, y + 22, 160, 36}, rz.pvExtraPorNivel, 0, 5);
    y += 72;
    Texto(tr("Rasgos (texto de reglas)"), x, y, 16, TENUE);
    CampoTexto({x, y + 22, w, 200}, rz.rasgos, 3000, true);
    y += 240;
    int usan = 0;
    for (auto& p : c.personajes) usan += p.raza == rz.nombre;
    if (usan > 0) {
        Texto(std::to_string(usan) + tr(" personaje(s) usan esta raza."), x, y, 15, TENUE);
    } else if (BotonPeligro({x, y, 180, 34}, tr("Eliminar raza"))) {
        c.razas.erase(c.razas.begin() + sel);
        sel = std::max(0, sel - 1);
    }

    Rectangle info{r.x + 900, r.y + 16, r.width - 916, 250};
    DrawRectangleRounded(info, 0.03f, 4, PANEL2);
    TextoAjustado(tr("Las razas definen qué personajes pueden existir en este mundo. Un personaje que viene "
                     "de otra campaña solo se puede importar si aquí existe una raza con el mismo nombre.\n\n"
                     "Si cambias el nombre de una raza, los personajes que ya la usan conservan el nombre antiguo."),
                  {info.x + 14, info.y + 12, info.width - 28, info.height}, 15, TENUE);
}

// --------------------------------------------------------------- Personajes
static void TarjetaPJ(Rectangle r, const Personaje& p) {
    retratos::Dibujar(p.uid, {r.x + 6, r.y + 6, 40, 50}, p.nombre, 0.15f);
    r.x += 44;
    Texto(p.nombre, r.x + 14, r.y + 8, 19, TEXTO, true);
    std::string l2 = tr(p.raza) + " · " + tr(p.clase) + tr(" · nivel ") + std::to_string(p.nivel);
    if (!p.jugador.empty()) l2 += " · " + p.jugador;
    Texto(l2, r.x + 14, r.y + 34, 15, TENUE);
}

static void TabPersonajes(App& app, Rectangle r) {
    Campana& c = app.campana;
    static Scroll scrollPJ, scrollImp;
    static std::string confirmarBorrar;
    static int campanaOrigen = 0;

    float lw = (r.width - 48) * 0.5f;
    Rectangle lista{r.x + 16, r.y + 60, lw, r.height - 76};
    Texto(tr("Personajes de la campaña"), lista.x, r.y + 18, 20, TEXTO, true);
    if (Boton({lista.x + lw - 170, r.y + 14, 170, 34}, tr("+ Nuevo personaje"), true)) {
        Personaje p;
        p.id = c.NuevoId();
        p.raza = c.razas.empty() ? "" : c.razas[0].nombre;
        p.clase = c.clases.empty() ? "Guerrero" : c.clases[0];
        p.nivel = c.nivelInicial;
        p.px = PXParaNivel(p.nivel);
        if (const Raza* rz = c.BuscarRaza(p.raza)) p.modelo = rz->modelo;
        p.AplicarConjuntoEstandar();
        p.campanaOrigen = c.nombre;
        p.uid = NuevoUidGlobal();
        AnotarHistorial(p, c.nombre);
        Personaje tmp = p;
        tmp.nivel = 1;
        for (int k = 1; k < p.nivel; k++) tmp.SubirNivel(nullptr);
        p.puntosMejoraPendientes = tmp.puntosMejoraPendientes;
        c.personajes.push_back(p);
        app.campanaFicha = &app.campana;
        app.pjEditando = p.id;
        app.volverDeFicha = P_CAMPANA;
        app.pantalla = P_FICHA;
    }
    ComenzarScroll(lista, scrollPJ);
    float y = lista.y - ScrollY(scrollPJ);
    for (int i = 0; i < (int)c.personajes.size(); i++) {
        Personaje& p = c.personajes[i];
        Rectangle t{lista.x, y, lista.width - 10, 62};
        DrawRectangleRounded(t, 0.12f, 4, PANEL2);
        TarjetaPJ(t, p);
        if (Boton({t.x + t.width - 200, t.y + 14, 90, 34}, tr("Editar"))) {
            app.campanaFicha = &app.campana;
            app.pjEditando = p.id;
            app.volverDeFicha = P_CAMPANA;
            app.pantalla = P_FICHA;
        }
        bool conf = confirmarBorrar == p.id;
        if (Boton({t.x + t.width - 102, t.y + 14, 92, 34}, conf ? tr("¿Seguro?") : tr("Borrar"), conf, ROJO)) {
            if (conf) {
                c.personajes.erase(c.personajes.begin() + i);
                confirmarBorrar.clear();
                i--;
            } else {
                confirmarBorrar = p.id;
            }
        }
        y += 70;
    }
    if (c.personajes.empty()) Texto(tr("Sin personajes todavía."), lista.x + 10, y + 10, 17, TENUE);
    TerminarScroll(lista, scrollPJ, y + ScrollY(scrollPJ) - lista.y);

    // ----------------------------------------- importar desde otra campaña
    float x2 = r.x + 32 + lw;
    Texto(tr("Traer personajes de otra campaña"), x2, r.y + 18, 20, TEXTO, true);
    static std::vector<Campana> otras;
    static double leido = -10;
    if (GetTime() - leido > 3) {
        otras.clear();
        {
            Campana bib;
            if (bib.Cargar(app.dirBiblioteca)) {
                bib.nombre = "Biblioteca de personajes";
                otras.push_back(std::move(bib));
            }
        }
        for (auto& dir : ListarCampanas(fs::path(c.carpeta).parent_path().string())) {
            std::error_code ec;
            if (fs::equivalent(dir, c.carpeta, ec)) continue;
            Campana o;
            if (o.Cargar(dir)) otras.push_back(std::move(o));
        }
        leido = GetTime();
    }
    if (otras.empty()) {
        std::string msg = tr("No hay otras campañas. Cuando las haya, podrás traer aquí sus personajes: empezarán en "
                             "el nivel %1 y solo si su raza existe en este mundo.");
        if (size_t k = msg.find("%1"); k != std::string::npos) msg.replace(k, 2, std::to_string(c.nivelInicial));
        TextoAjustado(msg,
                      {x2, r.y + 64, lw, 100}, 16, TENUE);
        return;
    }
    std::vector<std::string> nombres;
    for (auto& o : otras) nombres.push_back(tr(o.nombre));
    Selector({x2, r.y + 56, lw, 36}, nombres, campanaOrigen);
    Campana& org = otras[std::clamp(campanaOrigen, 0, (int)otras.size() - 1)];
    Rectangle li{x2, r.y + 104, lw, r.height - 120};
    ComenzarScroll(li, scrollImp);
    y = li.y - ScrollY(scrollImp);
    for (auto& p : org.personajes) {
        Rectangle t{li.x, y, li.width - 10, 86};
        DrawRectangleRounded(t, 0.1f, 4, PANEL2);
        TarjetaPJ(t, p);
        std::string motivo = c.MotivoRechazo(p);
        if (motivo.empty()) {
            std::string et = tr("Traer (pasa a nivel ") + std::to_string(c.nivelInicial) + ")";
            if (Boton({t.x + 14, t.y + 52, 260, 28}, et, false, VERDE)) {
                Personaje n = c.Adaptar(p);
                c.personajes.push_back(n);
                app.GuardarCampana();
                // anotar también la asistencia en el original
                for (auto& o : org.personajes)
                    if (o.uid == p.uid) AnotarHistorial(o, c.nombre);
                org.Guardar();
                leido = -10;
                Aviso(n.nombre + tr(" se une a la campaña en el nivel ") + std::to_string(n.nivel), VERDE);
            }
            if (p.nivel > c.nivelInicial)
                Texto(tr("nivel ") + std::to_string(p.nivel) + " → " + std::to_string(c.nivelInicial), t.x + 290,
                      t.y + 57, 15, TENUE);
        } else {
            Texto("✗ " + motivo, t.x + 14, t.y + 58, 14, ROJO);
        }
        y += 94;
    }
    if (org.personajes.empty()) Texto(tr("Esa campaña no tiene personajes."), li.x + 10, y + 10, 16, TENUE);
    TerminarScroll(li, scrollImp, y + ScrollY(scrollImp) - li.y);
}

// --------------------------------------------------------------- Escenarios
static void TabEscenarios(App& app, Rectangle r) {
    static std::string nuevo = tr("Claro del bosque");
    static int tipo = 0;
    static std::string confirmar;
    Campana& c = app.campana;
    float x = r.x + 24, y = r.y + 20;
    Texto(tr("Escenarios"), x, y, 20, TEXTO, true);
    y += 44;
    for (auto& n : c.Escenarios()) {
        Rectangle t{x, y, 560, 48};
        DrawRectangleRounded(t, 0.15f, 4, PANEL2);
        Texto(n, t.x + 14, t.y + 13, 19, TEXTO);
        if (Boton({t.x + t.width - 210, t.y + 7, 100, 34}, tr("Abrir"), true)) {
            app.AbrirEscenario(n);
            return;
        }
        bool conf = confirmar == n;
        if (Boton({t.x + t.width - 104, t.y + 7, 96, 34}, conf ? tr("¿Seguro?") : tr("Borrar"), conf, ROJO)) {
            if (conf) {
                std::error_code ec;
                fs::remove(c.RutaEscenario(n), ec);
                confirmar.clear();
            } else {
                confirmar = n;
            }
        }
        y += 56;
    }
    float x2 = r.x + 640;
    y = r.y + 20;
    Texto(tr("Nuevo escenario"), x2, y, 20, TEXTO, true);
    CampoTexto({x2, y + 40, 400, 36}, nuevo, 60);
    std::vector<std::string> tipos = {tr("Ejemplo (bosque y campamento)"), tr("Vacío 24×18"), tr("Vacío 40×30")};
    Selector({x2, y + 86, 400, 36}, tipos, tipo);
    if (Boton({x2, y + 132, 400, 40}, tr("Crear y abrir"), true) && !nuevo.empty()) {
        std::string nombre = Slug(nuevo) == "campana" ? "escenario" : nuevo;
        for (char& ch : nombre)
            if (ch == '/' || ch == '\\' || ch == ':' || ch == '*' || ch == '?' || ch == '"' || ch == '<' ||
                ch == '>' || ch == '|')
                ch = '-';
        Escena e;
        if (tipo == 0) e.EjemploInicial();
        else e.Redimensionar(tipo == 1 ? 24 : 40, tipo == 1 ? 18 : 30);
        for (auto& nb : e.nombreBando) nb = tr(nb);  // nombres de bando en el idioma activo
        std::error_code ec;
        fs::create_directories(fs::path(c.carpeta) / "escenarios", ec);
        e.Guardar(c.RutaEscenario(nombre));
        app.AbrirEscenario(nombre);
    }
}

static int g_tab = 0;
void CampanaIrATab(int t) { g_tab = t; }

void PantallaCampana(App& app) {
    int& tab = g_tab;
    float W = (float)GetScreenWidth(), H = (float)GetScreenHeight();
    Texto(app.campana.nombre, 30, 22, 30, ORO, true);
    Texto(tr(app.campana.ambientacion), 32, 60, 17, TENUE);
    if (Boton({W - 300, 24, 130, 36}, tr("Guardar"))) {
        app.GuardarCampana();
        Aviso(tr("Campaña guardada"));
    }
    if (Boton({W - 160, 24, 130, 36}, tr("← Campañas"))) {
        app.GuardarCampana();
        app.hayCampana = false;
        app.pantalla = P_INICIO;
        return;
    }
    const std::string tabs[] = {tr("General"), tr("Razas"), tr("Personajes"), tr("Escenarios")};
    for (int i = 0; i < 4; i++)
        if (Boton({30.0f + i * 170, 96, 160, 38}, tabs[i], tab == i)) tab = i;
    Rectangle cont{30, 146, W - 60, H - 176};
    Panel(cont);
    switch (tab) {
        case 0: TabGeneral(app, cont); break;
        case 1: TabRazas(app, cont); break;
        case 2: TabPersonajes(app, cont); break;
        case 3: TabEscenarios(app, cont); break;
    }
    if (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_S)) {
        app.GuardarCampana();
        Aviso(tr("Campaña guardada"));
    }
}
