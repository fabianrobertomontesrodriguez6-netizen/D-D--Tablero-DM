// Visor de personajes: todos los personajes (biblioteca + campañas) agrupados por identidad,
// con las campañas a las que han asistido. Permite crear y eliminar personajes.
#include <algorithm>
#include <filesystem>
#include <map>

#include "app.hpp"
#include "idioma.hpp"
#include "retratos.hpp"
#include "ui.hpp"

using namespace ui;
namespace fs = std::filesystem;

struct Version {
    std::string campana;     // nombre visible
    std::string carpeta;     // carpeta de la campaña ("" = biblioteca)
    Personaje pj;
};

struct Heroe {
    std::string uid;
    Personaje muestra;       // versión que se enseña (biblioteca o la de mayor nivel)
    std::vector<Version> versiones;
    std::vector<std::string> historial;
    bool enBiblioteca = false;
};

static bool Mismo(const std::string& a, const std::string& b) {
    std::error_code ec;
    return fs::equivalent(a, b, ec);
}

static struct {
    std::vector<Heroe> heroes;
    double leido = -100;
    std::string sel;
    std::string confirmar;
    Scroll scroll;
    std::string filtro;
} V;

static void Releer(App& app) {
    V.heroes.clear();
    std::map<std::string, size_t> idx;
    auto Agregar = [&](const Personaje& p, const std::string& camp, const std::string& dir) {
        auto it = idx.find(p.uid);
        if (it == idx.end()) {
            idx[p.uid] = V.heroes.size();
            Heroe h;
            h.uid = p.uid;
            h.muestra = p;
            V.heroes.push_back(h);
            it = idx.find(p.uid);
        }
        Heroe& h = V.heroes[it->second];
        h.versiones.push_back({camp, dir, p});
        if (dir.empty()) {
            h.enBiblioteca = true;
            h.muestra = p;
        } else if (!h.enBiblioteca && p.nivel > h.muestra.nivel) {
            h.muestra = p;
        }
        for (auto& c : p.historial)
            if (std::find(h.historial.begin(), h.historial.end(), c) == h.historial.end()) h.historial.push_back(c);
        if (!dir.empty() && std::find(h.historial.begin(), h.historial.end(), camp) == h.historial.end())
            h.historial.push_back(camp);
    };
    for (auto& p : app.biblioteca.personajes) Agregar(p, tr("Biblioteca"), "");
    for (auto& dir : ListarCampanas(app.dirCampanas)) {
        Campana c;
        // si es la campaña abierta, usar la copia en memoria (puede tener cambios sin guardar)
        if (app.hayCampana && Mismo(dir, app.campana.carpeta)) c = app.campana;
        else if (!c.Cargar(dir)) continue;
        for (auto& p : c.personajes) Agregar(p, c.nombre, dir);
    }
    std::sort(V.heroes.begin(), V.heroes.end(), [](const Heroe& a, const Heroe& b) { return a.muestra.nombre < b.muestra.nombre; });
    V.leido = GetTime();
}

static void EliminarHeroe(App& app, const std::string& uid) {
    auto quitar = [&](Campana& c) {
        size_t antes = c.personajes.size();
        c.personajes.erase(std::remove_if(c.personajes.begin(), c.personajes.end(),
                                          [&](const Personaje& p) { return p.uid == uid; }),
                           c.personajes.end());
        return antes != c.personajes.size();
    };
    if (quitar(app.biblioteca)) app.GuardarBiblioteca();
    if (app.hayCampana && quitar(app.campana)) app.GuardarCampana();
    for (auto& dir : ListarCampanas(app.dirCampanas)) {
        if (app.hayCampana && Mismo(dir, app.campana.carpeta)) continue;
        Campana c;
        if (c.Cargar(dir) && quitar(c)) c.Guardar();
    }
    // quitar también sus fichas de los escenarios guardados no hace falta: quedan como fichas sin enlace
    retratos::Quitar(uid);
}

static void AbrirFicha(App& app, const Version& v) {
    if (v.carpeta.empty()) {
        app.campanaFicha = &app.biblioteca;
    } else {
        if (!app.hayCampana || !Mismo(v.carpeta, app.campana.carpeta)) {
            app.GuardarCampana();
            app.AbrirCampana(v.carpeta);
        }
        app.campanaFicha = &app.campana;
    }
    app.pjEditando = v.pj.id;
    app.volverDeFicha = P_VISOR;
    app.pantalla = P_FICHA;
    V.leido = -100;
}

