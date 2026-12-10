// Retratos de personaje (PNG / JPG / JPEG). Se guardan en <base>/retratos/<uid>.<ext>,
// así que todas las copias del mismo personaje (en cualquier campaña) comparten la imagen.
#pragma once
#include <string>

#include "raylib.h"

namespace retratos {

void Iniciar(const std::string& carpeta);
void Terminar();
// Copia la imagen al almacén del personaje. Devuelve "" si todo fue bien o el error.
std::string Importar(const std::string& uid, const std::string& rutaOrigen);
void Quitar(const std::string& uid);
bool Tiene(const std::string& uid);
// Dibuja el retrato recortado para llenar r; sin retrato, un medallón con la inicial.
void Dibujar(const std::string& uid, Rectangle r, const std::string& nombre, float redondeo = 0.12f);

}  // namespace retratos
