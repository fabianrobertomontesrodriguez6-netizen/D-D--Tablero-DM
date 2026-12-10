// Datos del tablero: celdas, piezas, catálogo de modelos, guardado y carga.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

enum Terreno : uint8_t { HIERBA, TIERRA, PIEDRA, ARENA, AGUA, LAVA, NIEVE, MADERA, N_TERRENO };
extern const char* NOMBRE_TERRENO[N_TERRENO];

enum Bando : uint8_t { BANDO_A, BANDO_B, BANDO_C, NEUTRAL, N_BANDO };

constexpr float ALTO_NIVEL = 0.25f;  // altura de un nivel de elevación (en casillas)
constexpr int ALTURA_MAX = 12;

struct Celda {
    uint8_t terreno = HIERBA;
    int8_t altura = 0;  // 0..ALTURA_MAX
};

struct Pieza {
    std::string modelo;  // id del catálogo (= nombre del .glb sin extensión)
    std::string nombre;
    int x = 0, z = 0;    // casilla (esquina con menor x,z si ocupa más de 1)
    int rot = 0;         // 0..3 (x 90 grados)
    int tam = 1;         // casillas por lado
    uint8_t bando = NEUTRAL;
    int pv = 0, pvMax = 0;
    int ca = 10;
    bool oculta = false; // solo la ve el GM
    std::string pjId;    // si no está vacío, la ficha representa a un personaje de la campaña
    int ini = 0;         // bonificador de iniciativa (monstruos)
    float velocidad = 9; // metros por turno
    unsigned estados = 0;// bits de Estado (reglas.hpp)
    int uid = 0;         // identificador en memoria (no se guarda)
};

struct InfoModelo {
    std::string id;
    std::string nombre;
    bool ficha;   // true = criatura/personaje, false = decorado
    int tam;
    int pv, ca;
    uint8_t bando;
    int ini = 0;
    float velocidad = 9;
};

// Catálogo: los modelos incluidos + cualquier .glb extra en assets/modelos/
std::vector<InfoModelo>& Catalogo();
void CargarCatalogo(const std::string& carpetaModelos);
const InfoModelo* BuscarModelo(const std::string& id);

struct Escena {
    int ancho = 24, alto = 18;
    std::vector<Celda> celdas;
    std::vector<Pieza> piezas;
    std::string nombreBando[N_BANDO] = {"Jugadores", "Enemigos", "Aliados", "Neutral"};
    std::string notas;   // notas del DM para este escenario (solo las ve el GM)

    void Redimensionar(int w, int h);
    Celda& At(int x, int z) { return celdas[z * ancho + x]; }
    const Celda& At(int x, int z) const { return celdas[z * ancho + x]; }
    bool Dentro(int x, int z) const { return x >= 0 && z >= 0 && x < ancho && z < alto; }
    float AlturaCelda(int x, int z) const;               // altura del suelo de una celda
    float AlturaSuelo(int x, int z, int tam = 1) const;  // máximo bajo una pieza

    bool Guardar(const std::string& ruta) const;
    bool Cargar(const std::string& ruta);
    void EjemploInicial();
    // ayudas para construir mapas
    void Rellenar(int x0, int z0, int x1, int z1, uint8_t terreno, int altura = -1);
    Pieza& Poner(const std::string& modelo, int x, int z, int rot = 0, const std::string& nombre = "",
                 int bando = -1, bool oculta = false);
};
