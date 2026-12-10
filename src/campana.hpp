// Campañas, razas y personajes jugadores.
//
// Reglas de la mesa:
//  - Cada campaña define qué razas y clases existen en su mundo.
//  - Un personaje pertenece a una campaña. Llevarlo a otra campaña crea una COPIA que:
//      * empieza en el nivel inicial de la campaña destino (por defecto 1), con sus PX,
//      * pierde las mejoras de característica ganadas subiendo de nivel,
//      * solo se permite si su raza (y su clase) existen en la campaña destino.
#pragma once
#include <string>
#include <vector>

#include "reglas.hpp"

// Tamaño ("Mediano", "Grande"...) traducido para mostrarlo. Usa claves "Tamaño <x>" para no chocar
// con la especie "Mediano" (halfling).
std::string NombreTamano(const std::string& tamano);

struct Raza {
    std::string nombre;
    std::string tamano = "Mediano";
    float velocidad = 9;       // m
    float vision = 0;          // m de visión en la oscuridad
    int pvExtraPorNivel = 0;
    std::string rasgos;
    std::string modelo = "guerrero";  // modelo 3D por defecto para su ficha
};

struct Personaje {
    std::string id;            // único dentro de la campaña
    std::string uid;           // identidad global: igual en todas las copias del mismo personaje
    std::vector<std::string> historial;  // campañas a las que ha asistido (nombres)
    std::string nombre = "Nuevo personaje";
    std::string jugador;
    std::string raza;
    std::string clase = "Guerrero";
    std::string trasfondo = "Soldado";
    std::string modelo = "guerrero";
    int nivel = 1;
    int px = 0;
    int base[N_CAR] = {15, 14, 13, 8, 10, 12};   // puntuaciones al crear (conjunto estándar + trasfondo)
    int mejoras[N_CAR] = {0, 0, 0, 0, 0, 0};     // mejoras ganadas al subir de nivel
    int puntosMejoraPendientes = 0;
    int armadura = 0;          // índice en ARMADURAS
    bool escudo = false;
    int caManual = 0;          // 0 = calcular
    // aspecto de la figura 3D
    char sexo = 'm';           // 'm' / 'f'
    std::string arma;          // espada, hacha, maza, daga, martillo, lanza, baston, arco ("" = sin arma)
    std::string cabeza;        // casco, capucha, sombrero, corona ("" = nada)
    bool capa = false;
    int colorRopa = 0;         // índice de la paleta de tela
    unsigned habilidades = 0;  // bits sobre HABILIDADES
    int pvActual = -1;         // -1 = al máximo
    int pvTemporales = 0;
    int cansancio = 0;
    int salvMuerteExitos = 0, salvMuerteFallos = 0;
    std::string notas;
    std::string campanaOrigen; // campaña donde se creó la versión original

    int Puntuacion(Car c) const;
    int Mod(Car c) const { return Modificador(Puntuacion(c)); }
    int PVMax(const Raza* r) const;
    int CA() const;
    int Iniciativa() const { return Mod(DES); }
    int Competencia() const { return BonoCompetencia(nivel); }
    int Salvacion(Car c) const;
    int BonoHabilidad(int h) const;
    int PercepcionPasiva() const { return 10 + BonoHabilidad(11); }
    float Velocidad(const Raza* r) const;
    void SubirNivel(const Raza* r);
    void AplicarConjuntoEstandar();
    void EquipoPorClase();     // arma, armadura y escudo típicos de su clase
};

struct Campana {
    std::string carpeta;       // ruta en disco (campanas/<slug>)
    std::string nombre = "Nueva campaña";
    std::string ambientacion;
    std::string descripcion;
    int nivelInicial = 1;
    std::vector<Raza> razas;
    std::vector<std::string> clases;   // clases permitidas
    std::vector<Personaje> personajes;

    const Raza* BuscarRaza(const std::string& nombre) const;
    bool ClasePermitida(const std::string& c) const;
    Personaje* BuscarPJ(const std::string& id);
    std::string NuevoId() const;
    std::vector<std::string> Escenarios() const;   // nombres de escenarios (.dnd)
    std::string RutaEscenario(const std::string& nombre) const;

    bool Guardar() const;
    bool Cargar(const std::string& carpeta);

    // Comprueba si un personaje de otra campaña puede entrar aquí. Devuelve "" si sí, o el motivo.
    std::string MotivoRechazo(const Personaje& pj) const;
    bool Contiene(const std::string& uid) const;
    // Crea la copia adaptada (nivel inicial, sin mejoras, PV al máximo). Requiere MotivoRechazo == "".
    Personaje Adaptar(const Personaje& pj) const;
};

std::string NuevoUidGlobal();
void AnotarHistorial(Personaje& p, const std::string& campana);

enum PresetCampana { PRESET_CLASICA, PRESET_FACCIONES, PRESET_VACIA, PRESET_WOW };
Campana CrearCampana(const std::string& raizCampanas, const std::string& nombre, PresetCampana preset);
std::vector<std::string> ListarCampanas(const std::string& raizCampanas);  // carpetas
std::string Slug(const std::string& s);
