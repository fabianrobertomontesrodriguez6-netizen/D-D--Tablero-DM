// Glosario de reglas consultable en cualquier momento (F2). Lee assets/glosario/<es|en>.txt.
#pragma once
#include <string>

namespace glosario {
void Iniciar(const std::string& carpetaAssets);
void Alternar();
bool Visible();
void Dibujar(float W, float H);   // llamar al final del frame (encima de todo)
}
