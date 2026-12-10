#include "campana.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "idioma.hpp"

namespace fs = std::filesystem;

// ------------------------------------------------------------- personaje
int Personaje::Puntuacion(Car c) const { return std::clamp(base[c] + mejoras[c], 1, 30); }

int Personaje::PVMax(const Raza* r) const {
    const Clase* cl = BuscarClase(clase);
    int d = cl ? cl->dadoGolpe : 8;
    int con = Mod(CON);
    // Nivel 1: máximo del dado + Con. Siguientes niveles: valor fijo (d/2 + 1) + Con, mínimo 1.
    int pv = std::max(1, d + con);
    for (int n = 2; n <= nivel; n++) pv += std::max(1, d / 2 + 1 + con);
    if (r) pv += r->pvExtraPorNivel * nivel;
    return pv;
}

int Personaje::CA() const {
    if (caManual > 0) return caManual;
    const Armadura& a = ARMADURAS[std::clamp(armadura, 0, (int)ARMADURAS.size() - 1)];
    int des = Mod(DES);
    int ca;
    if (armadura == 0) {
        ca = 10 + des;
        // Defensa sin armadura
        if (clase == "Bárbaro") ca += Mod(CON);
        else if (clase == "Monje" && !escudo) ca += Mod(SAB);
    } else {
        ca = a.base + (a.maxDes < 0 ? des : std::min(des, a.maxDes));
    }
    if (escudo) ca += 2;
    return ca;
}

int Personaje::Salvacion(Car c) const {
    const Clase* cl = BuscarClase(clase);
    bool comp = cl && (cl->salvaciones[0] == c || cl->salvaciones[1] == c);
    return Mod(c) + (comp ? Competencia() : 0);
}

int Personaje::BonoHabilidad(int h) const {
    if (h < 0 || h >= (int)HABILIDADES.size()) return 0;
    return Mod(HABILIDADES[h].car) + ((habilidades >> h) & 1u ? Competencia() : 0);
}

float Personaje::Velocidad(const Raza* r) const { return r ? r->velocidad : 9.0f; }

void Personaje::SubirNivel(const Raza* r) {
    if (nivel >= 20) return;
    bool alMax = pvActual < 0 || pvActual >= PVMax(r);
    nivel++;
    px = std::max(px, PXParaNivel(nivel));
    // Mejora de puntuación de característica (+2 a repartir)
    bool mejora = nivel == 4 || nivel == 8 || nivel == 12 || nivel == 16;
    if (clase == "Guerrero" && (nivel == 6 || nivel == 14)) mejora = true;
    if (clase == "Pícaro" && nivel == 10) mejora = true;
    if (mejora) puntosMejoraPendientes += 2;
    if (nivel == 19) puntosMejoraPendientes += 1;  // Don épico
    if (alMax) pvActual = -1;
}

void Personaje::AplicarConjuntoEstandar() {
    const Clase* cl = BuscarClase(clase);
    if (!cl) return;
    for (int i = 0; i < N_CAR; i++) base[i] = cl->estandar[i];
    // Trasfondo: +2 a la primera de sus características y +1 a la segunda
    for (auto& t : TRASFONDOS)
        if (trasfondo == t.nombre) {
            base[t.caracteristicas[0]] += 2;
            base[t.caracteristicas[1]] += 1;
        }
}

// --------------------------------------------------------------- campaña
static std::string Minus(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}

const Raza* Campana::BuscarRaza(const std::string& n) const {
    for (auto& r : razas)
        if (Minus(r.nombre) == Minus(n)) return &r;
    return nullptr;
}

bool Campana::ClasePermitida(const std::string& c) const {
    return std::find(clases.begin(), clases.end(), c) != clases.end();
}

Personaje* Campana::BuscarPJ(const std::string& id) {
    for (auto& p : personajes)
        if (p.id == id) return &p;
    return nullptr;
}

std::string Campana::NuevoId() const {
    for (int i = 1;; i++) {
        std::string id = "pj" + std::to_string(i);
        bool usado = false;
        for (auto& p : personajes) usado |= p.id == id;
        if (!usado) return id;
    }
}

std::vector<std::string> Campana::Escenarios() const {
    std::vector<std::string> v;
    std::error_code ec;
    for (auto& e : fs::directory_iterator(fs::path(carpeta) / "escenarios", ec))
        if (e.is_regular_file() && e.path().extension() == ".dnd") v.push_back(e.path().stem().string());
    std::sort(v.begin(), v.end());
    return v;
}

