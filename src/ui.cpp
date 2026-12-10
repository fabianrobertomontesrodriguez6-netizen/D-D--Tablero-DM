#include "ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ui {

static Font g_fuente, g_negrita;
static std::vector<Rectangle> g_zonas, g_zonasPrev;
static void* g_campoActivo = nullptr;
static bool g_campoVisto = false;
static Rectangle g_recorte{0, 0, 0, 0};
static bool g_hayRecorte = false;

struct AvisoT {
    std::string msg;
    Color c;
    float t;
};
static std::vector<AvisoT> g_avisos;

static std::vector<int> Codepoints() {
    std::vector<int> v;
    for (int c = 32; c < 127; c++) v.push_back(c);
    // Latin-1 suplementario (á, é, ñ, ü, ¿, ¡, º, ª...)
    for (int c = 0xA0; c <= 0xFF; c++) v.push_back(c);
    const int extra[] = {0x2014, 0x2013, 0x2026, 0x2192, 0x2190, 0x2191, 0x2193, 0x2022, 0x00B7,
                         0x2605, 0x2694, 0x25CF, 0x25CB, 0x26A0, 0x2665, 0x2713, 0x2717, 0x25B2, 0x25BC, 0x25C0, 0x25B6, 0x2212};
    for (int c : extra) v.push_back(c);
    return v;
}

