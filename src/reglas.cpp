#include "reglas.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>

const char* NOMBRE_CAR[N_CAR] = {"Fuerza", "Destreza", "Constitución", "Inteligencia", "Sabiduría", "Carisma"};
const char* ABREV_CAR[N_CAR] = {"Fue", "Des", "Con", "Int", "Sab", "Car"};

int Modificador(int p) { return (int)std::floor((p - 10) / 2.0); }
int BonoCompetencia(int nivel) { return 2 + (std::clamp(nivel, 1, 20) - 1) / 4; }

// Tabla "Avance de personaje" del SRD 5.2.1
static const int PX_NIVEL[20] = {0,     300,   900,    2700,   6500,   14000,  23000,
                                 34000, 48000, 64000,  85000,  100000, 120000, 140000,
                                 165000, 195000, 225000, 265000, 305000, 355000};
int PXParaNivel(int nivel) { return PX_NIVEL[std::clamp(nivel, 1, 20) - 1]; }
int NivelPorPX(int px) {
    int n = 1;
    while (n < 20 && px >= PX_NIVEL[n]) n++;
    return n;
}
std::string ConSigno(int v) { return (v >= 0 ? "+" : "") + std::to_string(v); }

// "Atributos básicos" de cada clase + "Conjunto estándar por clase" (Fue Des Con Int Sab Car)
const std::vector<Clase> CLASES = {
    {"Bárbaro",    12, FUE, {FUE, CON}, {15, 13, 14, 10, 12, 8},  false},
    {"Bardo",       8, CAR, {DES, CAR}, {8, 14, 12, 13, 10, 15},  true},
    {"Brujo",       8, CAR, {SAB, CAR}, {8, 14, 13, 12, 10, 15},  true},
    {"Clérigo",     8, SAB, {SAB, CAR}, {14, 8, 13, 10, 15, 12},  true},
    {"Druida",      8, SAB, {INT, SAB}, {8, 12, 14, 13, 15, 10},  true},
    {"Explorador", 10, DES, {FUE, DES}, {12, 15, 13, 8, 14, 10},  true},
    {"Guerrero",   10, FUE, {FUE, CON}, {15, 14, 13, 8, 10, 12},  false},
    {"Hechicero",   6, CAR, {CON, CAR}, {10, 13, 14, 8, 12, 15},  true},
    {"Mago",        6, INT, {INT, SAB}, {8, 12, 13, 15, 14, 10},  true},
    {"Monje",       8, DES, {FUE, DES}, {12, 15, 13, 10, 14, 8},  false},
    {"Paladín",    10, FUE, {SAB, CAR}, {15, 10, 13, 8, 12, 14},  true},
    {"Pícaro",      8, DES, {DES, INT}, {12, 15, 13, 14, 10, 8},  false},
    // clases propias del mundo WoW 5e (manual de DMShade)
    {"Alquimista",              8, INT, {INT, CON}, {8, 13, 14, 15, 12, 10}, true},
    {"Caballero de la muerte", 10, FUE, {FUE, SAB}, {15, 10, 14, 8, 13, 12}, true},
    {"Cazador",                10, DES, {FUE, DES}, {12, 15, 13, 8, 14, 10}, true},
    {"Chamán",                  8, SAB, {CON, CAR}, {12, 10, 14, 8, 15, 13}, true},
    {"Manitas",                 8, INT, {DES, INT}, {10, 14, 13, 15, 12, 8}, false},
    {"Sacerdote",               8, SAB, {SAB, CAR}, {8, 12, 13, 10, 15, 14}, true},
};
const int N_CLASES_SRD = 12;

const Clase* BuscarClase(const std::string& n) {
    for (auto& c : CLASES)
        if (n == c.nombre) return &c;
    return nullptr;
}

const std::vector<Especie> ESPECIES_SRD = {
    {"Dracónido", "Mediano", 9, 18, 0,
     "Linaje dracónico, Ataque de aliento, Resistencia al daño, Vuelo dracónico (nivel 5), Visión en la oscuridad 18 m."},
    {"Elfo", "Mediano", 9, 18, 0,
     "Linaje élfico (alto elfo, drow o elfo de los bosques), Linaje feérico, Sentidos agudos, Trance, Visión en la oscuridad 18 m."},
    {"Enano", "Mediano", 9, 36, 1,
     "Afinidad con la piedra, Aguante enano (+1 PG por nivel), Resistencia enana (veneno), Visión en la oscuridad 36 m."},
    {"Gnomo", "Pequeño", 9, 18, 0,
     "Astucia gnoma (ventaja en salvaciones de Int, Sab y Car), Linaje gnomo, Visión en la oscuridad 18 m."},
    {"Goliat", "Mediano", 10.5f, 0, 0,
     "Constitución poderosa, Forma grande (nivel 5), Linaje gigante."},
    {"Humano", "Mediano o Pequeño", 9, 0, 0, "Diestro (1 habilidad), Ingenioso (inspiración heroica), Versátil (dote de origen)."},
    {"Mediano", "Pequeño", 9, 0, 0, "Agilidad de mediano, Fortuna (repite los 1 en d20), Sigiloso por naturaleza, Valiente."},
    {"Orco", "Mediano", 9, 36, 0, "Aguante incansable, Descarga de adrenalina, Visión en la oscuridad 36 m."},
    {"Tiefling", "Mediano o Pequeño", 9, 18, 0,
     "Legado infernal, Presencia sobrenatural (taumaturgia), Visión en la oscuridad 18 m."},
};

