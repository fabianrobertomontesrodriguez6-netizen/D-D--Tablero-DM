#include "render.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>

#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include "figuras.hpp"

namespace render {

// Iluminación difusa por caras (las normales planas del modelo dan el aspecto facetado)
// con luz hemisférica de ambiente y una niebla suave de distancia.
static const char* VS = R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
out vec3 fragPos;
out vec3 fragNormal;
out vec4 fragColor;
out vec2 fragTexCoord;
void main() {
    fragTexCoord = vertexTexCoord;
    fragPos = vec3(matModel * vec4(vertexPosition, 1.0));
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

static const char* FS = R"(#version 330
in vec3 fragPos;
in vec3 fragNormal;
in vec4 fragColor;
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec3 lightDir;
uniform vec3 viewPos;
uniform float emision;
out vec4 finalColor;
void main() {
    vec3 n = normalize(fragNormal);
    vec4 base = colDiffuse * fragColor * texture(texture0, fragTexCoord);
    float d = max(dot(n, -lightDir), 0.0);
    vec3 cielo = vec3(0.62, 0.66, 0.80);
    vec3 suelo = vec3(0.32, 0.27, 0.24);
    vec3 amb = mix(suelo, cielo, n.y * 0.5 + 0.5);
    vec3 col = base.rgb * (amb * 0.62 + vec3(1.0, 0.94, 0.84) * d * 0.78);
    col = mix(col, base.rgb, emision);
    float dist = length(viewPos - fragPos);
    float niebla = clamp((dist - 30.0) / 50.0, 0.0, 0.55);
    col = mix(col, vec3(0.086, 0.094, 0.118), niebla);
    finalColor = vec4(col, base.a);
}
)";

static Shader g_shader;
static int g_locLuz, g_locVista, g_locEmision;
static Model g_cubo, g_cilindro, g_anillo;
static std::map<std::string, ModeloCargado> g_modelos;
static ModeloCargado g_vacio;

static void UsarShader(Model& m) {
    for (int i = 0; i < m.materialCount; i++) m.materials[i].shader = g_shader;
}

void Iniciar(const std::string& carpeta) {
    g_shader = LoadShaderFromMemory(VS, FS);
    g_shader.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocation(g_shader, "matModel");
    g_shader.locs[SHADER_LOC_MATRIX_NORMAL] = GetShaderLocation(g_shader, "matNormal");
    g_locLuz = GetShaderLocation(g_shader, "lightDir");
    g_locVista = GetShaderLocation(g_shader, "viewPos");
    g_locEmision = GetShaderLocation(g_shader, "emision");
    Vector3 luz = Vector3Normalize({-0.45f, -1.0f, -0.3f});
    SetShaderValue(g_shader, g_locLuz, &luz, SHADER_UNIFORM_VEC3);
    float e = 0;
    SetShaderValue(g_shader, g_locEmision, &e, SHADER_UNIFORM_FLOAT);

    g_cubo = LoadModelFromMesh(GenMeshCube(1, 1, 1));
    g_cilindro = LoadModelFromMesh(GenMeshCylinder(0.44f, 0.07f, 20));
    g_anillo = LoadModelFromMesh(GenMeshCylinder(0.5f, 0.045f, 24));
    UsarShader(g_cubo);
    UsarShader(g_cilindro);
    UsarShader(g_anillo);

    for (auto& info : Catalogo()) {
        ModeloCargado mc;
        namespace fs = std::filesystem;
        std::string ruta = (fs::path(carpeta) / (info.id + ".glb")).string();
        if (!fs::exists(ruta)) ruta = (fs::path(carpeta) / (info.id + ".gltf")).string();
        if (fs::exists(ruta)) {
            mc.modelo = LoadModel(ruta.c_str());
            mc.ok = mc.modelo.meshCount > 0;
        }
        if (mc.ok) {
            UsarShader(mc.modelo);
            BoundingBox b = GetModelBoundingBox(mc.modelo);
            mc.radio = std::max({std::fabs(b.min.x), std::fabs(b.max.x), std::fabs(b.min.z), std::fabs(b.max.z)});
            mc.altura = b.max.y;
        }
        mc.tamNativo = info.id == "dragon" ? 2 : 1;
        g_modelos[info.id] = mc;
    }
}

Model ModeloDesdeMalla(Mesh mesh) {
    Model m = LoadModelFromMesh(mesh);
    UsarShader(m);
    return m;
}

Model CargarModeloSuelto(const std::string& ruta) {
    Model m = LoadModel(ruta.c_str());
    UsarShader(m);
    return m;
}

void Terminar() {
    for (auto& [id, m] : g_modelos)
        if (m.ok) UnloadModel(m.modelo);
    UnloadModel(g_cubo);
    UnloadModel(g_cilindro);
    UnloadModel(g_anillo);
    UnloadShader(g_shader);
}

const ModeloCargado* Modelo(const std::string& id) {
    auto it = g_modelos.find(id);
    return it == g_modelos.end() ? &g_vacio : &it->second;
}

Color ColorTerreno(int t) {
    static const Color c[N_TERRENO] = {
        {98, 150, 68, 255},   // hierba
        {146, 108, 70, 255},  // tierra
        {128, 128, 124, 255}, // piedra
        {214, 188, 128, 255}, // arena
        {58, 118, 190, 255},  // agua
        {232, 92, 32, 255},   // lava
        {232, 238, 245, 255}, // nieve
        {150, 102, 60, 255},  // madera (suelo de tablones)
    };
    return c[std::clamp(t, 0, N_TERRENO - 1)];
}

Color ColorBando(int b) {
    static const Color c[N_BANDO] = {{60, 120, 220, 255}, {200, 50, 45, 255}, {70, 170, 80, 255}, {150, 150, 150, 255}};
    return c[std::clamp(b, 0, N_BANDO - 1)];
}

// Terreno difícil (SRD): cada casilla cuesta el doble de movimiento
bool TerrenoDificil(int t) { return t == AGUA || t == NIEVE || t == LAVA || t == ARENA; }

void PrepararFrame(const Camera3D& cam) {
    SetShaderValue(g_shader, g_locVista, &cam.position, SHADER_UNIFORM_VEC3);
}

static void Emision(float e) {
    rlDrawRenderBatchActive();
    SetShaderValue(g_shader, g_locEmision, &e, SHADER_UNIFORM_FLOAT);
}

void Cubo(Vector3 c, Vector3 t, Color col) { DrawModelEx(g_cubo, c, {0, 1, 0}, 0, t, col); }

static Color Variar(Color c, int x, int z) {
    unsigned h = (unsigned)(x * 73856093) ^ (unsigned)(z * 19349663);
    h = (h ^ (h >> 13)) * 1274126177u;
    float f = 0.92f + (h % 1000) / 1000.0f * 0.14f;
    return {(unsigned char)std::min(255.0f, c.r * f), (unsigned char)std::min(255.0f, c.g * f),
            (unsigned char)std::min(255.0f, c.b * f), c.a};
}

float AlturaPieza(const Pieza& p) {
    if (figuras::Registrada(p.uid)) return figuras::AlturaUid(p.uid) * p.tam;
    const ModeloCargado* m = Modelo(p.modelo);
    float esc = (float)p.tam / m->tamNativo;
    return (m->ok ? m->altura : 1.0f) * esc;
}

Vector3 PosicionPieza(const Escena& e, const Pieza& p, int x, int z) {
    return {x + p.tam * 0.5f, e.AlturaSuelo(x, z, p.tam), z + p.tam * 0.5f};
}

BoundingBox CajaPieza(const Escena& e, const Pieza& p) {
    const ModeloCargado* m = Modelo(p.modelo);
    float esc = (float)p.tam / m->tamNativo;
    Vector3 c = PosicionPieza(e, p, p.x, p.z);
    float r = std::max(m->radio * esc, BuscarModelo(p.modelo) && BuscarModelo(p.modelo)->ficha ? 0.42f * p.tam : 0.3f);
    r = std::min(r, p.tam * 0.5f);
    return {{c.x - r, c.y, c.z - r}, {c.x + r, c.y + AlturaPieza(p) + 0.08f, c.z + r}};
}

void DibujarPieza(const Escena& e, const Pieza& p, Color tinte, bool sel, bool turno, float elev) {
    const ModeloCargado* m = Modelo(p.modelo);
    const InfoModelo* info = BuscarModelo(p.modelo);
    bool ficha = info ? info->ficha : true;
    Vector3 pos = PosicionPieza(e, p, p.x, p.z);
    pos.y += elev;
    float esc = (float)p.tam / m->tamNativo;
    bool figura = figuras::Registrada(p.uid) && elev == 0 && tinte.a > 100;
    float giro = p.rot * 90.0f;
    if (figura) {
        ficha = true;
        figuras::Seguir(p.uid, pos, giro, GetFrameTime(), pos, giro);
    }
    if (ficha) {
        // peana del color del bando
        if (sel || turno) {
            float pulso = 0.5f + 0.5f * std::sin((float)GetTime() * 5);
            Color c = turno && !sel ? Color{255, 255, 255, 255} : Color{255, 200, 60, 255};
            c = ColorLerp(c, Color{255, 255, 255, 255}, pulso * 0.3f);
            Emision(1);
            DrawModelEx(g_anillo, {pos.x, pos.y + 0.022f, pos.z}, {0, 1, 0}, 0,
                        {p.tam * 0.98f, 1, p.tam * 0.98f}, Fade(c, tinte.a / 255.0f));
            Emision(0);
        }
        Color b = ColorBando(p.bando);
        b.a = tinte.a;
        DrawModelEx(g_cilindro, {pos.x, pos.y + 0.035f, pos.z}, {0, 1, 0}, 0, {(float)p.tam, 1, (float)p.tam}, b);
        pos.y += 0.07f;
    }
    if (figura) {
        figuras::Dibujar(p.uid, pos, giro, (float)p.tam, tinte);
    } else if (figuras::Registrada(p.uid)) {
        // fantasma mientras se arrastra: figura quieta y transparente
        figuras::Dibujar(p.uid, pos, giro, (float)p.tam, tinte);
    } else if (m->ok) {
        DrawModelEx(m->modelo, pos, {0, 1, 0}, p.rot * 90.0f, {esc, esc, esc}, tinte);
    } else {
        Cubo({pos.x, pos.y + 0.4f, pos.z}, {0.5f * p.tam, 0.8f, 0.5f * p.tam}, Color{200, 0, 200, tinte.a});
    }
}

void DibujarTablero(const Escena& e, const OpcionesDibujo& op) {
    // base oscura bajo el tablero (se ve por las juntas como cuadrícula)
    Cubo({e.ancho * 0.5f, -0.42f, e.alto * 0.5f}, {e.ancho + 0.6f, 0.2f, e.alto + 0.6f}, Color{36, 32, 30, 255});
    const float fondo = -0.32f;
    float hueco = op.cuadricula ? 0.955f : 1.0f;
    float t = (float)GetTime();
    for (int z = 0; z < e.alto; z++)
        for (int x = 0; x < e.ancho; x++) {
            const Celda& c = e.At(x, z);
            float top = e.AlturaCelda(x, z);
            Color col = Variar(ColorTerreno(c.terreno), x, z);
            if (c.terreno == AGUA) {
                float o = 0.06f * std::sin(t * 1.7f + x * 0.8f + z * 0.5f);
                col = ColorLerp(col, Color{120, 180, 230, 255}, 0.25f + o);
            }
            if (c.terreno == LAVA) {
                Emision(0.55f + 0.2f * std::sin(t * 2 + x + z));
                Cubo({x + 0.5f, (top + fondo) / 2, z + 0.5f}, {hueco, top - fondo, hueco}, col);
                Emision(0);
                continue;
            }
            Cubo({x + 0.5f, (top + fondo) / 2, z + 0.5f}, {hueco, top - fondo, hueco}, col);
        }
    // decorado primero, fichas después
    for (int pasada = 0; pasada < 2; pasada++)
        for (int i = 0; i < (int)e.piezas.size(); i++) {
            const Pieza& p = e.piezas[i];
            const InfoModelo* info = BuscarModelo(p.modelo);
            bool ficha = info ? info->ficha : true;
            if (ficha != (pasada == 1)) continue;
            if (p.oculta && op.vistaJugadores) continue;
            unsigned char a = 255;
            if (p.oculta) a = 110;
            if (i == op.arrastrando) a = 90;
            DibujarPieza(e, p, Color{255, 255, 255, a}, i == op.seleccion, i == op.turnoActual);
        }
}

}  // namespace render
