#include "figuras.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>

#include "campana.hpp"
#include "raylib.h"
#include "raymath.h"
#include "render.hpp"

namespace fs = std::filesystem;

namespace figuras {

static const char* NOMBRE_ANIM[N_ANIM] = {"reposo", "caminar", "atacar", "recibir_golpe", "muerte", "hablar",
                                          "interactuar"};
static const bool BUCLE[N_ANIM] = {true, true, false, false, false, true, false};

struct Pieza3D {
    Model m{};
    bool ok = false;
};

struct Cuerpo3D {
    bool cargado = false, ok = false;
    Model cuerpo{};
    ModelAnimation* anims = nullptr;
    int nAnims = 0;
    int indice[N_ANIM];
    float altura = 1.2f;
    std::map<std::string, Pieza3D> piezas;
};

static std::string g_dir;
static std::map<std::string, Cuerpo3D> g_cuerpos;

struct Estado {
    std::string cuerpo;
    Equipo eq;
    Anim anim = REPOSO;
    double inicio = 0;
    bool caido = false;
    bool hayPos = false;
    Vector3 pos{};
    float giro = 0;
};
static std::map<int, Estado> g_estado;

void Iniciar(const std::string& carpeta) { g_dir = carpeta; }

void Terminar() {
    for (auto& [id, c] : g_cuerpos) {
        if (!c.ok) continue;
        UnloadModel(c.cuerpo);
        if (c.anims) UnloadModelAnimations(c.anims, c.nAnims);
        for (auto& [n, p] : c.piezas)
            if (p.ok) UnloadModel(p.m);
    }
    g_cuerpos.clear();
}

static Cuerpo3D& Cargar(const std::string& id) {
    Cuerpo3D& c = g_cuerpos[id];
    if (c.cargado) return c;
    c.cargado = true;
    for (int& i : c.indice) i = -1;
    std::string ruta = (fs::path(g_dir) / id / "cuerpo.glb").string();
    if (!fs::exists(ruta)) return c;
    c.cuerpo = render::CargarModeloSuelto(ruta);
    c.ok = c.cuerpo.meshCount > 0 && c.cuerpo.boneCount > 0;
    if (!c.ok) return c;
    c.anims = LoadModelAnimations(ruta.c_str(), &c.nAnims);
    for (int a = 0; a < c.nAnims; a++)
        for (int k = 0; k < N_ANIM; k++)
            if (std::strcmp(c.anims[a].name, NOMBRE_ANIM[k]) == 0) c.indice[k] = a;
    std::ifstream f(fs::path(g_dir) / id / "info.txt");
    std::string l;
    while (std::getline(f, l))
        if (l.rfind("altura=", 0) == 0) c.altura = std::stof(l.substr(7));
    return c;
}

static Pieza3D& PiezaDe(Cuerpo3D& c, const std::string& id, const std::string& nombre) {
    auto it = c.piezas.find(nombre);
    if (it != c.piezas.end()) return it->second;
    Pieza3D& p = c.piezas[nombre];
    std::string ruta = (fs::path(g_dir) / id / (nombre + ".glb")).string();
    if (fs::exists(ruta)) {
        p.m = render::CargarModeloSuelto(ruta);
        p.ok = p.m.meshCount > 0 && p.m.boneCount == c.cuerpo.boneCount;
    }
    return p;
}

std::string Cuerpo(const std::string& raza, char sexo) {
    if (raza.empty() || g_dir.empty()) return "";
    std::string id = raza + "_" + (sexo == 'f' ? "f" : "m");
    static std::map<std::string, bool> existe;
    auto it = existe.find(id);
    if (it == existe.end()) it = existe.emplace(id, fs::exists(fs::path(g_dir) / id / "cuerpo.glb")).first;
    return it->second ? id : "";
}

std::string CuerpoDeRaza(const std::string& modelo, const std::string& nombre, char sexo) {
    std::string c = Cuerpo(modelo, sexo);
    if (!c.empty()) return c;
    // por nombre de raza (campañas creadas antes de las figuras o razas renombradas)
    static const std::pair<const char*, const char*> MAPA[] = {
        {"Humano", "humano"},     {"Elfo de la noche", "elfo_noche"}, {"Nocheterna", "elfo_noche"},
        {"Elfo de sangre", "elfo_sangre"}, {"Alto elfo", "elfo_sangre"}, {"Elfo", "elfo"},
        {"Enano", "enano"},       {"Mediano", "mediano"},  {"Gnomo", "gnomo"},   {"Orco", "orco"},
        {"Goliat", "goliat"},     {"Dracónido", "draconido"}, {"Tiefling", "tiefling"},
        {"Trol", "trol"},         {"Hombre-toro", "hombre_toro"}, {"Tauren", "hombre_toro"},
        {"No-muerto", "no_muerto"}, {"Renegado", "no_muerto"}, {"Goblin", "goblin"},
        {"Draenei", "draenei"},   {"Krokul", "draenei"},   {"Pandaren", "pandaren"}, {"Huargen", "huargen"}};
    for (auto& [n, id] : MAPA)
        if (nombre.rfind(n, 0) == 0) return Cuerpo(id, sexo);
    return "";
}

static const Color PALETA[] = {{170, 40, 40, 255}, {40, 80, 170, 255},  {50, 130, 60, 255},  {120, 60, 150, 255},
                               {200, 160, 60, 255}, {60, 60, 66, 255},  {225, 220, 205, 255}, {130, 85, 50, 255}};

Equipo EquipoDe(const Personaje& pj) {
    Equipo e;
    int a = pj.armadura;
    bool placas = a >= 11;
    if (a == 0) e.piezas.push_back("ropa_torso");
    else if (a <= 4) e.piezas.push_back("cuero_torso");
    else if (a <= 10) e.piezas.push_back("malla_torso");
    else e.piezas.insert(e.piezas.end(), {"placas_torso", "placas_piernas", "guanteletes"});
    if (!placas) e.piezas.push_back("ropa_piernas");
    e.piezas.push_back("botas");
    if (pj.escudo) e.piezas.push_back("escudo");
    if (!pj.arma.empty() && pj.arma != "-") e.piezas.push_back(pj.arma);
    if (!pj.cabeza.empty() && pj.cabeza != "-") e.piezas.push_back(pj.cabeza);
    if (pj.capa) e.piezas.push_back("capa");
    e.tela = PALETA[std::clamp(pj.colorRopa, 0, (int)(sizeof PALETA / sizeof *PALETA) - 1)];
    return e;
}

float Altura(const std::string& cuerpo) { return Cargar(cuerpo).altura; }

// --------------------------------------------------------------- estado
void Registrar(int uid, const std::string& cuerpo, const Equipo& eq) {
    Estado& s = g_estado[uid];
    if (s.cuerpo != cuerpo) {
        s.anim = REPOSO;
        s.inicio = GetTime();
    }
    s.cuerpo = cuerpo;
    s.eq = eq;
}

bool Registrada(int uid) { return g_estado.count(uid) > 0; }

float AlturaUid(int uid) {
    auto it = g_estado.find(uid);
    return it == g_estado.end() ? 1.0f : Cargar(it->second.cuerpo).altura;
}

void Reproducir(int uid, Anim a) {
    auto it = g_estado.find(uid);
    if (it == g_estado.end()) return;
    if (it->second.caido && a != MUERTE) return;
    it->second.anim = a;
    it->second.inicio = GetTime();
}

void FijarCaido(int uid, bool caido) {
    auto it = g_estado.find(uid);
    if (it == g_estado.end() || it->second.caido == caido) return;
    it->second.caido = caido;
    it->second.anim = caido ? MUERTE : REPOSO;
    it->second.inicio = GetTime();
}

void Olvidar() { g_estado.clear(); }

static float AnguloCorto(float a) {
    while (a > 180) a -= 360;
    while (a < -180) a += 360;
    return a;
}

void Seguir(int uid, Vector3 destino, float giroDestino, float dt, Vector3& pos, float& giro) {
    auto it = g_estado.find(uid);
    if (it == g_estado.end()) {
        pos = destino;
        giro = giroDestino;
        return;
    }
    Estado& s = it->second;
    if (!s.hayPos) {
        s.hayPos = true;
        s.pos = destino;
        s.giro = giroDestino;
    }
    Vector3 d = Vector3Subtract(destino, s.pos);
    float dist = std::sqrt(d.x * d.x + d.z * d.z);
    if (dist > 12) {   // salto grande (deshacer, cargar...): sin animación
        s.pos = destino;
        dist = 0;
    }
    float objetivoGiro = giroDestino;
    if (dist > 0.02f) {
        float paso = std::min(dist, 3.2f * dt);   // casillas por segundo
        s.pos.x += d.x / dist * paso;
        s.pos.z += d.z / dist * paso;
        s.pos.y = destino.y;
        objetivoGiro = std::atan2(d.x, d.z) * RAD2DEG;   // mirar hacia donde camina
        if (s.anim == REPOSO || s.anim == HABLAR) {
            s.anim = CAMINAR;
            s.inicio = GetTime();
        }
    } else {
        s.pos = destino;
        if (s.anim == CAMINAR) {
            s.anim = REPOSO;
            s.inicio = GetTime();
        }
    }
    s.giro += AnguloCorto(objetivoGiro - s.giro) * std::min(1.0f, dt * 10);
    pos = s.pos;
    giro = s.giro;
}

static void DibujarCon(Cuerpo3D& c, const std::string& id, const Equipo& eq, Anim a, float t, Vector3 pos,
                       float giro, float escala, Color tinte) {
    int ia = c.indice[a];
    if (ia < 0) ia = c.indice[REPOSO];
    int frame = 0;
    if (ia >= 0) {
        int n = std::max(1, c.anims[ia].frameCount);
        frame = (int)(t * 60.0f);
        frame = BUCLE[a] ? frame % n : std::min(frame, n - 1);
        UpdateModelAnimation(c.cuerpo, c.anims[ia], frame);
    }
    Vector3 eje{0, 1, 0}, esc{escala, escala, escala};
    DrawModelEx(c.cuerpo, pos, eje, giro, esc, tinte);
    for (auto& nombre : eq.piezas) {
        Pieza3D& p = PiezaDe(c, id, nombre);
        if (!p.ok) continue;
        if (ia >= 0) UpdateModelAnimation(p.m, c.anims[ia], frame);
        bool tela = nombre == "ropa_torso" || nombre == "ropa_piernas" || nombre == "capa" || nombre == "capucha" ||
                    nombre == "sombrero";
        Color col = tela ? eq.tela : WHITE;
        col.a = tinte.a;
        DrawModelEx(p.m, pos, eje, giro, esc, col);
    }
}

void Dibujar(int uid, Vector3 pos, float giro, float escala, Color tinte) {
    auto it = g_estado.find(uid);
    if (it == g_estado.end()) return;
    Estado& s = it->second;
    Cuerpo3D& c = Cargar(s.cuerpo);
    if (!c.ok) return;
    Anim a = s.anim;
    float t = (float)(GetTime() - s.inicio);
    // las animaciones de una vez vuelven al reposo al terminar (salvo la muerte)
    if (!BUCLE[a] && a != MUERTE) {
        int ia = c.indice[a];
        float dur = ia >= 0 ? c.anims[ia].frameCount / 60.0f : 0;
        if (t > dur) {
            s.anim = a = REPOSO;
            s.inicio = GetTime();
            t = 0;
        }
    }
    if (a == HABLAR && t > 4.0f) {   // hablar dura unos segundos
        s.anim = a = REPOSO;
        s.inicio = GetTime();
        t = 0;
    }
    DibujarCon(c, s.cuerpo, s.eq, a, t, pos, giro, escala, tinte);
}

void DibujarSuelta(const std::string& cuerpo, const Equipo& eq, Anim a, float t, Vector3 pos, float giro,
                   float escala) {
    Cuerpo3D& c = Cargar(cuerpo);
    if (c.ok) DibujarCon(c, cuerpo, eq, a, t, pos, giro, escala, WHITE);
}

}  // namespace figuras
