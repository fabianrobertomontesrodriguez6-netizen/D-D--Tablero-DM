// Reglas de D&D 5ª edición (revisión 2024) según el SRD 5.2.1 (CC-BY-4.0).
// Todas las distancias en metros, como en el SRD en español: 1 casilla = 1,5 m.
#pragma once
#include <random>
#include <string>
#include <vector>

constexpr float METROS_CASILLA = 1.5f;

enum Car { FUE, DES, CON, INT, SAB, CAR, N_CAR };
extern const char* NOMBRE_CAR[N_CAR];
extern const char* ABREV_CAR[N_CAR];

int Modificador(int puntuacion);              // (p - 10) / 2 redondeado hacia abajo
int BonoCompetencia(int nivel);               // +2 (1-4) ... +6 (17-20)
int PXParaNivel(int nivel);                   // PX mínimos para alcanzar el nivel
int NivelPorPX(int px);
std::string ConSigno(int v);

// ------------------------------------------------------------------- clases
struct Clase {
    const char* nombre;
    int dadoGolpe;             // 6, 8, 10 o 12
    Car principal;
    Car salvaciones[2];
    int estandar[N_CAR];       // "Conjunto estándar por clase"
    bool lanzador;
};
extern const std::vector<Clase> CLASES;
extern const int N_CLASES_SRD;   // las primeras N son las del SRD; el resto, de mundos concretos
const Clase* BuscarClase(const std::string& nombre);

// ---------------------------------------------------------------- especies
struct Especie {
    const char* nombre;
    const char* tamano;
    float velocidad;           // metros
    float vision;              // visión en la oscuridad (m), 0 = no
    int pvExtraPorNivel;       // Aguante enano
    const char* rasgos;
};
extern const std::vector<Especie> ESPECIES_SRD;

// --------------------------------------------------------------- trasfondos
struct Trasfondo {
    const char* nombre;
    Car caracteristicas[3];    // +2/+1 o +1/+1/+1 entre estas tres
    const char* dote;
};
extern const std::vector<Trasfondo> TRASFONDOS;

// ------------------------------------------------------------- habilidades
struct Habilidad {
    const char* nombre;
    Car car;
};
extern const std::vector<Habilidad> HABILIDADES;  // 18

// ---------------------------------------------------------------- armaduras
struct Armadura {
    const char* nombre;
    int base;
    int maxDes;                // -1 = sin límite, 0 = no suma Des
};
extern const std::vector<Armadura> ARMADURAS;

// ------------------------------------------------------------------ estados
enum Estado {
    E_AGARRADO, E_APRESADO, E_ASUSTADO, E_ATURDIDO, E_CEGADO, E_DERRIBADO, E_ENSORDECIDO,
    E_ENVENENADO, E_HECHIZADO, E_INCAPACITADO, E_INCONSCIENTE, E_INVISIBLE, E_PARALIZADO,
    E_PETRIFICADO, N_ESTADO
};
extern const char* NOMBRE_ESTADO[N_ESTADO];
constexpr int CANSANCIO_MAX = 6;  // 6 niveles de cansancio = muerte

// --------------------------------------------------------------------- dados
struct DadoTirado {
    int caras;
    int valor;
    bool descartado;   // el d20 que no cuenta con ventaja/desventaja
};

struct ResultadoTirada {
    std::vector<DadoTirado> dados;
    bool valida = false;
    int total = 0;
    std::string detalle;       // "1d20+5: [17] +5 = 22"
    bool natural20 = false, natural1 = false;
};
enum Ventaja { NORMAL, CON_VENTAJA, CON_DESVENTAJA };

std::mt19937& Rng();
int Tirar(int caras);
// Expresiones tipo "d20", "2d6+3", "1d8+1d6-1". Con ventaja/desventaja el primer d20 se tira dos veces.
ResultadoTirada TirarExpresion(const std::string& expr, Ventaja v = NORMAL);

// Coste de movimiento: terreno difícil cuesta el doble (SRD: "Terreno difícil").
