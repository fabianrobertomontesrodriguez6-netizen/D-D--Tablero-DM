// Idioma de la interfaz: español (original) o inglés.
//   tr("texto en español")  -> traducción según el idioma activo (tabla assets/idioma/en.txt)
//   L("español", "English") -> para contenido escrito directamente en los dos idiomas
#pragma once
#include <string>

enum Idioma { IDIOMA_ES, IDIOMA_EN };

void CargarIdiomas(const std::string& carpetaAssets);
void FijarIdioma(Idioma i);
Idioma IdiomaActual();
const char* CodigoIdioma();  // "es" / "en"

std::string tr(const std::string& es);
inline std::string tr(const char* es) { return tr(std::string(es)); }
inline const char* L(const char* es, const char* en) { return IdiomaActual() == IDIOMA_EN ? en : es; }
