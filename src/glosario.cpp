#include "glosario.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <vector>

#include "idioma.hpp"
#include "raylib.h"
#include "ui.hpp"

using namespace ui;
namespace fs = std::filesystem;

namespace glosario {

struct Entrada {
    std::string id, categoria, termino, texto;
    std::string clave;   // término + texto en minúsculas sin tildes, para buscar
};

static struct {
    std::string carpeta;
    Idioma cargado = (Idioma)-1;
    std::vector<Entrada> entradas;
    std::vector<std::string> categorias;
    bool visible = false;
    std::string busqueda;
    int categoria = 0;   // 0 = todas
    int elegida = -1;
    Scroll scrollLista, scrollTexto;
} G;

// minúsculas y sin tildes (para que "accion" encuentre "Acción")
static std::string Normalizar(const std::string& s) {
    std::string r;
    for (size_t i = 0; i < s.size(); i++) {
        unsigned char c = s[i];
        if (c == 0xC3 && i + 1 < s.size()) {
            unsigned char d = s[++i];
            const char* m = nullptr;
            switch (d | 0x20) {
                case 0xa1: case 0xa0: case 0xa4: m = "a"; break;
                case 0xa9: case 0xa8: case 0xab: m = "e"; break;
                case 0xad: case 0xac: case 0xaf: m = "i"; break;
                case 0xb3: case 0xb2: case 0xb6: m = "o"; break;
                case 0xba: case 0xb9: case 0xbc: m = "u"; break;
                case 0xb1: m = "n"; break;
            }
            if (m) r += m;
            continue;
        }
        r += (char)std::tolower(c);
    }
    return r;
}

static void Cargar() {
    G.cargado = IdiomaActual();
    G.entradas.clear();
    G.categorias = {tr("Todas")};
    std::ifstream f(fs::path(G.carpeta) / "glosario" / (std::string(CodigoIdioma()) + ".txt"), std::ios::binary);
    std::string l;
    Entrada* e = nullptr;
    auto Partir = [](const std::string& s, size_t& p) {
        size_t q = s.find('|', p);
        std::string t = s.substr(p, q == std::string::npos ? std::string::npos : q - p);
        p = q == std::string::npos ? s.size() : q + 1;
        size_t a = t.find_first_not_of(' '), b = t.find_last_not_of(' ');
        return a == std::string::npos ? std::string() : t.substr(a, b - a + 1);
    };
    while (std::getline(f, l)) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        if (!l.empty() && l[0] == '#') continue;
        if (!l.empty() && l[0] == '@') {
            G.entradas.push_back({});
            e = &G.entradas.back();
            size_t p = 1;
            e->id = Partir(l, p);
            e->categoria = Partir(l, p);
            e->termino = Partir(l, p);
            if (std::find(G.categorias.begin(), G.categorias.end(), e->categoria) == G.categorias.end())
                G.categorias.push_back(e->categoria);
            continue;
        }
        if (!e) continue;
        if (!e->texto.empty() || !l.empty()) e->texto += (e->texto.empty() ? "" : "\n") + l;
    }
    for (auto& x : G.entradas) {
        while (!x.texto.empty() && x.texto.back() == '\n') x.texto.pop_back();
        x.clave = Normalizar(x.termino) + "\n" + Normalizar(x.texto);
    }
    std::sort(G.entradas.begin(), G.entradas.end(),
              [](const Entrada& a, const Entrada& b) { return Normalizar(a.termino) < Normalizar(b.termino); });
    G.categoria = std::min(G.categoria, (int)G.categorias.size() - 1);
    G.elegida = -1;
}

void Iniciar(const std::string& carpetaAssets) { G.carpeta = carpetaAssets; }
void Alternar() { G.visible = !G.visible; }
bool Visible() { return G.visible; }

