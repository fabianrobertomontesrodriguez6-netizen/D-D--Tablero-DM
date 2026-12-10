// Aventuras prefabricadas: campaña + escenarios con mapa, enemigos, notas del DM y personajes pregenerados.
// "Llegar y jugar": el GM elige una, lee el resumen y abre el primer escenario.
// Los textos se crean en el idioma activo al generar la aventura (después son datos editables de la campaña).
#pragma once
#include <string>
#include <vector>

struct InfoAventura {
    std::string nombre;
    std::string mundo;      // "D&D clásico", "WoW 5e"...
    std::string niveles;    // "Nivel 1 · 1 sesión"
    std::string resumen;    // de qué trata (para el DM)
};

std::vector<InfoAventura> Aventuras();   // en el idioma activo
// Crea la campaña en disco (con escenarios y pregenerados). Devuelve la carpeta o "" si falla.
std::string CrearAventura(const std::string& raizCampanas, int indice);