// Trasfondos del SRD 5.2.1
const std::vector<Trasfondo> TRASFONDOS = {
    {"Acólito",  {INT, SAB, CAR}, "Iniciado en la magia (clérigo)"},
    {"Criminal", {DES, CON, INT}, "Alerta"},
    {"Sabio",    {CON, INT, SAB}, "Iniciado en la magia (mago)"},
    {"Soldado",  {FUE, DES, CON}, "Atacante salvaje"},
};

const std::vector<Habilidad> HABILIDADES = {
    {"Acrobacias", DES},       {"Atletismo", FUE},     {"Conocimiento arcano", INT},
    {"Engaño", CAR},           {"Historia", INT},      {"Interpretación", CAR},
    {"Intimidación", CAR},     {"Investigación", INT}, {"Juego de manos", DES},
    {"Medicina", SAB},         {"Naturaleza", INT},    {"Percepción", SAB},
    {"Perspicacia", SAB},      {"Persuasión", CAR},    {"Religión", INT},
    {"Sigilo", DES},           {"Supervivencia", SAB}, {"Trato con animales", SAB},
};

// Tabla "Armaduras" del SRD 5.2.1
const std::vector<Armadura> ARMADURAS = {
    {"Sin armadura", 10, -1},
    {"Acolchada", 11, -1},       {"De cuero", 11, -1},        {"De cuero tachonado", 12, -1},
    {"De pieles", 12, 2},        {"Camisa de malla", 13, 2},  {"Cota de escamas", 14, 2},
    {"Coraza", 14, 2},           {"Media armadura", 15, 2},   {"Cota guarnecida", 14, 0},
    {"Cota de malla", 16, 0},    {"Armadura de bandas", 17, 0}, {"Armadura de placas", 18, 0},
};

const char* NOMBRE_ESTADO[N_ESTADO] = {"Agarrado",   "Apresado",    "Asustado",     "Aturdido",  "Cegado",
                                       "Derribado",  "Ensordecido", "Envenenado",   "Hechizado", "Incapacitado",
                                       "Inconsciente", "Invisible", "Paralizado",   "Petrificado"};

std::mt19937& Rng() {
    static std::mt19937 rng{std::random_device{}()};
    return rng;
}

int Tirar(int caras) {
    if (caras < 1) return 0;
    return std::uniform_int_distribution<int>(1, caras)(Rng());
}

ResultadoTirada TirarExpresion(const std::string& exprIn, Ventaja v) {
    ResultadoTirada r;
    std::string e;
    for (char c : exprIn)
        if (!std::isspace((unsigned char)c)) e += (char)std::tolower((unsigned char)c);
    if (e.empty()) return r;
    size_t i = 0;
    int total = 0;
    bool primerD20 = true;
    std::string det;
    while (i < e.size()) {
        int signo = 1;
        if (e[i] == '+' || e[i] == '-') {
            signo = e[i] == '-' ? -1 : 1;
            i++;
        }
        long n = 0;
        bool hayN = false;
        while (i < e.size() && std::isdigit((unsigned char)e[i])) {
            n = n * 10 + (e[i] - '0');
            hayN = true;
            i++;
            if (n > 100000) return r;
        }
        if (i < e.size() && e[i] == 'd') {
            i++;
            long caras = 0;
            bool hayC = false;
            while (i < e.size() && std::isdigit((unsigned char)e[i])) {
                caras = caras * 10 + (e[i] - '0');
                hayC = true;
                i++;
                if (caras > 1000) return r;
            }
            if (!hayC || caras < 2) return r;
            if (!hayN) n = 1;
            if (n < 1 || n > 100) return r;
            det += signo < 0 ? " -[" : (det.empty() ? "[" : " +[");
            for (int k = 0; k < n; k++) {
                int t = Tirar((int)caras);
                if (caras == 20 && primerD20 && v != NORMAL) {
                    int t2 = Tirar(20);
                    int elegido = v == CON_VENTAJA ? std::max(t, t2) : std::min(t, t2);
                    r.dados.push_back({20, t, t != elegido});
                    r.dados.push_back({20, t2, t == elegido});
                    det += std::to_string(t) + "|" + std::to_string(t2) + "→" + std::to_string(elegido);
                    t = elegido;
                } else {
                    det += std::to_string(t);
                    r.dados.push_back({(int)caras, t, false});
                }
                if (caras == 20 && primerD20) {
                    r.natural20 = t == 20;
                    r.natural1 = t == 1;
                    primerD20 = false;
                }
                total += signo * t;
                if (k + 1 < n) det += ",";
            }
            det += "]";
        } else if (hayN) {
            total += signo * (int)n;
            det += (signo < 0 ? " -" : (det.empty() ? "" : " +")) + std::to_string(n);
        } else {
            return r;
        }
    }
    r.valida = true;
    r.total = total;
    r.detalle = det + " = " + std::to_string(total);
    return r;
}
