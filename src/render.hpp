// Render 3D: shader low-poly, modelos glTF y dibujo del tablero.
#pragma once
#include <map>
#include <string>

#include "escena.hpp"
#include "raylib.h"

struct ModeloCargado {
    Model modelo{};
    bool ok = false;
    float radio = 0.4f;   // radio horizontal (para selección)
    float altura = 1.0f;
    int tamNativo = 1;    // casillas que ocupa el modelo a escala 1
};

namespace render {

void Iniciar(const std::string& carpetaModelos);
void Terminar();
const ModeloCargado* Modelo(const std::string& id);

Color ColorTerreno(int t);
Color ColorBando(int b);
bool TerrenoDificil(int t);

// Llamar antes de dibujar en 3D cada frame
void PrepararFrame(const Camera3D& cam);

struct OpcionesDibujo {
    bool vistaJugadores = false;
    int seleccion = -1;
    int arrastrando = -1;       // pieza levantada (se dibuja tenue en su sitio)
    int turnoActual = -1;       // pieza a la que le toca en combate
    bool cuadricula = true;
};
void DibujarTablero(const Escena& e, const OpcionesDibujo& op);
void DibujarPieza(const Escena& e, const Pieza& p, Color tinte, bool seleccionada, bool turno, float elevacion = 0);
// Posición en el mundo del centro de la base de una pieza en la casilla (x,z)
Vector3 PosicionPieza(const Escena& e, const Pieza& p, int x, int z);
float AlturaPieza(const Pieza& p);   // alto del modelo a escala
BoundingBox CajaPieza(const Escena& e, const Pieza& p);

// Carga un .glb suelto (no del catálogo) con el shader low-poly. Liberar con UnloadModel.
Model CargarModeloSuelto(const std::string& ruta);
Model ModeloDesdeMalla(Mesh m);   // modelo con el shader low-poly
void Cubo(Vector3 centro, Vector3 tam, Color c);   // cubo iluminado

}  // namespace render