void Iniciar(const std::string& f1, const std::string& f2) {
    auto cps = Codepoints();
    g_fuente = LoadFontEx(f1.c_str(), 40, cps.data(), (int)cps.size());
    g_negrita = LoadFontEx(f2.c_str(), 40, cps.data(), (int)cps.size());
    if (g_fuente.texture.id == 0) g_fuente = GetFontDefault();
    if (g_negrita.texture.id == 0) g_negrita = g_fuente;
    SetTextureFilter(g_fuente.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(g_negrita.texture, TEXTURE_FILTER_BILINEAR);
}

void Terminar() {
    if (g_fuente.texture.id != GetFontDefault().texture.id) UnloadFont(g_fuente);
    if (g_negrita.texture.id != g_fuente.texture.id) UnloadFont(g_negrita);
}

void ComenzarFrame() {
    g_zonasPrev.swap(g_zonas);
    g_zonas.clear();
    if (!g_campoVisto) g_campoActivo = nullptr;  // el campo activo ya no se dibuja
    g_campoVisto = false;
}

bool RatonEnUI() {
    Vector2 m = GetMousePosition();
    for (auto& r : g_zonasPrev)
        if (CheckCollisionPointRec(m, r)) return true;
    return false;
}
bool EscribiendoTexto() { return g_campoActivo != nullptr; }
void RegistrarZona(Rectangle r) { g_zonas.push_back(r); }

Font& Fuente(bool n) { return n ? g_negrita : g_fuente; }

void Texto(const std::string& s, float x, float y, float tam, Color c, bool n) {
    DrawTextEx(Fuente(n), s.c_str(), {std::round(x), std::round(y)}, tam, 0, c);
}
float AnchoTexto(const std::string& s, float tam, bool n) { return MeasureTextEx(Fuente(n), s.c_str(), tam, 0).x; }
void TextoCentrado(const std::string& s, Rectangle r, float tam, Color c, bool n) {
    Vector2 m = MeasureTextEx(Fuente(n), s.c_str(), tam, 0);
    Texto(s, r.x + (r.width - m.x) / 2, r.y + (r.height - m.y) / 2, tam, c, n);
}

float TextoAjustado(const std::string& s, Rectangle r, float tam, Color c) {
    float y = r.y, lh = tam * 1.2f;
    std::string linea, palabra;
    auto volcar = [&]() {
        Texto(linea, r.x, y, tam, c);
        y += lh;
        linea.clear();
    };
    for (size_t i = 0; i <= s.size(); i++) {
        char ch = i < s.size() ? s[i] : '\n';
        if (ch == ' ' || ch == '\n') {
            std::string prueba = linea.empty() ? palabra : linea + " " + palabra;
            if (AnchoTexto(prueba, tam) > r.width && !linea.empty()) {
                volcar();
                linea = palabra;
            } else {
                linea = prueba;
            }
            palabra.clear();
            if (ch == '\n') volcar();
        } else {
            palabra += ch;
        }
    }
    return y - r.y;
}

static bool Visible(Vector2 m) { return !g_hayRecorte || CheckCollisionPointRec(m, g_recorte); }
static bool Hover(Rectangle r) {
    Vector2 m = GetMousePosition();
    return CheckCollisionPointRec(m, r) && Visible(m);
}

void Panel(Rectangle r, Color c) {
    DrawRectangleRounded(r, 0.02f, 4, c);
    DrawRectangleRoundedLinesEx(r, 0.02f, 4, 1, BORDE);
    RegistrarZona(r);
}

bool Boton(Rectangle r, const std::string& t, bool activo, Color acento, bool habilitado) {
    bool h = habilitado && Hover(r);
    Color bg = activo ? acento : (h ? HOVER : PANEL2);
    if (!habilitado) bg = Color{34, 36, 44, 255};
    DrawRectangleRounded(r, 0.3f, 6, bg);
    if (h && !activo) DrawRectangleRoundedLinesEx(r, 0.3f, 6, 1, acento);
    Color tc = activo ? Color{25, 22, 18, 255} : (habilitado ? TEXTO : TENUE);
    float tam = std::min(18.0f, r.height * 0.62f);
    while (tam > 11 && AnchoTexto(t, tam) > r.width - 8) tam -= 1;
    TextoCentrado(t, r, tam, tc, activo);
    return h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

bool BotonPeligro(Rectangle r, const std::string& t) { return Boton(r, t, false, ROJO); }

bool Casilla(Rectangle r, const std::string& t, bool& v) {
    Rectangle caja{r.x, r.y + (r.height - 18) / 2, 18, 18};
    bool h = Hover(r);
    DrawRectangleRounded(caja, 0.25f, 4, v ? ORO : (h ? HOVER : PANEL2));
    DrawRectangleRoundedLinesEx(caja, 0.25f, 4, 1, BORDE);
    if (v) TextoCentrado("✓", caja, 16, Color{25, 22, 18, 255}, true);
    Texto(t, r.x + 26, r.y + (r.height - 17) / 2, 16, TEXTO);
    if (h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        v = !v;
        return true;
    }
    return false;
}

static void BorrarUltimoUTF8(std::string& s) {
    if (s.empty()) return;
    size_t i = s.size() - 1;
    while (i > 0 && (((unsigned char)s[i]) & 0xC0) == 0x80) i--;
    s.erase(i);
}

bool CampoTexto(Rectangle r, std::string& s, int maxBytes, bool multilinea) {
    void* id = &s;
    bool h = Hover(r);
    bool activo = g_campoActivo == id;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (h) g_campoActivo = id;
        else if (activo) g_campoActivo = nullptr;
        activo = g_campoActivo == id;
    }
    bool terminado = false;
    if (activo) {
        g_campoVisto = true;
        int cp;
        while ((cp = GetCharPressed()) > 0) {
            int n = 0;
            const char* u = CodepointToUTF8(cp, &n);
            if ((int)s.size() + n <= maxBytes) s.append(u, n);
        }
        if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) BorrarUltimoUTF8(s);
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
            if (multilinea && (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT))) {
                if ((int)s.size() < maxBytes) s += '\n';
            } else {
                g_campoActivo = nullptr;
                terminado = true;
            }
        }
        if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_TAB)) g_campoActivo = nullptr;
    }
    DrawRectangleRounded(r, 0.15f, 4, activo ? Color{18, 19, 24, 255} : Color{26, 28, 35, 255});
    DrawRectangleRoundedLinesEx(r, 0.15f, 4, 1, activo ? ORO : (h ? TENUE : BORDE));
    BeginScissorMode((int)r.x + 2, (int)r.y, (int)r.width - 4, (int)r.height);
    float tam = multilinea ? 16 : std::min(18.0f, r.height * 0.6f);
    bool cursor = activo && std::fmod(GetTime(), 1.0) < 0.55;
    if (multilinea) {
        float hUsada = TextoAjustado(s + (cursor ? "|" : ""), {r.x + 6, r.y + 5, r.width - 12, r.height}, tam);
        (void)hUsada;
    } else {
        float w = AnchoTexto(s, tam);
        float x = r.x + 6;
        if (w > r.width - 16) x -= w - (r.width - 16);
        Texto(s, x, r.y + (r.height - tam) / 2 - 1, tam);
        if (cursor) DrawRectangle((int)(x + w + 1), (int)(r.y + 5), 2, (int)(r.height - 10), ORO);
    }
    EndScissorMode();
    if (g_hayRecorte) BeginScissorMode((int)g_recorte.x, (int)g_recorte.y, (int)g_recorte.width, (int)g_recorte.height);
    return terminado;
}

bool Numero(Rectangle r, int& v, int min, int max, int paso) {
    float b = r.height;
    bool cambio = false;
    int mult = (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) ? 5 : 1;
    if (Boton({r.x, r.y, b, r.height}, "−")) { v = std::max(min, v - paso * mult); cambio = true; }
    if (Boton({r.x + r.width - b, r.y, b, r.height}, "+")) { v = std::min(max, v + paso * mult); cambio = true; }
    Rectangle c{r.x + b + 2, r.y, r.width - 2 * b - 4, r.height};
    DrawRectangleRounded(c, 0.15f, 4, Color{26, 28, 35, 255});
    TextoCentrado(std::to_string(v), c, std::min(18.0f, r.height * 0.62f), TEXTO, true);
    // rueda del ratón sobre el número
    if (Hover(c)) {
        float w = GetMouseWheelMove();
        if (w != 0) { v = std::clamp(v + (w > 0 ? paso : -paso) * mult, min, max); cambio = true; }
    }
    return cambio;
}

