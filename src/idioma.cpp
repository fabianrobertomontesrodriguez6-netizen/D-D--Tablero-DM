#include "idioma.hpp"

#include <filesystem>
#include <fstream>
#include <unordered_map>

static Idioma g_idioma = IDIOMA_ES;
static std::unordered_map<std::string, std::string> g_en;

// Formato de en.txt: bloques de dos líneas (español / inglés) separados por una línea vacía.
// Las líneas que empiezan por # son comentarios. "\n" dentro del texto = salto de línea.
static std::string Desescapar(std::string s) {
    std::string r;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == 'n') {
            r += '\n';
            i++;
        } else {
            r += s[i];
        }
    }
    return r;
}

void CargarIdiomas(const std::string& carpetaAssets) {
    g_en.clear();
    std::ifstream f(std::filesystem::path(carpetaAssets) / "idioma" / "en.txt", std::ios::binary);
    std::string a, b;
    while (std::getline(f, a)) {
        if (!a.empty() && a.back() == '\r') a.pop_back();
        if (a.empty() || a[0] == '#') continue;
        if (!std::getline(f, b)) break;
        if (!b.empty() && b.back() == '\r') b.pop_back();
        g_en[Desescapar(a)] = Desescapar(b);
    }
}

void FijarIdioma(Idioma i) { g_idioma = i; }
Idioma IdiomaActual() { return g_idioma; }
const char* CodigoIdioma() { return g_idioma == IDIOMA_EN ? "en" : "es"; }

std::string tr(const std::string& es) {
    if (g_idioma == IDIOMA_ES) return es;
    auto it = g_en.find(es);
    if (it != g_en.end()) return it->second;
    // sin traducción: se muestra el original (y se guarda para no buscarlo de nuevo)
    return g_en.emplace(es, es).first->second;
}
