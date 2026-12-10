#include "escena.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "idioma.hpp"

namespace fs = std::filesystem;

const char* NOMBRE_TERRENO[N_TERRENO] = {"Hierba", "Tierra", "Piedra", "Arena",
                                         "Agua",   "Lava",   "Nieve",  "Madera"};

// Modelos incluidos. PG/CA/iniciativa/velocidad tomados de los bloques de estadísticas del SRD 5.2.1
// cuando existen (esqueleto, zombi, lobo, troll, guerrero goblin, dragón rojo adulto); el resto son orientativos.
static std::vector<InfoModelo> g_catalogo = {
    // id           nombre visible     ficha  tam  pv  ca  bando
    {"guerrero",  "Guerrero",          true,  1,  30, 18, BANDO_A, 2, 9},
    {"mago",      "Mago",              true,  1,  18, 12, BANDO_A, 2, 9},
    {"arquero",   "Explorador",        true,  1,  24, 15, BANDO_A, 3, 9},
    {"enano",     "Enano",             true,  1,  32, 17, BANDO_A, 0, 9},
    {"elfo",      "Elfo",              true,  1,  22, 15, BANDO_A, 3, 9},
    {"gnomo",     "Gnomo",             true,  1,  16, 13, BANDO_A, 2, 9},
    {"orco",      "Orco",              true,  1,  15, 13, BANDO_B, 1, 9},
    {"trol",      "Trol",              true,  2,  94, 15, BANDO_B, 1, 9},
    {"minotauro", "Hombre-toro",       true,  1,  45, 14, BANDO_B, 0, 12},
    {"goblin",    "Guerrero goblin",   true,  1,  10, 15, BANDO_B, 2, 9},
    {"esqueleto", "Esqueleto",         true,  1,  13, 14, BANDO_B, 3, 9},
    {"zombi",     "Zombi",             true,  1,  15,  8, BANDO_B, -2, 6},
    {"lobo",      "Lobo",              true,  1,  11, 12, BANDO_B, 2, 12},
    {"dragon",    "Dragón rojo adulto", true, 3, 256, 19, BANDO_B, 12, 12},
    {"pino",      "Pino",              false, 1,   0,  0, NEUTRAL},
    {"arbol",     "Árbol",             false, 1,   0,  0, NEUTRAL},
    {"roca",      "Roca",              false, 1,   0,  0, NEUTRAL},
    {"muro",      "Muro",              false, 1,   0,  0, NEUTRAL},
    {"puerta",    "Puerta",            false, 1,   0,  0, NEUTRAL},
    {"columna",   "Columna",           false, 1,   0,  0, NEUTRAL},
    {"barril",    "Barril",            false, 1,   0,  0, NEUTRAL},
    {"cofre",     "Cofre",             false, 1,   0,  0, NEUTRAL},
    {"hoguera",   "Hoguera",           false, 1,   0,  0, NEUTRAL},
    {"antorcha",  "Antorcha",          false, 1,   0,  0, NEUTRAL},
};

std::vector<InfoModelo>& Catalogo() { return g_catalogo; }

void CargarCatalogo(const std::string& carpeta) {
    // Cualquier .glb que el GM deje en la carpeta se añade como ficha.
    // Si el nombre empieza por "deco_" se trata como decorado.
    std::error_code ec;
    std::vector<std::string> extra;
    for (auto& e : fs::directory_iterator(carpeta, ec)) {
        if (!e.is_regular_file()) continue;
        auto p = e.path();
        if (p.extension() != ".glb" && p.extension() != ".gltf") continue;
        std::string id = p.stem().string();
        if (!BuscarModelo(id)) extra.push_back(id);
    }
    std::sort(extra.begin(), extra.end());
    for (auto& id : extra) {
        bool deco = id.rfind("deco_", 0) == 0;
        std::string nombre = deco ? id.substr(5) : id;
        std::replace(nombre.begin(), nombre.end(), '_', ' ');
        if (!nombre.empty()) nombre[0] = (char)toupper((unsigned char)nombre[0]);
        g_catalogo.push_back({id, nombre, !deco, 1, deco ? 0 : 10, deco ? 0 : 10,
                              (uint8_t)(deco ? NEUTRAL : BANDO_B)});
    }
}

const InfoModelo* BuscarModelo(const std::string& id) {
    for (auto& m : g_catalogo)
        if (m.id == id) return &m;
    return nullptr;
}

void Escena::Redimensionar(int w, int h) {
    std::vector<Celda> nuevas(w * h);
    for (int z = 0; z < std::min(h, alto); z++)
        for (int x = 0; x < std::min(w, ancho); x++)
            if (!celdas.empty()) nuevas[z * w + x] = celdas[z * ancho + x];
    ancho = w;
    alto = h;
    celdas.swap(nuevas);
}