bool NumeroF(Rectangle r, float& v, float min, float max, float paso) {
    float b = r.height;
    bool cambio = false;
    if (Boton({r.x, r.y, b, r.height}, "−")) { v = std::max(min, v - paso); cambio = true; }
    if (Boton({r.x + r.width - b, r.y, b, r.height}, "+")) { v = std::min(max, v + paso); cambio = true; }
    Rectangle c{r.x + b + 2, r.y, r.width - 2 * b - 4, r.height};
    DrawRectangleRounded(c, 0.15f, 4, Color{26, 28, 35, 255});
    char buf[32];
    snprintf(buf, sizeof buf, (std::fmod(v, 1.0f) == 0) ? "%.0f" : "%.1f", v);
    std::string t = buf;
    for (auto& ch : t) if (ch == '.') ch = ',';
    TextoCentrado(t, c, std::min(18.0f, r.height * 0.62f), TEXTO, true);
    return cambio;
}

bool Selector(Rectangle r, const std::vector<std::string>& op, int& idx) {
    if (op.empty()) return false;
    float b = r.height;
    bool cambio = false;
    int n = (int)op.size();
    if (Boton({r.x, r.y, b, r.height}, "◀")) { idx = (idx - 1 + n) % n; cambio = true; }
    if (Boton({r.x + r.width - b, r.y, b, r.height}, "▶")) { idx = (idx + 1) % n; cambio = true; }
    idx = std::clamp(idx, 0, n - 1);
    Rectangle c{r.x + b + 2, r.y, r.width - 2 * b - 4, r.height};
    DrawRectangleRounded(c, 0.15f, 4, Color{26, 28, 35, 255});
    float tam = std::min(17.0f, r.height * 0.6f);
    while (tam > 11 && AnchoTexto(op[idx], tam) > c.width - 6) tam -= 1;
    TextoCentrado(op[idx], c, tam);
    if (Hover(c)) {
        float w = GetMouseWheelMove();
        if (w != 0) { idx = (idx + (w > 0 ? -1 : 1) + n) % n; cambio = true; }
    }
    return cambio;
}

void Separador(float x, float y, float w) { DrawLineEx({x, y}, {x + w, y}, 1, BORDE); }

void ComenzarScroll(Rectangle r, Scroll& s) {
    if (CheckCollisionPointRec(GetMousePosition(), r)) {
        float w = GetMouseWheelMove();
        // si el ratón está sobre un número/selector la rueda también lo usa: aceptable
        s.desplazamiento -= w * 40;
    }
    s.desplazamiento = std::clamp(s.desplazamiento, 0.0f, std::max(0.0f, s.contenido - r.height));
    g_recorte = r;
    g_hayRecorte = true;
    BeginScissorMode((int)r.x, (int)r.y, (int)r.width, (int)r.height);
}
float ScrollY(const Scroll& s) { return s.desplazamiento; }
void TerminarScroll(Rectangle r, Scroll& s, float alto) {
    EndScissorMode();
    g_hayRecorte = false;
    s.contenido = alto;
    if (alto > r.height) {
        float h = r.height * r.height / alto;
        float y = r.y + (r.height - h) * (s.desplazamiento / (alto - r.height));
        DrawRectangleRounded({r.x + r.width - 5, y, 4, h}, 1, 4, BORDE);
    }
}

void Aviso(const std::string& m, Color c) {
    g_avisos.push_back({m, c, 3.5f});
    if (g_avisos.size() > 4) g_avisos.erase(g_avisos.begin());
}

void DibujarAvisos() {
    float y = GetScreenHeight() - 60.0f;
    for (int i = (int)g_avisos.size() - 1; i >= 0; i--) {
        auto& a = g_avisos[i];
        a.t -= GetFrameTime();
        float alpha = std::clamp(a.t, 0.0f, 1.0f);
        float w = AnchoTexto(a.msg, 18) + 30;
        Rectangle r{(GetScreenWidth() - w) / 2, y, w, 34};
        DrawRectangleRounded(r, 0.4f, 6, Fade(Color{20, 20, 26, 255}, 0.92f * alpha));
        DrawRectangleRoundedLinesEx(r, 0.4f, 6, 1.5f, Fade(a.c, alpha));
        TextoCentrado(a.msg, r, 18, Fade(TEXTO, alpha));
        y -= 40;
    }
    g_avisos.erase(std::remove_if(g_avisos.begin(), g_avisos.end(), [](auto& a) { return a.t <= 0; }), g_avisos.end());
}

}  // namespace ui
