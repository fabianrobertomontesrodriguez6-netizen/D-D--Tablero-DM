#include "retratos.hpp"

#include <algorithm>
#include <filesystem>
#include <map>

#include "idioma.hpp"
#include "ui.hpp"

namespace fs = std::filesystem;

namespace retratos {

static std::string g_dir;
struct Entrada {
    Texture2D tex{};
    bool ok = false;
};
static std::map<std::string, Entrada> g_cache;
static const char* EXT[] = {".png", ".jpg", ".jpeg"};

void Iniciar(const std::string& carpeta) {
    g_dir = carpeta;
    std::error_code ec;
    fs::create_directories(g_dir, ec);
}

void Terminar() {
    for (auto& [k, e] : g_cache)
        if (e.ok) UnloadTexture(e.tex);
    g_cache.clear();
}

static std::string Ruta(const std::string& uid) {
    for (auto* e : EXT) {
        fs::path p = fs::path(g_dir) / (uid + e);
        if (fs::exists(p)) return p.string();
    }
    return "";
}

static void Olvidar(const std::string& uid) {
    auto it = g_cache.find(uid);
    if (it != g_cache.end()) {
        if (it->second.ok) UnloadTexture(it->second.tex);
        g_cache.erase(it);
    }
}

void Quitar(const std::string& uid) {
    Olvidar(uid);
    std::error_code ec;
    for (auto* e : EXT) fs::remove(fs::path(g_dir) / (uid + e), ec);
}

std::string Importar(const std::string& uid, const std::string& origen) {
    if (uid.empty()) return tr("Personaje sin identificador");
    std::string ext = fs::path(origen).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    if (ext != ".png" && ext != ".jpg" && ext != ".jpeg") return tr("Formato no admitido (usa PNG o JPG)");
    if (!fs::exists(origen)) return tr("No existe el archivo");
    Image img = LoadImage(origen.c_str());
    if (!img.data) return tr("No se pudo leer la imagen");
    // reducir imágenes muy grandes para no llenar la memoria de vídeo
    int lado = std::max(img.width, img.height);
    if (lado > 1024) ImageResize(&img, img.width * 1024 / lado, img.height * 1024 / lado);
    Quitar(uid);
    std::string destino = (fs::path(g_dir) / (uid + ".png")).string();
    bool ok = ExportImage(img, destino.c_str());
    UnloadImage(img);
    return ok ? "" : tr("No se pudo guardar el retrato");
}

bool Tiene(const std::string& uid) { return !uid.empty() && !Ruta(uid).empty(); }

static Entrada& Obtener(const std::string& uid) {
    auto it = g_cache.find(uid);
    if (it != g_cache.end()) return it->second;
    Entrada e;
    std::string r = Ruta(uid);
    if (!r.empty()) {
        e.tex = LoadTexture(r.c_str());
        e.ok = e.tex.id != 0;
        if (e.ok) {
            GenTextureMipmaps(&e.tex);
            SetTextureFilter(e.tex, TEXTURE_FILTER_TRILINEAR);
        }
    }
    return g_cache[uid] = e;
}

void Dibujar(const std::string& uid, Rectangle r, const std::string& nombre, float redondeo) {
    Entrada& e = uid.empty() ? g_cache[""] : Obtener(uid);
    if (e.ok) {
        // recorte tipo "cover" centrado
        float ar = r.width / r.height, at = (float)e.tex.width / e.tex.height;
        Rectangle src{0, 0, (float)e.tex.width, (float)e.tex.height};
        if (at > ar) {
            src.width = e.tex.height * ar;
            src.x = (e.tex.width - src.width) / 2;
        } else {
            src.height = e.tex.width / ar;
            src.y = (e.tex.height - src.height) * 0.3f;  // favorece la parte superior (la cara)
        }
        DrawTexturePro(e.tex, src, r, {0, 0}, 0, WHITE);
        DrawRectangleRoundedLinesEx(r, redondeo, 6, 2, ui::BORDE);
        return;
    }
    DrawRectangleRounded(r, redondeo, 6, Color{48, 44, 56, 255});
    DrawRectangleRoundedLinesEx(r, redondeo, 6, 2, ui::BORDE);
    std::string ini = nombre.empty() ? "?" : nombre.substr(0, 1);
    if (!nombre.empty() && ((unsigned char)nombre[0] & 0xE0) == 0xC0 && nombre.size() > 1) ini = nombre.substr(0, 2);
    ui::TextoCentrado(ini, r, r.height * 0.45f, ui::ORO, true);
}

}  // namespace retratos