std::string Campana::RutaEscenario(const std::string& n) const {
    return (fs::path(carpeta) / "escenarios" / (n + ".dnd")).string();
}

std::string NuevoUidGlobal() {
    char b[24];
    snprintf(b, sizeof b, "%08x%08x", (unsigned)Rng()(), (unsigned)Rng()());
    return b;
}

void AnotarHistorial(Personaje& p, const std::string& c) {
    if (c.empty()) return;
    if (std::find(p.historial.begin(), p.historial.end(), c) == p.historial.end()) p.historial.push_back(c);
}

bool Campana::Contiene(const std::string& uid) const {
    for (auto& p : personajes)
        if (!uid.empty() && p.uid == uid) return true;
    return false;
}

// Sustituye %1 y %2 en un texto traducido
static std::string Rellenar(std::string s, const std::string& a, const std::string& b) {
    size_t i = s.find("%1");
    if (i != std::string::npos) s.replace(i, 2, a);
    i = s.find("%2");
    if (i != std::string::npos) s.replace(i, 2, b);
    return s;
}

std::string NombreTamano(const std::string& t) {
    std::string clave = "Tamaño " + t;
    std::string r = tr(clave);
    return r == clave ? t : r;
}

std::string Campana::MotivoRechazo(const Personaje& pj) const {
    if (Contiene(pj.uid)) return tr("Ya forma parte de esta campaña.");
    if (!BuscarRaza(pj.raza))
        return Rellenar(tr("La raza \"%1\" no existe en el mundo de \"%2\"."), tr(pj.raza), nombre);
    if (!ClasePermitida(pj.clase))
        return Rellenar(tr("La clase \"%1\" no está permitida en \"%2\"."), tr(pj.clase), nombre);
    return "";
}

Personaje Campana::Adaptar(const Personaje& pj) const {
    Personaje n = pj;
    n.id = NuevoId();
    n.nivel = std::clamp(nivelInicial, 1, 20);
    n.px = PXParaNivel(n.nivel);
    for (int i = 0; i < N_CAR; i++) n.mejoras[i] = 0;
    n.puntosMejoraPendientes = 0;
    // Si la campaña empieza por encima de nivel 1, se conceden las mejoras que tocarían.
    Personaje tmp = n;
    tmp.nivel = 1;
    for (int k = 1; k < n.nivel; k++) tmp.SubirNivel(nullptr);
    n.puntosMejoraPendientes = tmp.puntosMejoraPendientes;
    n.pvActual = -1;
    n.pvTemporales = 0;
    n.cansancio = 0;
    n.salvMuerteExitos = n.salvMuerteFallos = 0;
    n.campanaOrigen = nombre;
    if (n.uid.empty()) n.uid = NuevoUidGlobal();
    AnotarHistorial(n, nombre);
    if (const Raza* r = BuscarRaza(pj.raza)) n.raza = r->nombre;  // normaliza mayúsculas
    return n;
}

// ------------------------------------------------------------ persistencia
static std::string Esc(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c == '\n') o += "\\n";
        else if (c == '\\') o += "\\\\";
        else if (c != '\r') o += c;
    }
    return o;
}
static std::string Desesc(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            o += s[i + 1] == 'n' ? '\n' : s[i + 1];
            i++;
        } else o += s[i];
    }
    return o;
}