float Escena::AlturaCelda(int x, int z) const {
    if (!Dentro(x, z)) return 0.0f;
    const Celda& c = At(x, z);
    float h = c.altura * ALTO_NIVEL;
    if (c.terreno == AGUA || c.terreno == LAVA) h -= 0.12f;
    return h;
}

float Escena::AlturaSuelo(int x, int z, int tam) const {
    float h = -1e9f;
    for (int dz = 0; dz < tam; dz++)
        for (int dx = 0; dx < tam; dx++)
            if (Dentro(x + dx, z + dz)) h = std::max(h, AlturaCelda(x + dx, z + dz));
    return h < -1e8f ? 0.0f : h;
}

// ----------------------------------------------------------- formato de archivo
// DNDTABLERO 1
// TAMANO <ancho> <alto>
// BANDO <i> <nombre...>
// FILA <z> <2 caracteres por celda: terreno '0'+t, altura 'a'+h>
// NOTA <una línea de las notas del DM>
// PIEZA <modelo> <x> <z> <rot> <tam> <bando> <pv> <pvMax> <ca> <oculta> <pjId|-> <ini> <vel> <estados> <nombre...>

bool Escena::Guardar(const std::string& ruta) const {
    std::error_code ec;
    fs::create_directories(fs::path(ruta).parent_path(), ec);
    std::ofstream f(ruta, std::ios::binary);
    if (!f) return false;
    f << "DNDTABLERO 1\n";
    f << "TAMANO " << ancho << " " << alto << "\n";
    for (int i = 0; i < N_BANDO; i++) f << "BANDO " << i << " " << nombreBando[i] << "\n";
    {
        std::istringstream ns(notas);
        std::string l;
        while (std::getline(ns, l)) f << "NOTA " << l << "\n";
    }
    for (int z = 0; z < alto; z++) {
        f << "FILA " << z << " ";
        for (int x = 0; x < ancho; x++) {
            const Celda& c = At(x, z);
            f << (char)('0' + c.terreno) << (char)('a' + c.altura);
        }
        f << "\n";
    }
    for (auto& p : piezas)
        f << "PIEZA " << p.modelo << " " << p.x << " " << p.z << " " << p.rot << " " << p.tam << " "
          << (int)p.bando << " " << p.pv << " " << p.pvMax << " " << p.ca << " " << (p.oculta ? 1 : 0) << " "
          << (p.pjId.empty() ? "-" : p.pjId) << " " << p.ini << " " << p.velocidad << " " << p.estados << " "
          << p.nombre << "\n";
    return (bool)f;
}

bool Escena::Cargar(const std::string& ruta) {
    std::ifstream f(ruta, std::ios::binary);
    if (!f) return false;
    std::string linea;
    if (!std::getline(f, linea) || linea.rfind("DNDTABLERO", 0) != 0) return false;
    Escena e;
    e.celdas.clear();
    while (std::getline(f, linea)) {
        if (!linea.empty() && linea.back() == '\r') linea.pop_back();
        std::istringstream ss(linea);
        std::string cmd;
        ss >> cmd;
        auto resto = [&]() {
            std::string r;
            std::getline(ss, r);
            if (!r.empty() && r[0] == ' ') r.erase(0, 1);
            return r;
        };
        if (cmd == "TAMANO") {
            int w = 0, h = 0;
            ss >> w >> h;
            if (w < 1 || h < 1 || w > 200 || h > 200) return false;
            e.ancho = w;
            e.alto = h;
            e.celdas.assign(w * h, Celda{});
        } else if (cmd == "BANDO") {
            int i = -1;
            ss >> i;
            if (i >= 0 && i < N_BANDO) e.nombreBando[i] = resto();
        } else if (cmd == "NOTA") {
            if (!e.notas.empty()) e.notas += "\n";
            e.notas += resto();
        } else if (cmd == "FILA") {
            int z = -1;
            std::string datos;
            ss >> z >> datos;
            if (z < 0 || z >= e.alto) continue;
            for (int x = 0; x < e.ancho && 2 * x + 1 < (int)datos.size(); x++) {
                Celda& c = e.At(x, z);
                c.terreno = (uint8_t)std::clamp(datos[2 * x] - '0', 0, N_TERRENO - 1);
                c.altura = (int8_t)std::clamp(datos[2 * x + 1] - 'a', 0, ALTURA_MAX);
            }
        } else if (cmd == "PIEZA") {
            Pieza p;
            int bando = 0, oculta = 0;
            ss >> p.modelo >> p.x >> p.z >> p.rot >> p.tam >> bando >> p.pv >> p.pvMax >> p.ca >> oculta >> p.pjId >>
                p.ini >> p.velocidad >> p.estados;
            if (!ss) continue;
            if (p.pjId == "-") p.pjId.clear();
            p.bando = (uint8_t)std::clamp(bando, 0, N_BANDO - 1);
            p.oculta = oculta != 0;
            p.rot &= 3;
            p.tam = std::clamp(p.tam, 1, 4);
            p.nombre = resto();
            e.piezas.push_back(p);
        }
    }
    if (e.celdas.empty()) return false;
    *this = std::move(e);
    return true;
}

