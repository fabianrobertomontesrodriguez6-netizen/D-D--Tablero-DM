// Tablero D&D 3D para Game Master
// C++17 + raylib. Linux y Windows.
#include <filesystem>
#include <fstream>

#include "app.hpp"
#include "aventuras.hpp"
#include "figuras.hpp"
#include "glosario.hpp"
#include "idioma.hpp"
#include "dados3d.hpp"
#include "retratos.hpp"
#include "raylib.h"
#include "rlgl.h"
#include "render.hpp"
#include "ui.hpp"

namespace fs = std::filesystem;

void App::AbrirCampana(const std::string& carpeta) {
    Campana c;
    if (c.Cargar(carpeta)) {
        campana = std::move(c);
        hayCampana = true;
        pantalla = P_CAMPANA;
        if (ultimaCampana != carpeta) ultimoEscenario.clear();
        ultimaCampana = carpeta;
        GuardarConfig();
    } else {
        ui::Aviso(tr("No se pudo abrir la campaña"), ui::ROJO);
    }
}

void App::GuardarCampana() {
    if (hayCampana && !campana.Guardar()) ui::Aviso(tr("Error al guardar la campaña"), ui::ROJO);
}

void App::AbrirEscenario(const std::string& nombre) {
    Escena e;
    if (!e.Cargar(campana.RutaEscenario(nombre))) {
        e = Escena{};
        e.Redimensionar(24, 18);
    }
    escena = std::move(e);
    escenario = nombre;
    ultimoEscenario = nombre;
    GuardarConfig();
    pantalla = P_TABLERO;
    TableroAlEntrar(*this);
}

void App::GuardarEscenario() {
    if (!hayCampana || escenario.empty()) return;
    if (!escena.Guardar(campana.RutaEscenario(escenario))) ui::Aviso(tr("Error al guardar el escenario"), ui::ROJO);
}

void App::CargarBiblioteca() {
    Campana b;
    if (!b.Cargar(dirBiblioteca)) {
        b = Campana{};
        b.carpeta = dirBiblioteca;
    }
    b.nombre = "Biblioteca de personajes";
    b.ambientacion = "Personajes sin campaña";
    b.nivelInicial = 1;
    // la biblioteca admite cualquier raza conocida: especies del SRD + las de todas las campañas
    b.razas.clear();
    for (auto& e : ESPECIES_SRD) b.razas.push_back({e.nombre, e.tamano, e.velocidad, e.vision, e.pvExtraPorNivel, e.rasgos, "guerrero"});
    for (auto& dir : ListarCampanas(dirCampanas)) {
        Campana c;
        if (!c.Cargar(dir)) continue;
        for (auto& r : c.razas)
            if (!b.BuscarRaza(r.nombre)) b.razas.push_back(r);
    }
    b.clases.clear();
    for (auto& cl : CLASES) b.clases.push_back(cl.nombre);
    biblioteca = std::move(b);
}

void App::GuardarBiblioteca() {
    if (!biblioteca.Guardar()) ui::Aviso(tr("Error al guardar la biblioteca"), ui::ROJO);
}

void App::GuardarConfig() {
    std::ofstream f(fs::path(dirDatos) / "config.txt", std::ios::binary);
    f << "ultimaCampana=" << ultimaCampana << "\nultimoEscenario=" << ultimoEscenario << "\n";
    f << "idioma=" << CodigoIdioma() << "\n";
}

void App::CargarConfig() {
    std::ifstream f(fs::path(dirDatos) / "config.txt", std::ios::binary);
    std::string l;
    while (std::getline(f, l)) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        if (l.rfind("ultimaCampana=", 0) == 0) ultimaCampana = l.substr(14);
        if (l.rfind("ultimoEscenario=", 0) == 0) ultimoEscenario = l.substr(16);
        if (l == "idioma=en") FijarIdioma(IDIOMA_EN);
        if (l == "idioma=es") FijarIdioma(IDIOMA_ES);
    }
    if (!ultimaCampana.empty() && !fs::exists(fs::path(ultimaCampana) / "campana.txt")) ultimaCampana.clear();
}