bool Campana::Guardar() const {
    std::error_code ec;
    fs::create_directories(fs::path(carpeta) / "escenarios", ec);
    std::ofstream f(fs::path(carpeta) / "campana.txt", std::ios::binary);
    if (!f) return false;
    f << "CAMPANA 1\n";
    f << "nombre=" << Esc(nombre) << "\nambientacion=" << Esc(ambientacion) << "\ndescripcion=" << Esc(descripcion)
      << "\nnivelInicial=" << nivelInicial << "\n";
    for (auto& c : clases) f << "clase=" << c << "\n";
    for (auto& r : razas) {
        f << "[RAZA]\nnombre=" << Esc(r.nombre) << "\ntamano=" << Esc(r.tamano) << "\nvelocidad=" << r.velocidad
          << "\nvision=" << r.vision << "\npvExtra=" << r.pvExtraPorNivel << "\nrasgos=" << Esc(r.rasgos)
          << "\nmodelo=" << r.modelo << "\n";
    }
    for (auto& p : personajes) {
        f << "[PJ]\nid=" << p.id << "\nuid=" << p.uid << "\nhistorial=";
        for (size_t i = 0; i < p.historial.size(); i++) f << (i ? "|" : "") << Esc(p.historial[i]);
        f << "\nnombre=" << Esc(p.nombre) << "\njugador=" << Esc(p.jugador)
          << "\nraza=" << Esc(p.raza) << "\nclase=" << p.clase << "\ntrasfondo=" << p.trasfondo
          << "\nmodelo=" << p.modelo << "\nnivel=" << p.nivel << "\npx=" << p.px << "\nbase=";
        for (int i = 0; i < N_CAR; i++) f << p.base[i] << (i + 1 < N_CAR ? " " : "\n");
        f << "mejoras=";
        for (int i = 0; i < N_CAR; i++) f << p.mejoras[i] << (i + 1 < N_CAR ? " " : "\n");
        f << "pendientes=" << p.puntosMejoraPendientes << "\narmadura=" << p.armadura << "\nescudo=" << p.escudo
          << "\ncaManual=" << p.caManual << "\nhabilidades=" << p.habilidades << "\npv=" << p.pvActual
          << "\npvTemp=" << p.pvTemporales << "\ncansancio=" << p.cansancio << "\nmuerte=" << p.salvMuerteExitos
          << " " << p.salvMuerteFallos << "\nsexo=" << p.sexo << "\narma=" << (p.arma.empty() ? "-" : p.arma)
          << "\ncabeza=" << (p.cabeza.empty() ? "-" : p.cabeza) << "\ncapa=" << p.capa
          << "\ncolorRopa=" << p.colorRopa << "\nnotas=" << Esc(p.notas) << "\norigen=" << Esc(p.campanaOrigen) << "\n";
    }
    return (bool)f;
}

bool Campana::Cargar(const std::string& dir) {
    std::ifstream f(fs::path(dir) / "campana.txt", std::ios::binary);
    if (!f) return false;
    std::string linea;
    if (!std::getline(f, linea) || linea.rfind("CAMPANA", 0) != 0) return false;
    Campana c;
    c.carpeta = dir;
    enum { GEN, RAZA, PJ } sec = GEN;
    while (std::getline(f, linea)) {
        if (!linea.empty() && linea.back() == '\r') linea.pop_back();
        if (linea == "[RAZA]") { sec = RAZA; c.razas.emplace_back(); continue; }
        if (linea == "[PJ]") { sec = PJ; c.personajes.emplace_back(); continue; }
        auto eq = linea.find('=');
        if (eq == std::string::npos) continue;
        std::string k = linea.substr(0, eq), v = Desesc(linea.substr(eq + 1));
        auto I = [&] { return std::atoi(v.c_str()); };
        auto F = [&] { return (float)std::atof(v.c_str()); };
        if (sec == GEN) {
            if (k == "nombre") c.nombre = v;
            else if (k == "ambientacion") c.ambientacion = v;
            else if (k == "descripcion") c.descripcion = v;
            else if (k == "nivelInicial") c.nivelInicial = std::clamp(I(), 1, 20);
            else if (k == "clase") c.clases.push_back(v);
        } else if (sec == RAZA) {
            Raza& r = c.razas.back();
            if (k == "nombre") r.nombre = v;
            else if (k == "tamano") r.tamano = v;
            else if (k == "velocidad") r.velocidad = F();
            else if (k == "vision") r.vision = F();
            else if (k == "pvExtra") r.pvExtraPorNivel = I();
            else if (k == "rasgos") r.rasgos = v;
            else if (k == "modelo") r.modelo = v;
        } else {
            Personaje& p = c.personajes.back();
            std::istringstream ss(v);
            if (k == "id") p.id = v;
            else if (k == "uid") p.uid = v;
            else if (k == "historial") {
                std::string parte;
                std::istringstream hs(v);
                while (std::getline(hs, parte, '|'))
                    if (!parte.empty()) p.historial.push_back(parte);
            }
            else if (k == "nombre") p.nombre = v;
            else if (k == "jugador") p.jugador = v;
            else if (k == "raza") p.raza = v;
            else if (k == "clase") p.clase = v;
            else if (k == "trasfondo") p.trasfondo = v;
            else if (k == "modelo") p.modelo = v;
            else if (k == "nivel") p.nivel = std::clamp(I(), 1, 20);
            else if (k == "px") p.px = I();
            else if (k == "base") for (int i = 0; i < N_CAR; i++) ss >> p.base[i];
            else if (k == "mejoras") for (int i = 0; i < N_CAR; i++) ss >> p.mejoras[i];
            else if (k == "pendientes") p.puntosMejoraPendientes = I();
            else if (k == "armadura") p.armadura = std::clamp(I(), 0, (int)ARMADURAS.size() - 1);
            else if (k == "escudo") p.escudo = I() != 0;
            else if (k == "sexo") p.sexo = v == "f" ? 'f' : 'm';
            else if (k == "arma") p.arma = v == "-" ? "" : v;
            else if (k == "cabeza") p.cabeza = v == "-" ? "" : v;
            else if (k == "capa") p.capa = I() != 0;
            else if (k == "colorRopa") p.colorRopa = std::clamp(I(), 0, 7);
            else if (k == "caManual") p.caManual = I();
            else if (k == "habilidades") p.habilidades = (unsigned)std::strtoul(v.c_str(), nullptr, 10);
            else if (k == "pv") p.pvActual = I();
            else if (k == "pvTemp") p.pvTemporales = I();
            else if (k == "cansancio") p.cansancio = std::clamp(I(), 0, CANSANCIO_MAX);
            else if (k == "muerte") ss >> p.salvMuerteExitos >> p.salvMuerteFallos;
            else if (k == "notas") p.notas = v;
            else if (k == "origen") p.campanaOrigen = v;
        }
    }
    // datos antiguos sin identidad global
    for (auto& p : c.personajes) {
        if (p.uid.empty()) p.uid = NuevoUidGlobal();
        if (c.nombre != "Biblioteca de personajes") AnotarHistorial(p, c.nombre);
    }
    *this = std::move(c);
    return true;
}