void PantallaVisor(App& app) {
    if (GetTime() - V.leido > 3) Releer(app);
    float W = (float)GetScreenWidth(), H = (float)GetScreenHeight();
    Texto(tr("Visor de personajes"), 30, 22, 30, ORO, true);
    Texto(std::to_string(V.heroes.size()) + tr(" personajes en total"), 32, 60, 16, TENUE);
    if (Boton({W - 180, 24, 150, 38}, tr("← Menú")) || (IsKeyPressed(KEY_ESCAPE) && !EscribiendoTexto())) {
        app.GuardarBiblioteca();
        app.pantalla = P_INICIO;
        return;
    }
    if (Boton({W - 420, 24, 226, 38}, tr("+ Crear personaje"), true)) {
        Personaje p;
        Campana& b = app.biblioteca;
        p.id = b.NuevoId();
        p.uid = NuevoUidGlobal();
        p.raza = b.razas.empty() ? "Humano" : b.razas[0].nombre;
        p.AplicarConjuntoEstandar();
        p.px = 0;
        b.personajes.push_back(p);
        app.GuardarBiblioteca();
        app.campanaFicha = &app.biblioteca;
        app.pjEditando = p.id;
        app.volverDeFicha = P_VISOR;
        app.pantalla = P_FICHA;
        V.sel = p.uid;
        V.leido = -100;
        return;
    }

    // ---------------------------------------------------------- tarjetas
    float detW = 440;
    Rectangle lista{30, 96, W - detW - 74, H - 126};
    Panel(lista);
    CampoTexto({lista.x + 16, lista.y + 14, 300, 32}, V.filtro, 40);
    if (V.filtro.empty()) Texto(tr("Buscar…"), lista.x + 26, lista.y + 21, 15, Fade(TENUE, 0.6f));
    Rectangle in{lista.x + 10, lista.y + 58, lista.width - 20, lista.height - 68};
    ComenzarScroll(in, V.scroll);
    float cw = 230, ch = 330, gap = 14;
    int cols = std::max(1, (int)((in.width - 10 + gap) / (cw + gap)));
    int k = 0;
    auto Coincide = [&](const Heroe& h) {
        if (V.filtro.empty()) return true;
        std::string a = h.muestra.nombre + " " + h.muestra.raza + " " + h.muestra.clase + " " + h.muestra.jugador;
        std::string f = V.filtro;
        std::transform(a.begin(), a.end(), a.begin(), ::tolower);
        std::transform(f.begin(), f.end(), f.begin(), ::tolower);
        return a.find(f) != std::string::npos;
    };
    float y0 = in.y - ScrollY(V.scroll);
    for (auto& h : V.heroes) {
        if (!Coincide(h)) continue;
        float x = in.x + (k % cols) * (cw + gap), y = y0 + (k / cols) * (ch + gap);
        k++;
        Rectangle r{x, y, cw, ch};
        bool sel = V.sel == h.uid;
        if (Boton(r, "", sel)) V.sel = h.uid;
        retratos::Dibujar(h.uid, {x + 12, y + 12, cw - 24, 190}, h.muestra.nombre, 0.06f);
        Color tc = sel ? FONDO : TEXTO, tt = sel ? Color{60, 50, 30, 255} : TENUE;
        Texto(h.muestra.nombre, x + 14, y + 212, 19, tc, true);
        Texto(tr(h.muestra.raza) + " · " + tr(h.muestra.clase), x + 14, y + 238, 14, tt);
        std::string camp = h.historial.empty() ? tr("Sin campañas todavía")
                                               : std::to_string(h.historial.size()) + (h.historial.size() == 1 ? tr(" campaña") : tr(" campañas"));
        Texto(camp, x + 14, y + 260, 14, tt);
        std::string lista2;
        for (auto& c : h.historial) lista2 += (lista2.empty() ? "" : ", ") + c;
        if (lista2.size() > 34) lista2 = lista2.substr(0, 31) + "…";
        Texto(lista2, x + 14, y + 282, 13, tt);
    }
    if (V.heroes.empty())
        Texto(tr("No hay personajes. Pulsa \"+ Crear personaje\"."), in.x + 10, y0 + 10, 18, TENUE);
    int filas = (k + cols - 1) / cols;
    TerminarScroll(in, V.scroll, filas * (ch + gap));

    // ----------------------------------------------------------- detalle
    Rectangle det{W - detW - 30, 96, detW, H - 126};
    Panel(det);
    auto it = std::find_if(V.heroes.begin(), V.heroes.end(), [](const Heroe& h) { return h.uid == V.sel; });
    if (it == V.heroes.end()) {
        TextoCentrado(tr("Selecciona un personaje"), det, 18, TENUE);
        return;
    }
    Heroe& h = *it;
    float x = det.x + 20, w = det.width - 40, y = det.y + 18;
    retratos::Dibujar(h.uid, {x, y, 150, 190}, h.muestra.nombre);
    Texto(h.muestra.nombre, x + 166, y + 4, 22, TEXTO, true);
    Texto(tr(h.muestra.raza), x + 166, y + 36, 16, TENUE);
    Texto(tr(h.muestra.clase) + " · " + tr(h.muestra.trasfondo), x + 166, y + 58, 16, TENUE);
    if (!h.muestra.jugador.empty()) Texto(tr("Jugador: ") + h.muestra.jugador, x + 166, y + 80, 15, TENUE);
    Texto(tr("Arrastra una imagen sobre la"), x + 166, y + 150, 13, TENUE);
    Texto(tr("ventana para cambiar el retrato"), x + 166, y + 166, 13, TENUE);
    if (IsFileDropped()) {
        FilePathList fl = LoadDroppedFiles();
        if (fl.count > 0) {
            std::string err = retratos::Importar(h.uid, fl.paths[0]);
            Aviso(err.empty() ? tr("Retrato actualizado") : err, err.empty() ? VERDE : ROJO);
        }
        UnloadDroppedFiles(fl);
    }
    y += 206;
    Texto(tr("Campañas a las que ha asistido"), x, y, 17, ORO, true);
    y += 28;
    if (h.historial.empty()) {
        Texto(tr("Ninguna todavía. Llévalo a una campaña desde"), x, y, 15, TENUE);
        Texto(tr("su pestaña Personajes → \"Traer\"."), x, y + 20, 15, TENUE);
        y += 46;
    }
    for (auto& c : h.historial) {
        const Version* v = nullptr;
        for (auto& vv : h.versiones)
            if (vv.campana == c && !vv.carpeta.empty()) v = &vv;
        Texto("• " + c, x, y, 16, TEXTO);
        if (v) Texto(tr("nivel ") + std::to_string(v->pj.nivel), x + w - 150, y, 15, TENUE);
        else Texto(tr("(ya no está)"), x + w - 150, y, 15, TENUE);
        if (v && Boton({x + w - 70, y - 4, 70, 26}, tr("Ficha"))) {
            AbrirFicha(app, *v);
            return;
        }
        y += 30;
    }
    y += 10;
    Separador(x, y, w);
    y += 16;
    for (auto& v : h.versiones)
        if (v.carpeta.empty()) {
            if (Boton({x, y, w, 38}, tr("Editar ficha (biblioteca)"))) {
                AbrirFicha(app, v);
                return;
            }
            y += 46;
        }
    bool conf = V.confirmar == h.uid;
    if (conf)
        TextoAjustado(tr("Se eliminará de la biblioteca y de TODAS las campañas (") +
                          std::to_string(h.versiones.size()) + tr(" copias). No se puede deshacer."),
                      {x, det.y + det.height - 120, w, 50}, 14, ROJO);
    if (Boton({x, det.y + det.height - 60, w, 42}, conf ? tr("Confirmar eliminación") : tr("Eliminar personaje"), conf, ROJO)) {
        if (conf) {
            std::string nombre = h.muestra.nombre;
            EliminarHeroe(app, h.uid);
            V.confirmar.clear();
            V.sel.clear();
            V.leido = -100;
            Aviso(nombre + tr(" eliminado"), ROJO);
            return;
        }
        V.confirmar = h.uid;
    }
    if (V.confirmar != h.uid) V.confirmar.clear();
}
