// Dados físicos sobre el tablero. El resultado lo decide siempre la lógica de reglas
// (reglas.cpp); el dado rueda, se asienta sobre una cara y muestra ese valor.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "escena.hpp"
#include "raylib.h"
#include "reglas.hpp"

namespace dados3d {

void Iniciar();
void Terminar();

// Lanza los dados de una tirada. alTerminar se ejecuta cuando todos se han detenido.
void Lanzar(const ResultadoTirada& r, Vector3 desde, Vector3 hacia, std::function<void()> alTerminar = nullptr);
void Actualizar(const Escena& e, float dt);
void Dibujar3D();
void DibujarValores(const Camera3D& cam);   // números sobre los dados (2D)
bool HayDadosRodando();
void Limpiar();

}  // namespace dados3d