// Modo de captura (pruebas): crea datos de ejemplo y abre la pantalla pedida.
static void PrepararPrueba(App& app, const std::string& pantalla) {
    if (pantalla == "intro") return;
    if (getenv("DND_GLOSARIO")) glosario::Alternar();
    if (pantalla == "jugar") {
        int i = getenv("DND_AVENTURA") ? atoi(getenv("DND_AVENTURA")) : 0;
        std::string dir = CrearAventura(app.dirCampanas, i);
        app.AbrirCampana(dir);
        auto esc = app.campana.Escenarios();
        if (!esc.empty()) app.AbrirEscenario(esc[getenv("DND_ESCENARIO") ? atoi(getenv("DND_ESCENARIO")) : 0]);
        if (getenv("DND_ENFOQUE")) TableroEnfocarPJ(app);
        return;
    }
    if (pantalla == "aventura") {
        InicioIrAMenu();
        InicioCrear();
        return;
    }
    if (pantalla == "menu" && ListarCampanas(app.dirCampanas).empty()) {
        InicioIrAMenu();
        return;
    }
    if (ListarCampanas(app.dirCampanas).empty()) {
        Campana c = CrearCampana(app.dirCampanas, "Guerra de Facciones", PRESET_FACCIONES);
        const char* nombres[][4] = {{"Grommash", "Orco", "Bárbaro", "orco"},
                                    {"Lyra Hojaluna", "Elfo", "Explorador", "elfo"},
                                    {"Brom Barbahierro", "Enano", "Clérigo", "enano"},
                                    {"Zuljin", "Trol", "Druida", "trol"}};
        for (auto& n : nombres) {
            Personaje p;
            p.id = c.NuevoId();
            p.uid = NuevoUidGlobal();
            p.nombre = n[0];
            p.raza = n[1];
            p.clase = n[2];
            p.modelo = n[3];
            p.AplicarConjuntoEstandar();
            AnotarHistorial(p, c.nombre);
            c.personajes.push_back(p);
        }
        c.personajes[0].SubirNivel(c.BuscarRaza("Orco"));
        c.personajes[0].SubirNivel(c.BuscarRaza("Orco"));
        c.Guardar();
        Escena e;
        e.EjemploInicial();
        std::error_code ec;
        fs::create_directories(fs::path(c.carpeta) / "escenarios", ec);
        e.Guardar(c.RutaEscenario("Claro del bosque"));
        // segunda campaña clásica para probar la importación
        Campana c2 = CrearCampana(app.dirCampanas, "La Cripta Olvidada", PRESET_CLASICA);
        c2.Guardar();
        app.ultimaCampana = c.carpeta;
        app.ultimoEscenario = "Claro del bosque";
        app.GuardarConfig();
        app.CargarBiblioteca();
    }
    if (pantalla == "menu") { InicioIrAMenu(); return; }
    if (pantalla == "visor") { app.pantalla = P_VISOR; return; }
    auto dirs = ListarCampanas(app.dirCampanas);
    std::string objetivo, otra;
    for (auto& d : dirs) {
        Campana c;
        c.Cargar(d);
        if (c.nombre == "Guerra de Facciones") objetivo = d;
        else otra = d;
    }
    if (pantalla == "importar") objetivo = otra;
    app.AbrirCampana(objetivo);
    if (pantalla == "campana") CampanaIrATab(0);
    if (pantalla == "importar") CampanaIrATab(2);
    if (pantalla == "ficha" && !app.campana.personajes.empty()) {
        app.campanaFicha = &app.campana;
        app.pjEditando = app.campana.personajes[0].id;
        app.pantalla = P_FICHA;
    }
    if (pantalla == "tablero") {
        app.AbrirEscenario("Claro del bosque");
        TableroPrueba(app);
    }
}

int main() {
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1600, 900, "Tablero D&D — Game Master");
    SetWindowMinSize(1200, 720);
    SetExitKey(KEY_NULL);  // Esc no cierra el programa
    SetTargetFPS(144);

    App app;
    app.dirBase = GetApplicationDirectory();
    app.dirModelos = (fs::path(app.dirBase) / "assets" / "modelos").string();
    // los datos del usuario van junto al ejecutable (o donde diga DND_DATOS, para pruebas)
    std::string datos = getenv("DND_DATOS") ? getenv("DND_DATOS") : app.dirBase;
    app.dirDatos = datos;
    app.dirCampanas = (fs::path(datos) / "campanas").string();
    app.dirBiblioteca = (fs::path(datos) / "personajes").string();
    std::error_code ec;
    fs::create_directories(app.dirCampanas, ec);

    ui::Iniciar((fs::path(app.dirBase) / "assets/fuentes/DejaVuSans.ttf").string(),
                (fs::path(app.dirBase) / "assets/fuentes/DejaVuSans-Bold.ttf").string());
    CargarCatalogo(app.dirModelos);
    render::Iniciar(app.dirModelos);
    figuras::Iniciar((fs::path(app.dirBase) / "assets" / "personajes").string());
    dados3d::Iniciar();
    retratos::Iniciar((fs::path(app.dirDatos) / "retratos").string());
    CargarIdiomas((fs::path(app.dirBase) / "assets").string());
    glosario::Iniciar((fs::path(app.dirBase) / "assets").string());
    app.CargarConfig();
    if (getenv("DND_IDIOMA")) FijarIdioma(std::string(getenv("DND_IDIOMA")) == "en" ? IDIOMA_EN : IDIOMA_ES);
    app.CargarBiblioteca();

    const char* captura = getenv("DND_CAPTURA");
    std::string pantallaPrueba = getenv("DND_PANTALLA") ? getenv("DND_PANTALLA") : "intro";
    if (captura) PrepararPrueba(app, pantallaPrueba);
    int frame = 0;

    while (!WindowShouldClose() && !app.salir) {
        ui::ComenzarFrame();
        InicioPreRender(app);
        FichaPreRender(app);
        BeginDrawing();
        ClearBackground(ui::FONDO);
        switch (app.pantalla) {
            case P_INICIO: PantallaInicio(app); break;
            case P_VISOR: PantallaVisor(app); break;
            case P_CAMPANA: PantallaCampana(app); break;
            case P_FICHA: PantallaFicha(app); break;
            case P_TABLERO: PantallaTablero(app); break;
        }
        if (IsKeyPressed(KEY_F2)) glosario::Alternar();
        glosario::Dibujar((float)GetScreenWidth(), (float)GetScreenHeight());
        ui::DibujarAvisos();
        if (captura && ++frame == 150) {
            rlDrawRenderBatchActive();  // vaciar el lote pendiente antes de leer la pantalla
            Image img = LoadImageFromScreen();
            ExportImage(img, captura);
            UnloadImage(img);
            app.salir = true;
        }
        EndDrawing();
    }
    // guardar al salir
    if (app.pantalla == P_TABLERO) app.GuardarEscenario();
    app.GuardarCampana();
    app.GuardarBiblioteca();

    retratos::Terminar();
    dados3d::Terminar();
    figuras::Terminar();
    render::Terminar();
    ui::Terminar();
    CloseWindow();
    return 0;
}