// ---------------------------------------------------------------- presets
std::string Slug(const std::string& s) {
    static const std::pair<const char*, char> acentos[] = {
        {"á", 'a'}, {"é", 'e'}, {"í", 'i'}, {"ó", 'o'}, {"ú", 'u'}, {"ñ", 'n'}, {"ü", 'u'},
        {"Á", 'a'}, {"É", 'e'}, {"Í", 'i'}, {"Ó", 'o'}, {"Ú", 'u'}, {"Ñ", 'n'}, {"Ü", 'u'}};
    std::string o;
    for (size_t i = 0; i < s.size();) {
        bool hecho = false;
        for (auto& a : acentos) {
            size_t n = std::char_traits<char>::length(a.first);
            if (s.compare(i, n, a.first) == 0) {
                o += a.second;
                i += n;
                hecho = true;
                break;
            }
        }
        if (hecho) continue;
        unsigned char c = (unsigned char)s[i++];
        if (std::isalnum(c)) o += (char)std::tolower(c);
        else if (!o.empty() && o.back() != '-') o += '-';
    }
    while (!o.empty() && o.back() == '-') o.pop_back();
    return o.empty() ? "campana" : o;
}

std::vector<std::string> ListarCampanas(const std::string& raiz) {
    std::vector<std::string> v;
    std::error_code ec;
    for (auto& e : fs::directory_iterator(raiz, ec))
        if (e.is_directory() && fs::exists(e.path() / "campana.txt")) v.push_back(e.path().string());
    std::sort(v.begin(), v.end());
    return v;
}

static Raza DeEspecie(const char* nombreSRD, const char* modelo) {
    Raza r;
    for (auto& e : ESPECIES_SRD)
        if (r.nombre.empty() && std::string(e.nombre) == nombreSRD) {
            r.nombre = e.nombre;
            r.tamano = e.tamano;
            r.velocidad = e.velocidad;
            r.vision = e.vision;
            r.pvExtraPorNivel = e.pvExtraPorNivel;
            r.rasgos = e.rasgos;
        }
    r.modelo = modelo;
    return r;
}