// Escenario de demostración: claro del bosque con ruinas y un campamento enemigo.
void Escena::EjemploInicial() {
    ancho = 24;
    alto = 18;
    celdas.assign(ancho * alto, Celda{});
    piezas.clear();
    auto P = [&](const char* m, int x, int z, int rot = 0, const char* nombre = nullptr) {
        const InfoModelo* info = BuscarModelo(m);
        Pieza p;
        p.modelo = m;
        p.x = x;
        p.z = z;
        p.rot = rot;
        if (info) {
            p.tam = info->tam;
            p.bando = info->bando;
            p.pv = p.pvMax = info->pv;
            p.ca = info->ca;
            p.ini = info->ini;
            p.velocidad = info->velocidad;
            p.nombre = nombre ? tr(nombre) : (info->ficha ? tr(info->nombre) : "");
        }
        piezas.push_back(p);
    };
    // camino de tierra en diagonal
    for (int x = 0; x < ancho; x++) {
        int z = 9 + (int)(2.5f * std::sin(x * 0.35f));
        for (int dz = -1; dz <= 0; dz++)
            if (Dentro(x, z + dz)) At(x, z + dz).terreno = TIERRA;
    }
    // río al este
    for (int z = 0; z < alto; z++) {
        int x = 19 + (z / 6);
        for (int dx = 0; dx < 2; dx++)
            if (Dentro(x + dx, z)) At(x + dx, z).terreno = AGUA;
    }
    // colina con ruinas al norte
    for (int z = 1; z < 6; z++)
        for (int x = 3; x < 10; x++) {
            int d = std::max(std::abs(x - 6), std::abs(z - 3));
            At(x, z).altura = (int8_t)std::max(0, 3 - d);
            At(x, z).terreno = d < 2 ? PIEDRA : HIERBA;
        }
    for (int x = 4; x < 9; x++) P("muro", x, 1);
    P("columna", 4, 4);
    P("columna", 8, 4);
    P("puerta", 6, 1);
    P("cofre", 6, 3, 2);
    // bosque
    const int arboles[][2] = {{1, 7}, {2, 13}, {0, 15}, {4, 16}, {12, 2}, {14, 1}, {16, 15},
                              {11, 16}, {1, 2}, {15, 5}, {0, 10}, {13, 13}};
    for (int i = 0; i < 12; i++) P(i % 3 ? "pino" : "arbol", arboles[i][0], arboles[i][1]);
    P("roca", 10, 12);
    P("roca", 17, 3);
    // campamento enemigo
    P("hoguera", 14, 9);
    P("barril", 16, 8);
    P("barril", 16, 10);
    P("antorcha", 12, 8);
    P("orco", 15, 11, 3, "Orco saqueador");
    P("orco", 13, 10, 1, "Orco rastreador");
    P("trol", 15, 7, 3, "Trol cazador");
    P("lobo", 12, 11, 1);
    // grupo de jugadores
    P("guerrero", 3, 10, 1, "Guerrero");
    P("mago", 2, 9, 1, "Maga");
    P("enano", 4, 8, 1, "Enano");
    P("elfo", 3, 12, 1, "Elfa");
}

void Escena::Rellenar(int x0, int z0, int x1, int z1, uint8_t terreno, int altura) {
    for (int z = std::min(z0, z1); z <= std::max(z0, z1); z++)
        for (int x = std::min(x0, x1); x <= std::max(x0, x1); x++)
            if (Dentro(x, z)) {
                At(x, z).terreno = terreno;
                if (altura >= 0) At(x, z).altura = (int8_t)std::clamp(altura, 0, ALTURA_MAX);
            }
}

Pieza& Escena::Poner(const std::string& m, int x, int z, int rot, const std::string& nombre, int bando, bool oculta) {
    const InfoModelo* info = BuscarModelo(m);
    Pieza p;
    p.modelo = m;
    p.x = x;
    p.z = z;
    p.rot = rot & 3;
    p.oculta = oculta;
    if (info) {
        p.tam = info->tam;
        p.bando = info->bando;
        p.pv = p.pvMax = info->pv;
        p.ca = info->ca;
        p.ini = info->ini;
        p.velocidad = info->velocidad;
        p.nombre = info->ficha ? tr(info->nombre) : "";
    }
    if (!nombre.empty()) p.nombre = nombre;
    if (bando >= 0) p.bando = (uint8_t)bando;
    piezas.push_back(p);
    return piezas.back();
}
