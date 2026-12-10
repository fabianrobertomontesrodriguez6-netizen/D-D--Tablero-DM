#include "dados3d.hpp"

#include <algorithm>
#include <cmath>
#include <map>

#include "raylib.h"
#include "raymath.h"
#include "render.hpp"
#include "ui.hpp"

namespace dados3d {

struct Forma {
    Model modelo{};
    std::vector<Vector3> normales;  // normales de las caras (para asentarse)
    float radio = 0.2f;
    Color color;
};

struct Dado {
    int caras, valor;
    bool descartado;
    Vector3 pos, vel;
    Quaternion rot;
    Vector3 angVel;
    float quietoT = 0;
    bool quieto = false;
    Quaternion rotFinal{};
    float asentar = 0;
};

struct Tirada {
    std::vector<Dado> dados;
    std::function<void()> alTerminar;
    bool terminada = false;
    float vida = 0;   // tiempo desde que terminó (para desvanecer)
};

static std::map<int, Forma> g_formas;
static std::vector<Tirada> g_tiradas;
static const float PHI = 1.6180339887f;

// Envolvente convexa por fuerza bruta (pocos vértices): cada trío de vértices cuyo plano deja
// a todos los demás detrás es una cara. Los triángulos coplanarios se solapan sin problema.
static Forma CrearForma(const std::vector<Vector3>& vin, float radio, Color color) {
    std::vector<Vector3> v = vin;
    float maxLen = 0;
    for (auto& p : v) maxLen = std::max(maxLen, Vector3Length(p));
    for (auto& p : v) p = Vector3Scale(p, radio / maxLen);
    std::vector<Vector3> tris, norms;
    Forma f;
    int n = (int)v.size();
    for (int a = 0; a < n; a++)
        for (int b = a + 1; b < n; b++)
            for (int c = b + 1; c < n; c++) {
                Vector3 nn = Vector3CrossProduct(Vector3Subtract(v[b], v[a]), Vector3Subtract(v[c], v[a]));
                if (Vector3Length(nn) < 1e-6f) continue;
                nn = Vector3Normalize(nn);
                float d = Vector3DotProduct(nn, v[a]);
                int delante = 0, detras = 0;
                for (int k = 0; k < n; k++) {
                    float s = Vector3DotProduct(nn, v[k]) - d;
                    if (s > 1e-4f) delante++;
                    else if (s < -1e-4f) detras++;
                }
                if (delante && detras) continue;
                Vector3 A = v[a], B = v[b], C = v[c];
                if (delante) {  // orientar hacia fuera
                    nn = Vector3Negate(nn);
                    std::swap(B, C);
                }
                tris.push_back(A);
                tris.push_back(B);
                tris.push_back(C);
                norms.push_back(nn);
                bool nueva = true;
                for (auto& m : f.normales) nueva &= Vector3DotProduct(m, nn) < 0.999f;
                if (nueva) f.normales.push_back(nn);
            }
    Mesh mesh{};
    mesh.triangleCount = (int)tris.size() / 3;
    mesh.vertexCount = (int)tris.size();
    mesh.vertices = (float*)MemAlloc(sizeof(float) * 3 * mesh.vertexCount);
    mesh.normals = (float*)MemAlloc(sizeof(float) * 3 * mesh.vertexCount);
    for (int i = 0; i < mesh.vertexCount; i++) {
        Vector3 p = tris[i], nn = norms[i / 3];
        mesh.vertices[i * 3 + 0] = p.x;
        mesh.vertices[i * 3 + 1] = p.y;
        mesh.vertices[i * 3 + 2] = p.z;
        mesh.normals[i * 3 + 0] = nn.x;
        mesh.normals[i * 3 + 1] = nn.y;
        mesh.normals[i * 3 + 2] = nn.z;
    }
    UploadMesh(&mesh, false);
    f.modelo = render::ModeloDesdeMalla(mesh);
    f.radio = radio;
    f.color = color;
    return f;
}

void Iniciar() {
    std::vector<Vector3> v;
    // d4
    g_formas[4] = CrearForma({{1, 1, 1}, {1, -1, -1}, {-1, 1, -1}, {-1, -1, 1}}, 0.24f, {70, 160, 90, 255});
    // d6
    v.clear();
    for (int i = 0; i < 8; i++) v.push_back({(i & 1) ? 1.f : -1.f, (i & 2) ? 1.f : -1.f, (i & 4) ? 1.f : -1.f});
    g_formas[6] = CrearForma(v, 0.2f, {235, 232, 222, 255});
    // d8
    g_formas[8] = CrearForma({{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}, 0.22f,
                             {120, 80, 190, 255});
    // d10 (trapezoedro pentagonal)
    v = {{0, 1, 0}, {0, -1, 0}};
    for (int k = 0; k < 5; k++) {
        float a1 = k * 2 * PI / 5, a2 = a1 + PI / 5;
        v.push_back({std::cos(a1), 0.11f, std::sin(a1)});
        v.push_back({std::cos(a2), -0.11f, std::sin(a2)});
    }
    g_formas[10] = CrearForma(v, 0.23f, {225, 130, 40, 255});
    g_formas[100] = CrearForma(v, 0.23f, {217, 168, 48, 255});
    // d12 (dodecaedro)
    v.clear();
    for (int i = 0; i < 8; i++) v.push_back({(i & 1) ? 1.f : -1.f, (i & 2) ? 1.f : -1.f, (i & 4) ? 1.f : -1.f});
    for (int s1 = -1; s1 <= 1; s1 += 2)
        for (int s2 = -1; s2 <= 1; s2 += 2) {
            v.push_back({0, s1 / PHI, s2 * PHI});
            v.push_back({s1 / PHI, s2 * PHI, 0});
            v.push_back({s1 * PHI, 0, s2 / PHI});
        }
    g_formas[12] = CrearForma(v, 0.24f, {40, 150, 160, 255});
    // d20 (icosaedro)
    v.clear();
    for (int s1 = -1; s1 <= 1; s1 += 2)
        for (int s2 = -1; s2 <= 1; s2 += 2) {
            v.push_back({0, (float)s1, s2 * PHI});
            v.push_back({(float)s1, s2 * PHI, 0});
            v.push_back({s1 * PHI, 0, (float)s2});
        }
    g_formas[20] = CrearForma(v, 0.26f, {190, 40, 45, 255});
}

void Terminar() {
    for (auto& [c, f] : g_formas) UnloadModel(f.modelo);
    g_formas.clear();
}

static const Forma& FormaDe(int caras) {
    auto it = g_formas.find(caras);
    if (it != g_formas.end()) return it->second;
    return g_formas[caras <= 4 ? 4 : caras <= 6 ? 6 : caras <= 8 ? 8 : caras <= 10 ? 10 : caras <= 12 ? 12 : 20];
}

static float Aleatorio(float a, float b) { return a + (b - a) * (Tirar(10000) - 1) / 9999.0f; }

void Lanzar(const ResultadoTirada& r, Vector3 desde, Vector3 hacia, std::function<void()> fin) {
    Tirada t;
    t.alTerminar = std::move(fin);
    int i = 0;
    for (auto& d : r.dados) {
        Dado dd;
        dd.caras = d.caras;
        dd.valor = d.valor;
        dd.descartado = d.descartado;
        dd.pos = {desde.x + Aleatorio(-0.3f, 0.3f), desde.y + i * 0.12f, desde.z + Aleatorio(-0.3f, 0.3f)};
        Vector3 dir = Vector3Subtract(hacia, desde);
        dir.y = 0;
        float dist = Vector3Length(dir);
        dir = Vector3Normalize(dir);
        float velH = std::clamp(dist * 1.3f, 3.0f, 9.0f) * Aleatorio(0.85f, 1.15f);
        Vector3 lado{-dir.z, 0, dir.x};
        dd.vel = Vector3Add(Vector3Scale(dir, velH), Vector3Scale(lado, Aleatorio(-1.2f, 1.2f)));
        dd.vel.y = Aleatorio(1.0f, 3.0f);
        dd.rot = QuaternionFromEuler(Aleatorio(0, 6.28f), Aleatorio(0, 6.28f), Aleatorio(0, 6.28f));
        dd.angVel = {Aleatorio(-18, 18), Aleatorio(-18, 18), Aleatorio(-18, 18)};
        t.dados.push_back(dd);
        i++;
    }
    if (t.dados.empty()) {  // tirada sin dados (solo modificadores)
        if (t.alTerminar) t.alTerminar();
        return;
    }
    g_tiradas.push_back(std::move(t));
    if (g_tiradas.size() > 6) g_tiradas.erase(g_tiradas.begin());
}

static float Suelo(const Escena& e, float x, float z) {
    int cx = (int)std::floor(x), cz = (int)std::floor(z);
    if (!e.Dentro(cx, cz)) return -10;
    return e.AlturaCelda(cx, cz);
}

void Actualizar(const Escena& e, float dt) {
    dt = std::min(dt, 1.0f / 30);
    const int sub = 4;
    float h = dt / sub;
    for (auto& t : g_tiradas) {
        for (int s = 0; s < sub; s++) {
            for (auto& d : t.dados) {
                if (d.quieto) continue;
                const Forma& f = FormaDe(d.caras);
                d.vel.y -= 22 * h;
                d.pos = Vector3Add(d.pos, Vector3Scale(d.vel, h));
                // paredes del tablero
                if (d.pos.x < f.radio) { d.pos.x = f.radio; d.vel.x = std::fabs(d.vel.x) * 0.5f; }
                if (d.pos.z < f.radio) { d.pos.z = f.radio; d.vel.z = std::fabs(d.vel.z) * 0.5f; }
                if (d.pos.x > e.ancho - f.radio) { d.pos.x = e.ancho - f.radio; d.vel.x = -std::fabs(d.vel.x) * 0.5f; }
                if (d.pos.z > e.alto - f.radio) { d.pos.z = e.alto - f.radio; d.vel.z = -std::fabs(d.vel.z) * 0.5f; }
                float suelo = Suelo(e, d.pos.x, d.pos.z) + f.radio * 0.8f;
                bool tocando = false;
                if (d.pos.y < suelo) {
                    // si choca contra un escalón alto, rebota de lado
                    if (suelo - d.pos.y > 0.3f) {
                        d.vel.x = -d.vel.x * 0.5f;
                        d.vel.z = -d.vel.z * 0.5f;
                    }
                    d.pos.y = suelo;
                    if (d.vel.y < 0) d.vel.y = -d.vel.y * 0.42f;
                    if (d.vel.y < 0.6f) d.vel.y = 0;
                    d.vel.x *= 1 - 3.5f * h;
                    d.vel.z *= 1 - 3.5f * h;
                    d.angVel = Vector3Scale(d.angVel, 1 - 4.0f * h);
                    // al rodar, el giro sigue a la velocidad
                    Vector3 rodar{d.vel.z / f.radio, 0, -d.vel.x / f.radio};
                    d.angVel = Vector3Lerp(d.angVel, rodar, 6 * h);
                    tocando = true;
                }
                // integrar rotación
                float w = Vector3Length(d.angVel);
                if (w > 1e-4f) {
                    Quaternion q = QuaternionFromAxisAngle(Vector3Scale(d.angVel, 1 / w), w * h);
                    d.rot = QuaternionNormalize(QuaternionMultiply(q, d.rot));
                }
                float vel = Vector3Length(d.vel);
                if (tocando && vel < 0.35f && w < 2.5f) d.quietoT += h;
                else d.quietoT = 0;
                if (d.quietoT > 0.18f) {
                    d.quieto = true;
                    // buscar la cara más cercana a "arriba" y girar para apoyarse en la opuesta
                    Vector3 mejor{0, 1, 0};
                    float best = -2;
                    for (auto& n : f.normales) {
                        Vector3 wn = Vector3RotateByQuaternion(n, d.rot);
                        if (wn.y > best) { best = wn.y; mejor = wn; }
                    }
                    Quaternion corr = QuaternionFromVector3ToVector3(Vector3Normalize(mejor), {0, 1, 0});
                    d.rotFinal = QuaternionNormalize(QuaternionMultiply(corr, d.rot));
                    d.asentar = 0;
                }
            }
            // choques entre dados (esferas)
            for (size_t a = 0; a < t.dados.size(); a++)
                for (size_t b = a + 1; b < t.dados.size(); b++) {
                    Dado &A = t.dados[a], &B = t.dados[b];
                    float ra = FormaDe(A.caras).radio, rb = FormaDe(B.caras).radio;
                    Vector3 d = Vector3Subtract(B.pos, A.pos);
                    float l = Vector3Length(d);
                    if (l > 1e-4f && l < ra + rb) {
                        Vector3 n = Vector3Scale(d, 1 / l);
                        float pen = (ra + rb - l) * 0.5f;
                        if (!A.quieto) A.pos = Vector3Subtract(A.pos, Vector3Scale(n, pen));
                        if (!B.quieto) B.pos = Vector3Add(B.pos, Vector3Scale(n, pen));
                        float vr = Vector3DotProduct(Vector3Subtract(B.vel, A.vel), n);
                        if (vr < 0) {
                            if (!A.quieto) A.vel = Vector3Add(A.vel, Vector3Scale(n, vr * 0.8f));
                            if (!B.quieto) B.vel = Vector3Subtract(B.vel, Vector3Scale(n, vr * 0.8f));
                        }
                    }
                }
        }
        for (auto& d : t.dados)
            if (d.quieto && d.asentar < 1) {
                d.asentar = std::min(1.0f, d.asentar + dt * 5);
                d.rot = QuaternionSlerp(d.rot, d.rotFinal, d.asentar);
            }
        bool todos = std::all_of(t.dados.begin(), t.dados.end(), [](const Dado& d) { return d.quieto; });
        if (todos && !t.terminada) {
            t.terminada = true;
            if (t.alTerminar) t.alTerminar();
        }
        if (t.terminada) t.vida += dt;
    }
    // los dados desaparecen 8 s después de detenerse
    g_tiradas.erase(std::remove_if(g_tiradas.begin(), g_tiradas.end(), [](const Tirada& t) { return t.vida > 8; }),
                    g_tiradas.end());
}

void Dibujar3D() {
    for (auto& t : g_tiradas)
        for (auto& d : t.dados) {
            const Forma& f = FormaDe(d.caras);
            Vector3 eje;
            float ang;
            QuaternionToAxisAngle(d.rot, &eje, &ang);
            float a = t.vida > 7 ? std::max(0.0f, 8 - t.vida) : 1;
            Color c = f.color;
            if (d.descartado) c = ColorLerp(c, Color{90, 90, 90, 255}, 0.6f);
            c.a = (unsigned char)(255 * a);
            DrawModelEx(f.modelo, d.pos, eje, ang * RAD2DEG, {1, 1, 1}, c);
        }
}

void DibujarValores(const Camera3D& cam) {
    for (auto& t : g_tiradas)
        for (auto& d : t.dados) {
            if (!d.quieto) continue;
            Vector3 p = d.pos;
            p.y += FormaDe(d.caras).radio + 0.18f;
            Vector2 s = GetWorldToScreen(p, cam);
            float a = t.vida > 7 ? std::max(0.0f, 8 - t.vida) : 1;
            std::string txt = std::to_string(d.valor);
            bool crit = d.caras == 20 && !d.descartado && (d.valor == 20 || d.valor == 1);
            Color c = d.descartado ? ui::TENUE : (crit ? (d.valor == 20 ? Color{255, 215, 80, 255} : ui::ROJO) : ui::TEXTO);
            float tam = 22;
            float w = ui::AnchoTexto(txt, tam, true);
            DrawRectangleRounded({s.x - w / 2 - 7, s.y - tam / 2 - 3, w + 14, tam + 6}, 0.5f, 6,
                                 Fade(BLACK, 0.6f * a));
            ui::Texto(txt, s.x - w / 2, s.y - tam / 2, tam, Fade(c, a), true);
            ui::Texto("d" + std::to_string(d.caras), s.x - 10, s.y + tam / 2 + 2, 11, Fade(ui::TENUE, a));
        }
}

bool HayDadosRodando() {
    for (auto& t : g_tiradas)
        if (!t.terminada) return true;
    return false;
}

void Limpiar() { g_tiradas.clear(); }

}  // namespace dados3d