Campana CrearCampana(const std::string& raiz, const std::string& nombre, PresetCampana preset) {
    Campana c;
    c.nombre = nombre;
    std::string slug = Slug(nombre), dir = (fs::path(raiz) / slug).string();
    for (int i = 2; fs::exists(dir); i++) dir = (fs::path(raiz) / (slug + "-" + std::to_string(i))).string();
    c.carpeta = dir;
    for (int i = 0; i < N_CLASES_SRD; i++) c.clases.push_back(CLASES[i].nombre);
    if (preset == PRESET_WOW) {
        c.ambientacion = "World of Warcraft 5e";
        c.descripcion = "Azeroth según la conversión fan-made WoW 5e (DMShade). Razas y subrazas del manual con "
                        "sus mejoras y rasgos; clases de Azeroth. Reglas base del SRD 5.2.1.";
        static const Raza RAZAS_WOW[] = {
#include "datos_wow.inc"
        };
        for (auto& r : RAZAS_WOW) c.razas.push_back(r);
        c.clases = {"Alquimista", "Brujo", "Caballero de la muerte", "Cazador", "Chamán", "Druida", "Guerrero",
                    "Mago", "Manitas", "Monje", "Paladín", "Pícaro", "Sacerdote"};
    } else if (preset == PRESET_CLASICA) {
        c.ambientacion = "D&D clásico (SRD 5.2.1)";
        c.descripcion = "Fantasía heroica genérica con las especies y clases del documento de referencia.";
        const char* mapa[][2] = {{"Dracónido", "guerrero"}, {"Elfo", "elfo"},     {"Enano", "enano"},
                                 {"Gnomo", "gnomo"},        {"Goliat", "minotauro"}, {"Humano", "guerrero"},
                                 {"Mediano", "gnomo"},      {"Orco", "orco"},     {"Tiefling", "mago"}};
        for (auto& m : mapa) c.razas.push_back(DeEspecie(m[0], m[1]));
    } else if (preset == PRESET_FACCIONES) {
        c.ambientacion = "Mundo de facciones en guerra";
        c.descripcion = "Dos grandes facciones enfrentadas. Razas adaptadas con reglas del SRD 5.2.1; "
                        "el GM puede renombrarlas y ajustar sus rasgos.";
        c.razas.push_back(DeEspecie("Humano", "guerrero"));
        c.razas.push_back(DeEspecie("Enano", "enano"));
        c.razas.push_back(DeEspecie("Gnomo", "gnomo"));
        c.razas.push_back(DeEspecie("Elfo", "elfo"));
        c.razas.push_back(DeEspecie("Orco", "orco"));
        c.razas.push_back({"Trol", "Mediano", 9, 18, 0,
                           "Regeneración trol: como acción adicional gastas un dado de golpe y recuperas esos PG "
                           "(usos = bono por competencia, se recuperan tras descanso largo). Visión en la oscuridad 18 m.",
                           "trol"});
        c.razas.push_back({"Hombre-toro", "Mediano", 10.5f, 0, 0,
                           "Constitución poderosa (como goliat). Embestida: tras moverte 6 m en línea recta, "
                           "tu ataque cuerpo a cuerpo puede derribar (salvación de Fue, CD 8 + Fue + competencia).",
                           "minotauro"});
        c.razas.push_back({"No-muerto", "Mediano", 9, 18, 0,
                           "Resistencia al daño necrótico y de veneno, ventaja contra el estado envenenado. "
                           "No necesitas respirar ni comer. Visión en la oscuridad 18 m.",
                           "zombi"});
        c.razas.push_back({"Goblin", "Pequeño", 9, 18, 0,
                           "Huida veloz: destrabarte o esconderte como acción adicional. Ingenio mecánico: "
                           "competencia con herramientas de manitas. Visión en la oscuridad 18 m.",
                           "goblin"});
    } else {
        c.ambientacion = "Personalizada";
    }
    return c;
}

void Personaje::EquipoPorClase() {
    struct E { const char* clase; const char* arma; int armadura; bool escudo; const char* cabeza; bool capa; int color; };
    static const E T[] = {
        {"Bárbaro", "hacha", 0, false, "", false, 7},       {"Bardo", "daga", 2, false, "", true, 3},
        {"Brujo", "baston", 2, false, "capucha", true, 5},  {"Clérigo", "maza", 5, true, "", false, 6},
        {"Druida", "baston", 2, false, "", true, 2},        {"Explorador", "arco", 2, false, "capucha", true, 2},
        {"Guerrero", "espada", 10, true, "casco", false, 0}, {"Hechicero", "daga", 0, false, "", true, 3},
        {"Mago", "baston", 0, false, "sombrero", false, 1}, {"Monje", "", 0, false, "", false, 4},
        {"Paladín", "martillo", 12, true, "casco", true, 6}, {"Pícaro", "daga", 2, false, "capucha", true, 5},
        {"Alquimista", "daga", 2, false, "", false, 4},     {"Caballero de la muerte", "espada", 12, false, "casco", true, 5},
        {"Cazador", "arco", 3, false, "", true, 2},         {"Chamán", "maza", 5, true, "", false, 1},
        {"Manitas", "martillo", 2, false, "", false, 7},    {"Sacerdote", "baston", 0, false, "capucha", false, 6},
    };
    for (auto& e : T)
        if (clase == e.clase) {
            arma = e.arma;
            armadura = e.armadura;
            escudo = e.escudo;
            cabeza = e.cabeza;
            capa = e.capa;
            colorRopa = e.color;
            return;
        }
}