void Dibujar(float W, float H) {
    if (!G.visible) return;
    if (G.cargado != IdiomaActual()) Cargar();
    Rectangle r{W / 2 - 560, 70, 1120, H - 120};
    DrawRectangle(0, 0, (int)W, (int)H, Color{0, 0, 0, 120});
    Panel(r, Color{24, 26, 32, 252});
    RegistrarZona({0, 0, W, H});
    Texto(tr("Glosario de reglas"), r.x + 22, r.y + 16, 24, ORO, true);
    if (Boton({r.x + r.width - 46, r.y + 12, 34, 32}, "X") ||
        (IsKeyPressed(KEY_ESCAPE) && !EscribiendoTexto()))
        G.visible = false;

    float x = r.x + 20, y = r.y + 58;
    float lw = 380;
    Texto(tr("Buscar"), x, y + 10, 16, TENUE);
    std::string antes = G.busqueda;
    CampoTexto({x + 70, y, lw - 70, 38}, G.busqueda, 60);
    if (antes != G.busqueda) G.scrollLista = {};
    if (G.categorias.size() > 1) Selector({x + lw + 20, y, 340, 38}, G.categorias, G.categoria);
    y += 52;

    // filtrado
    std::string q = Normalizar(G.busqueda);
    std::vector<int> vis, porTermino;
    for (int i = 0; i < (int)G.entradas.size(); i++) {
        auto& e = G.entradas[i];
        if (G.categoria > 0 && e.categoria != G.categorias[G.categoria]) continue;
        if (q.empty()) {
            vis.push_back(i);
            continue;
        }
        size_t p = e.clave.find(q);
        if (p == std::string::npos) continue;
        // primero las que coinciden en el término, luego las que lo mencionan en el texto
        (p < Normalizar(e.termino).size() ? porTermino : vis).push_back(i);
    }
    vis.insert(vis.begin(), porTermino.begin(), porTermino.end());
    if (G.elegida < 0 && !vis.empty()) G.elegida = vis[0];
    if (!q.empty() && !vis.empty() && std::find(vis.begin(), vis.end(), G.elegida) == vis.end()) G.elegida = vis[0];

    Rectangle lista{x, y, lw, r.y + r.height - y - 20};
    DrawRectangleRec(lista, PANEL2);
    ComenzarScroll(lista, G.scrollLista);
    float yy = lista.y - ScrollY(G.scrollLista);
    for (int i : vis) {
        Rectangle f{lista.x + 4, yy + 2, lista.width - 8, 30};
        if (f.y + f.height > lista.y && f.y < lista.y + lista.height) {
            bool sel = i == G.elegida;
            bool enc = CheckCollisionPointRec(GetMousePosition(), f) && CheckCollisionPointRec(GetMousePosition(), lista);
            if (sel || enc) DrawRectangleRounded(f, 0.2f, 4, sel ? Color{70, 58, 30, 255} : Color{44, 46, 56, 255});
            Texto(G.entradas[i].termino, f.x + 10, f.y + 6, 16, sel ? ORO : TEXTO);
            if (enc && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                G.elegida = i;
                G.scrollTexto = {};
            }
        }
        yy += 32;
    }
    TerminarScroll(lista, G.scrollLista, vis.size() * 32.0f + 6);
    if (vis.empty())
        TextoCentrado(G.entradas.empty() ? tr("No se encontró el glosario") : tr("Sin resultados"), lista, 16, TENUE);

    Rectangle det{x + lw + 20, y, r.x + r.width - (x + lw + 40), lista.height};
    if (G.elegida >= 0 && G.elegida < (int)G.entradas.size()) {
        auto& e = G.entradas[G.elegida];
        Texto(e.termino, det.x, det.y, 26, TEXTO, true);
        Texto(e.categoria, det.x, det.y + 34, 15, ORO);
        Rectangle in{det.x, det.y + 64, det.width, det.height - 64};
        ComenzarScroll(in, G.scrollTexto);
        float h = TextoAjustado(e.texto, {in.x, in.y - ScrollY(G.scrollTexto), in.width - 14, 100000}, 18, TEXTO);
        TerminarScroll(in, G.scrollTexto, h + 10);
    }
}

}  // namespace glosario
