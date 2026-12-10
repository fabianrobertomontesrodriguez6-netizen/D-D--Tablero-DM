// Tablero 3D: el GM monta el escenario, mueve fichas y dirige el combate.
#include <algorithm>
#include <cmath>
#include <queue>

#include "app.hpp"
#include "figuras.hpp"
#include "glosario.hpp"
#include "idioma.hpp"
#include "dados3d.hpp"
#include <functional>
#include "raylib.h"
#include "raymath.h"
#include "render.hpp"
#include "ui.hpp"

using namespace ui;

enum Herramienta { H_MOVER, H_MEDIR, H_BORRAR, H_PINTAR, H_ELEVAR, H_HUNDIR, H_COLOCAR };

struct EntradaRegistro {
    std::string texto;
    Color color;
};

struct Turno {
    int uid;
    int ini;
};

static struct EstadoTablero {
    // cámara orbital
    Camera3D cam{};
    Vector3 objetivo{12, 0, 9};
    float yaw = -0.7f, pitch = 0.95f, dist = 22;
    // herramientas
    Herramienta herr = H_MOVER;
    int terreno = PIEDRA;
    int pincel = 1;
    std::string modeloColocar;
    std::string pjColocar;
    int rotColocar = 0;
    // interacción
    int selUid = 0;
    int arrastrandoUid = 0;
    bool pintando = false;
    int medirX0 = -1, medirZ0 = -1, medirX1 = -1, medirZ1 = -1;
    Escena antesDeArrastrar;
    std::vector<Escena> deshacer;
    int siguienteUid = 1;
    // vista
    bool vistaJugadores = false;
    bool cuadricula = true;
    bool ayuda = false;
    bool notas = false;
    Scroll scrollNotas;
    // dados
    std::string expr = "1d20+5";
    int ventaja = 0;
    std::vector<EntradaRegistro> registro;
    int cantidad = 5;
    // combate
    bool combate = false;
    std::vector<Turno> orden;
    int turno = 0;
    int ronda = 1;
    float movRestante = 0;
    Scroll scrollIzq, scrollDer;
    std::vector<std::pair<int, int>> pendientes;   // (uid, animación) para pruebas
} T;

// ------------------------------------------------------------ utilidades
static Escena& E(App& a) { return a.escena; }

static void AsegurarUids(Escena& e) {
    for (auto& p : e.piezas)
        if (p.uid == 0) p.uid = T.siguienteUid++;
}

static int IndiceUid(const Escena& e, int uid) {
    if (uid == 0) return -1;
    for (int i = 0; i < (int)e.piezas.size(); i++)
        if (e.piezas[i].uid == uid) return i;
    return -1;
}

static void Instantanea(App& a) {
    T.deshacer.push_back(a.escena);
    if (T.deshacer.size() > 80) T.deshacer.erase(T.deshacer.begin());
}

static void Registrar(const std::string& s, Color c = TEXTO) {
    T.registro.insert(T.registro.begin(), {s, c});
    if (T.registro.size() > 40) T.registro.pop_back();
}

static bool EsFicha(const Pieza& p) {
    const InfoModelo* i = BuscarModelo(p.modelo);
    return i ? i->ficha : true;
}

static Personaje* PJDe(App& a, const Pieza& p) { return p.pjId.empty() ? nullptr : a.campana.BuscarPJ(p.pjId); }

static int PVMaxDe(App& a, const Pieza& p) {
    if (Personaje* pj = PJDe(a, p)) return pj->PVMax(a.campana.BuscarRaza(pj->raza));
    return p.pvMax;
}
static int PVDe(App& a, const Pieza& p) {
    if (Personaje* pj = PJDe(a, p)) return pj->pvActual < 0 ? PVMaxDe(a, p) : pj->pvActual;
    return p.pv;
}

static float VelocidadDe(App& a, const Pieza& p) {
    float v = p.velocidad;
    if (Personaje* pj = PJDe(a, p)) v = pj->Velocidad(a.campana.BuscarRaza(pj->raza)) - 1.5f * pj->cansancio;
    // estados que dejan la velocidad en 0
    const int cero[] = {E_AGARRADO, E_APRESADO, E_ATURDIDO, E_INCONSCIENTE, E_PARALIZADO, E_PETRIFICADO};
    for (int e : cero)
        if (p.estados & (1u << e)) return 0;
    return std::max(0.0f, v);
}

static std::string Metros(float m) {
    char b[32];
    snprintf(b, sizeof b, std::fmod(m, 1.0f) == 0 ? "%.0f m" : "%.1f m", m);
    std::string s = b;
    for (auto& c : s)
        if (c == '.') c = ',';
    return s;
}

static void QuitarDeCombate(int uid) {
    for (int i = 0; i < (int)T.orden.size(); i++)
        if (T.orden[i].uid == uid) {
            T.orden.erase(T.orden.begin() + i);
            if (i < T.turno) T.turno--;
            break;
        }
    if (T.orden.empty()) T.combate = false;
    else T.turno %= (int)T.orden.size();
}

// --------------------------------------------------------- daño y curación
static void Danar(App& a, Pieza& p, int cant) {
    if (cant <= 0) return;
    figuras::Reproducir(p.uid, figuras::RECIBIR);
    if (Personaje* pj = PJDe(a, p)) {
        int max = PVMaxDe(a, p);
        int pv = PVDe(a, p);
        int absorbe = std::min(pj->pvTemporales, cant);
        pj->pvTemporales -= absorbe;
        cant -= absorbe;
        if (pv == 0 && cant > 0) {
            // Daño a 0 PG: una salvación de muerte fallida; si es igual o mayor que los PG máximos, muere.
            if (cant >= max) {
                Registrar(pj->nombre + tr(" muere (daño masivo)"), ROJO);
            } else {
                pj->salvMuerteFallos = std::min(3, pj->salvMuerteFallos + 1);
                Registrar(pj->nombre + tr(" recibe daño inconsciente: fallo de salvación de muerte"), ROJO);
            }
        } else {
            int resto = cant - pv;
            pv = std::max(0, pv - cant);
            pj->pvActual = pv;
            if (pv == 0) {
                if (resto >= max) {
                    Registrar(pj->nombre + tr(" muere en el acto (daño restante ≥ PG máximos)"), ROJO);
                } else {
                    p.estados |= 1u << E_INCONSCIENTE;
                    p.estados |= 1u << E_DERRIBADO;
                    Registrar(pj->nombre + tr(" cae a 0 PG: inconsciente"), ROJO);
                }
            }
        }
    } else {
        p.pv = std::max(0, p.pv - cant);
        if (p.pv == 0) Registrar(p.nombre + tr(" ha sido derrotado"), ORO);
    }
}

static void Curar(App& a, Pieza& p, int cant) {
    if (cant <= 0) return;
    if (Personaje* pj = PJDe(a, p)) {
        int max = PVMaxDe(a, p);
        int pv = std::min(max, PVDe(a, p) + cant);
        pj->pvActual = pv >= max ? -1 : pv;
        pj->salvMuerteExitos = pj->salvMuerteFallos = 0;
        p.estados &= ~(1u << E_INCONSCIENTE);
    } else {
        p.pv = std::min(p.pvMax, p.pv + cant);
    }
}

// ------------------------------------------------------------- caminos
// Dijkstra 8-direcciones. Cada casilla cuesta 1,5 m; terreno difícil o desnivel ≥ 0,75 m cuesta el doble.
static float CosteCamino(const Escena& e, int x0, int z0, int x1, int z1, std::vector<std::pair<int, int>>* camino) {
    if (!e.Dentro(x0, z0) || !e.Dentro(x1, z1)) return 0;
    int W = e.ancho, H = e.alto;
    std::vector<float> d(W * H, 1e9f);
    std::vector<int> prev(W * H, -1);
    using Nodo = std::pair<float, int>;
    std::priority_queue<Nodo, std::vector<Nodo>, std::greater<Nodo>> q;
    d[z0 * W + x0] = 0;
    q.push({0, z0 * W + x0});
    while (!q.empty()) {
        auto [c, i] = q.top();
        q.pop();
        if (c > d[i]) continue;
        if (i == z1 * W + x1) break;
        int x = i % W, z = i / W;
        for (int dz = -1; dz <= 1; dz++)
            for (int dx = -1; dx <= 1; dx++) {
                if (!dx && !dz) continue;
                int nx = x + dx, nz = z + dz;
                if (!e.Dentro(nx, nz)) continue;
                const Celda& cn = e.At(nx, nz);
                bool dificil = render::TerrenoDificil(cn.terreno) ||
                               std::abs(cn.altura - e.At(x, z).altura) >= 2;
                float paso = METROS_CASILLA * (dificil ? 2 : 1);
                int j = nz * W + nx;
                if (c + paso < d[j]) {
                    d[j] = c + paso;
                    prev[j] = i;
                    q.push({d[j], j});
                }
            }
    }
    if (camino) {
        camino->clear();
        for (int i = z1 * W + x1; i != -1; i = prev[i]) camino->push_back({i % W, i / W});
        std::reverse(camino->begin(), camino->end());
    }
    return d[z1 * W + x1];
}

// ------------------------------------------------------------- picking
static bool CeldaBajoRaton(const Escena& e, Ray ray, int& cx, int& cz) {
    float mejor = 1e9f;
    bool hit = false;
    for (int z = 0; z < e.alto; z++)
        for (int x = 0; x < e.ancho; x++) {
            BoundingBox b{{(float)x, -0.32f, (float)z}, {x + 1.0f, e.AlturaCelda(x, z), z + 1.0f}};
            RayCollision rc = GetRayCollisionBox(ray, b);
            if (rc.hit && rc.distance < mejor) {
                mejor = rc.distance;
                cx = x;
                cz = z;
                hit = true;
            }
        }
    return hit;
}

static int PiezaBajoRaton(const Escena& e, Ray ray, bool soloFichas) {
    float mejor = 1e9f;
    int r = -1;
    for (int i = 0; i < (int)e.piezas.size(); i++) {
        const Pieza& p = e.piezas[i];
        if (p.oculta && T.vistaJugadores) continue;
        if (soloFichas && !EsFicha(p)) continue;
        RayCollision rc = GetRayCollisionBox(ray, render::CajaPieza(e, p));
        // las fichas tienen prioridad sobre el decorado
        float d = rc.distance - (EsFicha(p) ? 0.6f : 0);
        if (rc.hit && d < mejor) {
            mejor = d;
            r = i;
        }
    }
    return r;
}

// --------------------------------------------------------------- cámara
static void ActualizarCamara(bool ratonLibre) {
    Vector2 md = GetMouseDelta();
    if (ratonLibre || IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) {
        if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
            T.yaw -= md.x * 0.006f;
            T.pitch = std::clamp(T.pitch + md.y * 0.005f, 0.2f, 1.52f);
        }
        if (ratonLibre) {
            float w = GetMouseWheelMove();
            if (w != 0) T.dist = std::clamp(T.dist * std::pow(0.88f, w), 3.0f, 90.0f);
        }
    }
    Vector3 fw{-std::sin(T.yaw), 0, -std::cos(T.yaw)};
    Vector3 der{std::cos(T.yaw), 0, -std::sin(T.yaw)};
    if (IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) {
        float k = T.dist * 0.0016f;
        T.objetivo = Vector3Add(T.objetivo, Vector3Scale(der, -md.x * k));
        T.objetivo = Vector3Add(T.objetivo, Vector3Scale(fw, md.y * k));
    }
    if (!EscribiendoTexto()) {
        float v = T.dist * 0.9f * GetFrameTime();
        if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) T.objetivo = Vector3Add(T.objetivo, Vector3Scale(fw, v));
        if (IsKeyDown(KEY_S) && !IsKeyDown(KEY_LEFT_CONTROL)) T.objetivo = Vector3Add(T.objetivo, Vector3Scale(fw, -v));
        if (IsKeyDown(KEY_DOWN)) T.objetivo = Vector3Add(T.objetivo, Vector3Scale(fw, -v));
        if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) T.objetivo = Vector3Add(T.objetivo, Vector3Scale(der, -v));
        if (IsKeyDown(KEY_D) && !IsKeyDown(KEY_LEFT_CONTROL)) T.objetivo = Vector3Add(T.objetivo, Vector3Scale(der, v));
        if (IsKeyDown(KEY_RIGHT)) T.objetivo = Vector3Add(T.objetivo, Vector3Scale(der, v));
        if (IsKeyDown(KEY_Q)) T.yaw += 1.6f * GetFrameTime();
        if (IsKeyDown(KEY_E)) T.yaw -= 1.6f * GetFrameTime();
    }
    T.cam.target = T.objetivo;
    T.cam.position = {T.objetivo.x + T.dist * std::cos(T.pitch) * std::sin(T.yaw), T.objetivo.y + T.dist * std::sin(T.pitch),
                      T.objetivo.z + T.dist * std::cos(T.pitch) * std::cos(T.yaw)};
    T.cam.up = {0, 1, 0};
    T.cam.fovy = 45;
    T.cam.projection = CAMERA_PERSPECTIVE;
}

void TableroAlEntrar(App& app) {
    Escena& e = app.escena;
    for (auto& p : e.piezas) p.uid = 0;
    AsegurarUids(e);
    T.objetivo = {e.ancho * 0.5f, 0, e.alto * 0.5f};
    T.dist = std::max(e.ancho, e.alto) * 1.05f;
    T.yaw = -0.6f;
    T.pitch = 0.95f;
    T.selUid = T.arrastrandoUid = 0;
    T.deshacer.clear();
    T.combate = false;
    T.orden.clear();
    T.herr = H_MOVER;
    T.medirX0 = -1;
    dados3d::Limpiar();
    figuras::Olvidar();
}

// ------------------------------------------------------------- combate
static void LanzarDesde(App& a, int uidOrigen, const ResultadoTirada& r, std::function<void()> fin);

static void IniciarCombate(App& a) {
    Escena& e = E(a);
    T.orden.clear();
    Registrar(tr("— Tiradas de iniciativa —"), ORO);
    for (auto& p : e.piezas) {
        if (!EsFicha(p) || (PVDe(a, p) <= 0 && p.pjId.empty())) continue;
        int bono = p.ini;
        if (Personaje* pj = PJDe(a, p)) bono = pj->Iniciativa();
        int d = Tirar(20);
        T.orden.push_back({p.uid, d + bono});
        ResultadoTirada r;
        r.valida = true;
        r.dados.push_back({20, d, false});
        std::string linea = p.nombre + tr(": iniciativa ") + std::to_string(d) + ConSigno(bono) + " = " + std::to_string(d + bono);
        LanzarDesde(a, p.uid, r, [linea]() { Registrar(linea); });
    }
    std::stable_sort(T.orden.begin(), T.orden.end(), [](auto& x, auto& y) { return x.ini > y.ini; });
    T.combate = !T.orden.empty();
    T.turno = 0;
    T.ronda = 1;
    if (T.combate) {
        int i = IndiceUid(e, T.orden[0].uid);
        T.movRestante = i >= 0 ? VelocidadDe(a, e.piezas[i]) : 0;
        Registrar(tr("Ronda ") + "1", ORO);
    }
}

static void SiguienteTurno(App& a) {
    if (!T.combate || T.orden.empty()) return;
    T.turno++;
    if (T.turno >= (int)T.orden.size()) {
        T.turno = 0;
        T.ronda++;
        Registrar(tr("Ronda ") + std::to_string(T.ronda), ORO);
    }
    int i = IndiceUid(E(a), T.orden[T.turno].uid);
    if (i >= 0) {
        T.movRestante = VelocidadDe(a, E(a).piezas[i]);
        T.selUid = T.orden[T.turno].uid;
    }
}

// --------------------------------------------------------- tirar dados
// El resultado se decide aquí (reglas.cpp); los dados ruedan por el tablero y, al detenerse,
// se anota la tirada y se aplica su efecto.
static Camera3D* g_cam = nullptr;

static void LanzarDesde(App& a, int uidOrigen, const ResultadoTirada& r, std::function<void()> fin) {
    Escena& e = E(a);
    Vector3 hacia = g_cam ? g_cam->target : Vector3{e.ancho * 0.5f, 0, e.alto * 0.5f};
    hacia.x = std::clamp(hacia.x, 1.0f, e.ancho - 1.0f);
    hacia.z = std::clamp(hacia.z, 1.0f, e.alto - 1.0f);
    Vector3 desde;
    int i = IndiceUid(e, uidOrigen);
    if (i >= 0) {
        desde = render::PosicionPieza(e, e.piezas[i], e.piezas[i].x, e.piezas[i].z);
        desde.y += 1.4f;
        // tirar hacia delante de la ficha, hacia la cámara
        Vector3 d = Vector3Subtract(g_cam ? g_cam->position : hacia, desde);
        d.y = 0;
        hacia = Vector3Add(desde, Vector3Scale(Vector3Normalize(d), 2.5f));
    } else {
        // desde el lado de la mesa más cercano a la cámara
        Vector3 c = g_cam ? g_cam->position : Vector3{0, 0, 0};
        Vector3 d = Vector3Normalize(Vector3{c.x - hacia.x, 0, c.z - hacia.z});
        desde = Vector3Add(hacia, Vector3Scale(d, 4));
        desde.y = 2.5f;
    }
    desde.x = std::clamp(desde.x, 0.5f, e.ancho - 0.5f);
    desde.z = std::clamp(desde.z, 0.5f, e.alto - 0.5f);
    dados3d::Lanzar(r, desde, hacia, std::move(fin));
}

static void TirarYRegistrar(App& a, const std::string& etiqueta, const std::string& expr, int uidOrigen = 0) {
    ResultadoTirada r = TirarExpresion(expr, (Ventaja)T.ventaja);
    if (!r.valida) {
        Aviso(tr("Expresión no válida: ") + expr, ROJO);
        return;
    }
    Color c = r.natural20 ? Color{255, 215, 80, 255} : (r.natural1 ? ROJO : TEXTO);
    std::string extra = r.natural20 ? tr("  ¡20 natural!") : (r.natural1 ? tr("  1 natural") : std::string());
    std::string v = T.ventaja == 1 ? tr(" (ventaja)") : (T.ventaja == 2 ? tr(" (desventaja)") : std::string());
    std::string linea = etiqueta + v + ": " + r.detalle + extra;
    LanzarDesde(a, uidOrigen, r, [linea, c]() { Registrar(linea, c); });
}

// ------------------------------------------------------------ paneles
static void PanelIzquierdo(App& a, Rectangle r) {
    Escena& e = E(a);
    Panel(r);
    Rectangle in{r.x + 8, r.y + 8, r.width - 16, r.height - 16};
    ComenzarScroll(in, T.scrollIzq);
    float x = in.x + 4, w = in.width - 14, y = in.y - ScrollY(T.scrollIzq);
    auto Titulo = [&](const std::string& t) {
        y += 6;
        Texto(t, x, y, 15, ORO, true);
        y += 24;
    };
    Titulo(tr("HERRAMIENTAS"));
    float bw = (w - 8) / 3;
    if (Boton({x, y, bw, 32}, tr("Mover"), T.herr == H_MOVER)) T.herr = H_MOVER;
    if (Boton({x + bw + 4, y, bw, 32}, tr("Medir"), T.herr == H_MEDIR)) T.herr = H_MEDIR;
    if (Boton({x + 2 * (bw + 4), y, bw, 32}, tr("Borrar"), T.herr == H_BORRAR, ROJO)) T.herr = H_BORRAR;
    y += 40;

    Titulo(tr("TERRENO"));
    float tw = (w - 4) / 2;
    for (int t = 0; t < N_TERRENO; t++) {
        Rectangle b{x + (t % 2) * (tw + 4), y + (t / 2) * 34, tw, 30};
        if (Boton(b, std::string("   ") + tr(NOMBRE_TERRENO[t]), T.herr == H_PINTAR && T.terreno == t)) {
            T.herr = H_PINTAR;
            T.terreno = t;
        }
        DrawRectangleRounded({b.x + 6, b.y + 7, 16, 16}, 0.3f, 4, render::ColorTerreno(t));
        if (render::TerrenoDificil(t)) Texto("×2", b.x + b.width - 22, b.y + 8, 12, TENUE);
    }
    y += (N_TERRENO / 2) * 34 + 4;
    if (Boton({x, y, tw, 30}, tr("▲ Elevar"), T.herr == H_ELEVAR)) T.herr = H_ELEVAR;
    if (Boton({x + tw + 4, y, tw, 30}, tr("▼ Hundir"), T.herr == H_HUNDIR)) T.herr = H_HUNDIR;
    y += 36;
    Texto(tr("Pincel"), x, y + 6, 15, TENUE);
    for (int i = 0; i < 3; i++) {
        int n = 1 + i * 2;
        if (Boton({x + 60 + i * 56, y, 50, 28}, std::to_string(n) + "×" + std::to_string(n), T.pincel == n)) T.pincel = n;
    }
    y += 38;

    Titulo(tr("PERSONAJES DE LA CAMPAÑA"));
    if (a.campana.personajes.empty()) {
        Texto(tr("Crea personajes en la campaña."), x, y, 14, TENUE);
        y += 22;
    }
    for (auto& pj : a.campana.personajes) {
        bool enTablero = false;
        for (auto& p : e.piezas) enTablero |= p.pjId == pj.id;
        bool activo = T.herr == H_COLOCAR && T.pjColocar == pj.id;
        std::string t = pj.nombre + "  (" + tr(pj.raza) + " " + std::to_string(pj.nivel) + ")";
        if (Boton({x, y, w, 30}, (enTablero ? "● " : "+ ") + t, activo, AZUL)) {
            if (enTablero) {
                for (auto& p : e.piezas)
                    if (p.pjId == pj.id) {
                        T.selUid = p.uid;
                        T.objetivo = render::PosicionPieza(e, p, p.x, p.z);
                    }
                T.herr = H_MOVER;
            } else {
                T.herr = H_COLOCAR;
                T.pjColocar = pj.id;
                T.modeloColocar = pj.modelo;
            }
        }
        y += 34;
    }

    for (int deco = 0; deco < 2; deco++) {
        Titulo(deco ? tr("DECORADO") : tr("CRIATURAS (SRD)"));
        int k = 0;
        for (auto& m : Catalogo()) {
            if (m.ficha == (deco == 1)) continue;
            Rectangle b{x + (k % 2) * (tw + 4), y + (k / 2) * 34, tw, 30};
            if (Boton(b, tr(m.nombre), T.herr == H_COLOCAR && T.pjColocar.empty() && T.modeloColocar == m.id)) {
                T.herr = H_COLOCAR;
                T.modeloColocar = m.id;
                T.pjColocar.clear();
            }
            k++;
        }
        y += ((k + 1) / 2) * 34 + 4;
    }

    Titulo(tr("BANDOS"));
    for (int b = 0; b < N_BANDO; b++) {
        DrawRectangleRounded({x, y + 8, 14, 14}, 0.4f, 4, render::ColorBando(b));
        CampoTexto({x + 22, y, w - 22, 30}, e.nombreBando[b], 40);
        y += 34;
    }
    Titulo(tr("TAMAÑO DEL TABLERO"));
    static int nw = 0, nh = 0;
    if (nw == 0) { nw = e.ancho; nh = e.alto; }
    Numero({x, y, tw, 30}, nw, 8, 120);
    Numero({x + tw + 4, y, tw, 30}, nh, 8, 120);
    y += 34;
    if (Boton({x, y, w, 30}, tr("Aplicar ") + std::to_string(nw) + "×" + std::to_string(nh) + tr(" casillas"))) {
        Instantanea(a);
        e.Redimensionar(nw, nh);
        e.piezas.erase(std::remove_if(e.piezas.begin(), e.piezas.end(),
                                      [&](const Pieza& p) { return !e.Dentro(p.x, p.z); }),
                       e.piezas.end());
    }
    y += 40;
    TerminarScroll(in, T.scrollIzq, y + ScrollY(T.scrollIzq) - in.y);
}

static void PanelSeleccion(App& a, float x, float& y, float w) {
    Escena& e = E(a);
    int si = IndiceUid(e, T.selUid);
    if (si < 0) return;
    Pieza& p = e.piezas[si];
    Personaje* pj = PJDe(a, p);
    bool ficha = EsFicha(p);
    Texto(ficha ? tr("FICHA SELECCIONADA") : tr("DECORADO"), x, y, 15, ORO, true);
    y += 24;
    if (ficha) {
        if (pj) {
            Texto(pj->nombre, x, y, 20, TEXTO, true);
            y += 26;
            Texto(tr(pj->raza) + " · " + tr(pj->clase) + tr(" · nivel ") + std::to_string(pj->nivel), x, y, 14, TENUE);
            if (Boton({x + w - 90, y - 28, 90, 28}, tr("Ficha"))) {
                a.pjEditando = pj->id;
                a.campanaFicha = &a.campana;
                a.volverDeFicha = P_TABLERO;
                a.pantalla = P_FICHA;
            }
            y += 24;
        } else {
            CampoTexto({x, y, w, 32}, p.nombre, 60);
            y += 40;
        }
        // bando
        float bw = (w - 12) / 4;
        for (int b = 0; b < N_BANDO; b++) {
            Rectangle rb{x + b * (bw + 4), y, bw, 26};
            if (Boton(rb, "", p.bando == b, render::ColorBando(b))) p.bando = (uint8_t)b;
            DrawRectangleRounded({rb.x + 6, rb.y + 7, 12, 12}, 0.4f, 4, render::ColorBando(b));
            std::string nb = tr(e.nombreBando[b]);
            // recortar por caracteres UTF-8 hasta que quepa
            while (!nb.empty() && AnchoTexto(nb, 12) > bw - 26) {
                nb.pop_back();
                while (!nb.empty() && ((unsigned char)nb.back() & 0xC0) == 0x80) nb.pop_back();
                if (!nb.empty() && ((unsigned char)nb.back() & 0xC0) == 0xC0) nb.pop_back();
            }
            Texto(nb, rb.x + 22, rb.y + 5, 12, p.bando == b ? FONDO : TENUE);
        }
        y += 34;
        // puntos de golpe
        int pv = PVDe(a, p), max = std::max(1, PVMaxDe(a, p));
        float f = std::clamp((float)pv / max, 0.0f, 1.0f);
        DrawRectangleRounded({x, y, w, 24}, 0.4f, 4, PANEL2);
        DrawRectangleRounded({x, y, w * f, 24}, 0.4f, 4, f > 0.5f ? VERDE : (f > 0.25f ? ORO : ROJO));
        std::string t = tr("PG ") + std::to_string(pv) + " / " + std::to_string(max);
        if (pj && pj->pvTemporales) t += "  (+" + std::to_string(pj->pvTemporales) + tr(" temp.)");
        TextoCentrado(t, {x, y, w, 24}, 15, TEXTO, true);
        y += 30;
        Numero({x, y, 110, 30}, T.cantidad, 1, 999);
        if (Boton({x + 116, y, (w - 120) / 2 - 2, 30}, tr("Dañar"), false, ROJO)) Danar(a, p, T.cantidad);
        if (Boton({x + 116 + (w - 120) / 2 + 2, y, (w - 120) / 2 - 2, 30}, tr("Curar"), false, VERDE)) Curar(a, p, T.cantidad);
        y += 36;
        if (pj) {
            if (Boton({x, y, w * 0.5f - 2, 26}, tr("+ PG temporales"))) pj->pvTemporales = std::max(pj->pvTemporales, T.cantidad);
            Texto(tr("CA ") + std::to_string(pj->CA()) + tr("   Ini ") + ConSigno(pj->Iniciativa()), x + w * 0.5f + 8, y + 4, 15, TEXTO);
            y += 32;
            if (PVDe(a, p) == 0) {
                // Salvaciones de muerte (SRD): 10+ éxito, 1 = dos fallos, 20 = recupera 1 PG
                Texto(tr("Salvaciones de muerte"), x, y, 15, ROJO, true);
                y += 22;
                std::string ex, fa;
                for (int i = 0; i < 3; i++) {
                    ex += i < pj->salvMuerteExitos ? "● " : "○ ";
                    fa += i < pj->salvMuerteFallos ? "● " : "○ ";
                }
                Texto(tr("Éxitos ") + ex, x, y, 15, VERDE);
                Texto(tr("Fallos ") + fa, x + w / 2, y, 15, ROJO);
                y += 24;
                if (pj->salvMuerteFallos >= 3) {
                    Texto(tr("✗ Ha muerto"), x, y, 17, ROJO, true);
                    y += 26;
                } else if (pj->salvMuerteExitos >= 3) {
                    Texto(tr("Estable (inconsciente)"), x, y, 16, VERDE);
                    y += 26;
                } else if (Boton({x, y, w, 30}, tr("Tirar salvación de muerte"), false, ORO, !dados3d::HayDadosRodando())) {
                    int d = Tirar(20);
                    ResultadoTirada r;
                    r.valida = true;
                    r.dados.push_back({20, d, false});
                    std::string pjId = pj->id;
                    int uid = p.uid;
                    App* ap = &a;
                    LanzarDesde(a, p.uid, r, [ap, pjId, uid, d]() {
                        Personaje* pj = ap->campana.BuscarPJ(pjId);
                        int pi = IndiceUid(ap->escena, uid);
                        if (!pj || pi < 0) return;
                        Pieza& p = ap->escena.piezas[pi];
                        if (d == 20) {
                            Curar(*ap, p, 1);
                            Registrar(pj->nombre + tr(": salvación de muerte 20 → recupera 1 PG"), Color{255, 215, 80, 255});
                        } else if (d == 1) {
                            pj->salvMuerteFallos = std::min(3, pj->salvMuerteFallos + 2);
                            Registrar(pj->nombre + tr(": salvación de muerte 1 → dos fallos"), ROJO);
                        } else if (d >= 10) {
                            pj->salvMuerteExitos++;
                            Registrar(pj->nombre + tr(": salvación de muerte ") + std::to_string(d) + tr(" → éxito"), VERDE);
                        } else {
                            pj->salvMuerteFallos++;
                            Registrar(pj->nombre + tr(": salvación de muerte ") + std::to_string(d) + tr(" → fallo"), ROJO);
                        }
                    });
                    y += 36;
                } else {
                    y += 36;
                }
            }
            // pruebas y salvaciones
            Texto(tr("Pruebas / salvaciones"), x, y, 14, TENUE);
            y += 20;
            float cw = (w - 10) / 6;
            for (int c = 0; c < N_CAR; c++) {
                int mod = pj->Mod((Car)c), sal = pj->Salvacion((Car)c);
                if (Boton({x + c * (cw + 2), y, cw, 26}, tr(ABREV_CAR[c]) + ConSigno(mod)))
                    TirarYRegistrar(a, pj->nombre + tr(": prueba de ") + tr(NOMBRE_CAR[c]), "1d20" + ConSigno(mod - 2 * pj->cansancio), p.uid);
                if (Boton({x + c * (cw + 2), y + 30, cw, 26}, ConSigno(sal)))
                    TirarYRegistrar(a, pj->nombre + tr(": salvación de ") + tr(NOMBRE_CAR[c]), "1d20" + ConSigno(sal - 2 * pj->cansancio), p.uid);
            }
            y += 64;
        } else {
            Texto(tr("PG máx."), x, y + 7, 14, TENUE);
            Numero({x + 62, y, 120, 28}, p.pvMax, 1, 9999);
            Texto(tr("CA"), x + 196, y + 7, 14, TENUE);
            Numero({x + 222, y, w - 222, 28}, p.ca, 1, 30);
            y += 34;
            Texto(tr("Inic."), x, y + 7, 14, TENUE);
            Numero({x + 62, y, 120, 28}, p.ini, -5, 20);
            Texto(tr("Vel."), x + 196, y + 7, 14, TENUE);
            NumeroF({x + 222, y, w - 222, 28}, p.velocidad, 0, 36, 1.5f);
            y += 34;
            if (Boton({x, y, w, 26}, tr("Tirar iniciativa (d20") + ConSigno(p.ini) + ")"))
                TirarYRegistrar(a, p.nombre + tr(": iniciativa"), "1d20" + ConSigno(p.ini), p.uid);
            y += 32;
        }
        Texto(tr("Tamaño"), x, y + 6, 14, TENUE);
        static const char* tams[] = {"", "Mediano", "Grande", "Enorme", "Gargant."};
        Numero({x + 62, y, 110, 28}, p.tam, 1, 4);
        Texto(NombreTamano(tams[p.tam]), x + 180, y + 6, 14, TENUE);
        y += 36;
        // estados
        Texto(tr("Estados"), x, y, 14, TENUE);
        y += 20;
        float ew = (w - 4) / 2;
        for (int s = 0; s < N_ESTADO; s++) {
            bool on = p.estados & (1u << s);
            if (Boton({x + (s % 2) * (ew + 4), y + (s / 2) * 28, ew, 25}, tr(NOMBRE_ESTADO[s]), on, ROJO)) p.estados ^= 1u << s;
        }
        y += ((N_ESTADO + 1) / 2) * 28 + 6;
        if (pj) {
            Texto(tr("Cansancio"), x, y + 6, 14, TENUE);
            Numero({x + 90, y, 120, 28}, pj->cansancio, 0, CANSANCIO_MAX);
            y += 34;
        }
    }
    float bw = (w - 8) / 3;
    if (figuras::Registrada(p.uid)) {
        // animaciones de la figura
        if (Boton({x, y, bw, 30}, tr("Atacar"))) figuras::Reproducir(p.uid, figuras::ATACAR);
        if (Boton({x + bw + 4, y, bw, 30}, tr("Hablar"))) figuras::Reproducir(p.uid, figuras::HABLAR);
        if (Boton({x + 2 * (bw + 4), y, bw, 30}, tr("Interactuar"))) figuras::Reproducir(p.uid, figuras::INTERACTUAR);
        y += 36;
    }
    if (Boton({x, y, bw, 30}, tr("Rotar (R)"))) p.rot = (p.rot + 1) & 3;
    if (Boton({x + bw + 4, y, bw, 30}, tr("Duplicar")) && p.pjId.empty()) {
        Instantanea(a);
        Pieza c = e.piezas[si];
        c.uid = 0;
        c.x = std::min(e.ancho - 1, c.x + 1);
        e.piezas.push_back(c);
        AsegurarUids(e);
        T.selUid = e.piezas.back().uid;
        return;
    }
    if (Boton({x + 2 * (bw + 4), y, bw, 30}, tr("Quitar"), false, ROJO)) {
        Instantanea(a);
        QuitarDeCombate(p.uid);
        e.piezas.erase(e.piezas.begin() + si);
        T.selUid = 0;
        return;
    }
    y += 36;
    bool oc = p.oculta;
    if (Casilla({x, y, w, 26}, tr("Oculta a los jugadores"), oc)) p.oculta = oc;
    y += 36;
    Separador(x, y, w);
    y += 10;
}

static void PanelCombate(App& a, float x, float& y, float w) {
    Escena& e = E(a);
    Texto(tr("COMBATE"), x, y, 15, ORO, true);
    y += 24;
    if (!T.combate) {
        if (Boton({x, y, w, 34}, tr("⚔ Iniciar combate (tirar iniciativa)"), true)) IniciarCombate(a);
        y += 44;
        Separador(x, y, w);
        y += 10;
        return;
    }
    Texto(tr("Ronda ") + std::to_string(T.ronda), x, y, 18, TEXTO, true);
    Texto(tr("Mov. restante: ") + Metros(std::max(0.0f, T.movRestante)), x + 110, y + 2, 15,
          T.movRestante > 0 ? VERDE : ROJO);
    y += 28;
    for (int i = 0; i < (int)T.orden.size(); i++) {
        int pi = IndiceUid(e, T.orden[i].uid);
        if (pi < 0) continue;
        Pieza& p = e.piezas[pi];
        bool actual = i == T.turno;
        Rectangle r{x, y, w, 28};
        if (Boton(r, "", actual, render::ColorBando(p.bando))) {
            T.selUid = p.uid;
            T.objetivo = render::PosicionPieza(e, p, p.x, p.z);
        }
        Color tc = actual ? FONDO : (PVDe(a, p) <= 0 ? TENUE : TEXTO);
        Texto(std::to_string(T.orden[i].ini), r.x + 8, r.y + 5, 15, tc, true);
        std::string nom = p.nombre;
        if (p.oculta) nom += tr(" (oculto)");
        Texto(nom, r.x + 40, r.y + 5, 15, tc);
        Texto(std::to_string(PVDe(a, p)) + tr(" PG"), r.x + w - 60, r.y + 5, 14, tc);
        y += 31;
    }
    y += 4;
    float bw = (w - 8) / 3;
    if (Boton({x, y, bw, 32}, tr("Siguiente"), true)) SiguienteTurno(a);
    if (Boton({x + bw + 4, y, bw, 32}, tr("Correr"))) {
        int pi = IndiceUid(e, T.orden[T.turno].uid);
        if (pi >= 0) T.movRestante += VelocidadDe(a, e.piezas[pi]);
        Registrar(tr("Acción de correr: +") + Metros(pi >= 0 ? VelocidadDe(a, e.piezas[pi]) : 0) + tr(" de movimiento"));
    }
    if (Boton({x + 2 * (bw + 4), y, bw, 32}, tr("Terminar"), false, ROJO)) {
        T.combate = false;
        T.orden.clear();
        Registrar(tr("Fin del combate"), ORO);
    }
    y += 42;
    Separador(x, y, w);
    y += 10;
}

static void PanelDados(App& a, float x, float& y, float w) {
    int origen = T.selUid;  // si hay una ficha seleccionada, tira ella
    Texto(tr("DADOS"), x, y, 15, ORO, true);
    y += 24;
    static const int caras[] = {4, 6, 8, 10, 12, 20, 100};
    float dw = (w - 6 * 4) / 7;
    for (int i = 0; i < 7; i++)
        if (Boton({x + i * (dw + 4), y, dw, 30}, "d" + std::to_string(caras[i])))
            TirarYRegistrar(a, "d" + std::to_string(caras[i]), "1d" + std::to_string(caras[i]), origen);
    y += 36;
    bool enter = CampoTexto({x, y, w - 80, 32}, T.expr, 40);
    if (Boton({x + w - 74, y, 74, 32}, tr("Tirar"), true) || enter) TirarYRegistrar(a, T.expr, T.expr, origen);
    y += 38;
    const std::vector<std::string> v = {tr("Normal"), tr("Con ventaja"), tr("Con desventaja")};
    Selector({x, y, w, 30}, v, T.ventaja);
    y += 40;
    for (auto& r : T.registro) {
        float h = TextoAjustado(r.texto, {x, y, w, 60}, 14, r.color);
        y += h + 4;
    }
}

static void PanelDerecho(App& a, Rectangle r) {
    Panel(r);
    Rectangle in{r.x + 8, r.y + 8, r.width - 16, r.height - 16};
    ComenzarScroll(in, T.scrollDer);
    float x = in.x + 4, w = in.width - 14, y = in.y - ScrollY(T.scrollDer);
    PanelSeleccion(a, x, y, w);
    PanelCombate(a, x, y, w);
    PanelDados(a, x, y, w);
    TerminarScroll(in, T.scrollDer, y + ScrollY(T.scrollDer) - in.y + 10);
}

// ---------------------------------------------------------- pantalla
void PantallaTablero(App& app) {
    Escena& e = app.escena;
    AsegurarUids(e);
    float W = (float)GetScreenWidth(), H = (float)GetScreenHeight();
    const float barra = 50, izqW = 270, derW = 340;
    Rectangle rIzq{8, barra + 6, izqW, H - barra - 14};
    Rectangle rDer{W - derW - 8, barra + 6, derW, H - barra - 14};
    bool libre = !RatonEnUI() && !T.ayuda;
    bool teclas = !EscribiendoTexto();

    ActualizarCamara(libre);
    g_cam = &T.cam;
    dados3d::Actualizar(e, GetFrameTime());
    Ray ray = GetScreenToWorldRay(GetMousePosition(), T.cam);
    int cx = -1, cz = -1;
    bool hayCelda = CeldaBajoRaton(e, ray, cx, cz);
    int piezaHover = PiezaBajoRaton(e, ray, false);

    // ---------------------------------------------------------- teclado
    bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
    if (teclas) {
        if (ctrl && IsKeyPressed(KEY_Z) && !T.deshacer.empty()) {
            e = T.deshacer.back();
            T.deshacer.pop_back();
            AsegurarUids(e);
            // los uid se conservan en las instantáneas; el combate sigue válido si las piezas existen
            T.orden.erase(std::remove_if(T.orden.begin(), T.orden.end(), [&](auto& t) { return IndiceUid(e, t.uid) < 0; }),
                          T.orden.end());
            if (T.orden.empty()) T.combate = false;
            else T.turno %= (int)T.orden.size();
        }
        if (ctrl && IsKeyPressed(KEY_S)) {
            app.GuardarEscenario();
            app.GuardarCampana();
            Aviso(tr("Escenario guardado"));
        }
        if (IsKeyPressed(KEY_R)) {
            int si = IndiceUid(e, T.selUid);
            if (T.herr == H_COLOCAR) T.rotColocar = (T.rotColocar + 1) & 3;
            else if (si >= 0) e.piezas[si].rot = (e.piezas[si].rot + 1) & 3;
        }
        if (IsKeyPressed(KEY_DELETE)) {
            int si = IndiceUid(e, T.selUid);
            if (si >= 0) {
                Instantanea(app);
                QuitarDeCombate(T.selUid);
                e.piezas.erase(e.piezas.begin() + si);
                T.selUid = 0;
            }
        }
        if (IsKeyPressed(KEY_ESCAPE)) {
            T.herr = H_MOVER;
            T.selUid = 0;
            T.ayuda = false;
        }
        if (IsKeyPressed(KEY_V) && !ctrl) T.vistaJugadores = !T.vistaJugadores;
        if (IsKeyPressed(KEY_N) && !ctrl) T.notas = !T.notas;
        if (IsKeyPressed(KEY_G)) T.cuadricula = !T.cuadricula;
        if (IsKeyPressed(KEY_F1) || IsKeyPressed(KEY_H)) T.ayuda = !T.ayuda;
        if (IsKeyPressed(KEY_SPACE)) SiguienteTurno(app);
    }

    // --------------------------------------------------------- ratón
    auto Pincel = [&](auto fn) {
        int r = T.pincel / 2;
        for (int dz = -r; dz <= r; dz++)
            for (int dx = -r; dx <= r; dx++)
                if (e.Dentro(cx + dx, cz + dz)) fn(e.At(cx + dx, cz + dz));
    };
    int arr = IndiceUid(e, T.arrastrandoUid);
    int destX = cx, destZ = cz;
    if (arr >= 0) {
        int t = e.piezas[arr].tam;
        destX = std::clamp(cx - (t - 1) / 2, 0, e.ancho - t);
        destZ = std::clamp(cz - (t - 1) / 2, 0, e.alto - t);
    }
    bool turnoDeArrastrada = arr >= 0 && T.combate && !T.orden.empty() && T.orden[T.turno].uid == T.arrastrandoUid;
    std::vector<std::pair<int, int>> camino;
    float coste = 0;
    if (arr >= 0 && hayCelda) coste = CosteCamino(e, e.piezas[arr].x, e.piezas[arr].z, destX, destZ, &camino);

    if (libre && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        switch (T.herr) {
            case H_MOVER:
                if (piezaHover >= 0) {
                    T.selUid = e.piezas[piezaHover].uid;
                    T.arrastrandoUid = T.selUid;
                    T.antesDeArrastrar = e;
                } else {
                    T.selUid = 0;
                }
                break;
            case H_MEDIR:
                if (hayCelda) { T.medirX0 = T.medirX1 = cx; T.medirZ0 = T.medirZ1 = cz; }
                break;
            case H_BORRAR:
                if (piezaHover >= 0) {
                    Instantanea(app);
                    QuitarDeCombate(e.piezas[piezaHover].uid);
                    e.piezas.erase(e.piezas.begin() + piezaHover);
                }
                break;
            case H_PINTAR:
                if (hayCelda) { Instantanea(app); T.pintando = true; }
                break;
            case H_ELEVAR:
            case H_HUNDIR:
                if (hayCelda) {
                    Instantanea(app);
                    int d = T.herr == H_ELEVAR ? 1 : -1;
                    Pincel([&](Celda& c) { c.altura = (int8_t)std::clamp(c.altura + d, 0, ALTURA_MAX); });
                }
                break;
            case H_COLOCAR:
                if (hayCelda) {
                    Instantanea(app);
                    Pieza p;
                    p.x = cx;
                    p.z = cz;
                    p.rot = T.rotColocar;
                    if (!T.pjColocar.empty()) {
                        Personaje* pj = app.campana.BuscarPJ(T.pjColocar);
                        if (pj) {
                            p.modelo = pj->modelo;
                            p.nombre = pj->nombre;
                            p.pjId = pj->id;
                            p.bando = BANDO_A;
                            const Raza* rz = app.campana.BuscarRaza(pj->raza);
                            p.velocidad = pj->Velocidad(rz);
                            if (rz && rz->tamano == "Grande") p.tam = 2;
                        }
                        T.herr = H_MOVER;  // un personaje solo se coloca una vez
                    } else if (const InfoModelo* info = BuscarModelo(T.modeloColocar)) {
                        p.modelo = info->id;
                        p.nombre = info->ficha ? tr(info->nombre) : "";
                        p.tam = info->tam;
                        p.bando = info->bando;
                        p.pv = p.pvMax = info->pv;
                        p.ca = info->ca;
                        p.ini = info->ini;
                        p.velocidad = info->velocidad;
                        if (info->ficha) {
                            // numerar criaturas repetidas: "Orco 2"
                            int n = 1;
                            for (auto& o : e.piezas) n += o.modelo == info->id;
                            if (n > 1) p.nombre += " " + std::to_string(n);
                        }
                    }
                    p.x = std::clamp(p.x, 0, e.ancho - p.tam);
                    p.z = std::clamp(p.z, 0, e.alto - p.tam);
                    if (!p.modelo.empty()) {
                        e.piezas.push_back(p);
                        AsegurarUids(e);
                        if (EsFicha(p)) T.selUid = e.piezas.back().uid;
                    }
                }
                break;
        }
    }
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        if (T.herr == H_PINTAR && T.pintando && hayCelda) Pincel([&](Celda& c) { c.terreno = (uint8_t)T.terreno; });
        if (T.herr == H_MEDIR && hayCelda && T.medirX0 >= 0) { T.medirX1 = cx; T.medirZ1 = cz; }
    }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        T.pintando = false;
        if (arr >= 0) {
            Pieza& p = e.piezas[arr];
            if (hayCelda && (destX != p.x || destZ != p.z)) {
                T.deshacer.push_back(T.antesDeArrastrar);
                if (turnoDeArrastrada) {
                    T.movRestante -= coste;
                    if (T.movRestante < 0) Aviso(p.nombre + tr(" supera su movimiento (") + Metros(-T.movRestante) + tr(" de más)"), ROJO);
                }
                p.x = destX;
                p.z = destZ;
            }
        }
        T.arrastrandoUid = 0;
    }

    // ------------------------------------------------------------ 3D
    render::PrepararFrame(T.cam);
    BeginMode3D(T.cam);
    render::OpcionesDibujo op;
    op.vistaJugadores = T.vistaJugadores;
    op.seleccion = IndiceUid(e, T.selUid);
    op.arrastrando = arr;
    op.cuadricula = T.cuadricula;
    if (T.combate && !T.orden.empty()) op.turnoActual = IndiceUid(e, T.orden[T.turno].uid);
    // figuras animadas de los personajes jugadores
    for (auto& p : e.piezas) {
        Personaje* pj = PJDe(app, p);
        if (!pj) continue;
        const Raza* rz = app.campana.BuscarRaza(pj->raza);
        std::string cuerpo = figuras::CuerpoDeRaza(rz ? rz->modelo : "", pj->raza, pj->sexo);
        if (cuerpo.empty()) continue;
        figuras::Registrar(p.uid, cuerpo, figuras::EquipoDe(*pj));
        figuras::FijarCaido(p.uid, PVDe(app, p) <= 0);
    }
    for (auto& [uid, an] : T.pendientes) figuras::Reproducir(uid, (figuras::Anim)an);
    T.pendientes.clear();
    render::DibujarTablero(e, op);

    if (hayCelda && libre) {
        int r = (T.herr == H_PINTAR || T.herr == H_ELEVAR || T.herr == H_HUNDIR) ? T.pincel / 2 : 0;
        for (int dz = -r; dz <= r; dz++)
            for (int dx = -r; dx <= r; dx++)
                if (e.Dentro(cx + dx, cz + dz)) {
                    float h = e.AlturaCelda(cx + dx, cz + dz);
                    DrawCubeWires({cx + dx + 0.5f, h + 0.01f, cz + dz + 0.5f}, 0.98f, 0.02f, 0.98f, Color{255, 230, 120, 255});
                }
        if (T.herr == H_COLOCAR) {
            Pieza g;
            g.modelo = T.modeloColocar;
            g.x = cx;
            g.z = cz;
            g.rot = T.rotColocar;
            if (const InfoModelo* info = BuscarModelo(g.modelo)) g.tam = T.pjColocar.empty() ? info->tam : 1;
            g.bando = T.pjColocar.empty() ? (BuscarModelo(g.modelo) ? BuscarModelo(g.modelo)->bando : NEUTRAL) : BANDO_A;
            render::DibujarPieza(e, g, Color{255, 255, 255, 140}, false, false);
        }
    }
    if (arr >= 0 && hayCelda) {
        bool excede = turnoDeArrastrada && coste > T.movRestante;
        for (auto& [px, pz] : camino)
            render::Cubo({px + 0.5f, e.AlturaCelda(px, pz) + 0.02f, pz + 0.5f}, {0.4f, 0.03f, 0.4f},
                         excede ? Color{220, 60, 50, 255} : Color{240, 210, 90, 255});
        Pieza g = e.piezas[arr];
        g.x = destX;
        g.z = destZ;
        render::DibujarPieza(e, g, Color{255, 255, 255, 255}, true, false, 0.15f);
    }
    dados3d::Dibujar3D();
    if (T.herr == H_MEDIR && T.medirX0 >= 0) {
        Vector3 a{T.medirX0 + 0.5f, e.AlturaCelda(T.medirX0, T.medirZ0) + 0.3f, T.medirZ0 + 0.5f};
        Vector3 b{T.medirX1 + 0.5f, e.AlturaCelda(T.medirX1, T.medirZ1) + 0.3f, T.medirZ1 + 0.5f};
        DrawLine3D(a, b, Color{255, 230, 120, 255});
        DrawSphere(a, 0.08f, ORO);
        DrawSphere(b, 0.08f, ORO);
    }
    EndMode3D();

    // ------------------------------------------------ etiquetas 2D
    Vector3 fwd = Vector3Normalize(Vector3Subtract(T.cam.target, T.cam.position));
    for (int i = 0; i < (int)e.piezas.size(); i++) {
        const Pieza& p = e.piezas[i];
        if (!EsFicha(p) || (p.oculta && T.vistaJugadores)) continue;
        Vector3 w = render::PosicionPieza(e, p, p.x, p.z);
        w.y += render::AlturaPieza(p) + 0.35f;
        if (Vector3DotProduct(Vector3Subtract(w, T.cam.position), fwd) < 0.5f) continue;
        Vector2 s = GetWorldToScreen(w, T.cam);
        if (s.x < rIzq.x + rIzq.width || s.x > rDer.x || s.y < barra) continue;
        float tam = std::clamp(300.0f / T.dist, 11.0f, 16.0f);
        std::string nom = p.nombre;
        float nw = AnchoTexto(nom, tam);
        DrawRectangleRounded({s.x - nw / 2 - 5, s.y - tam - 12, nw + 10, tam + 4}, 0.4f, 4, Fade(BLACK, 0.55f));
        Texto(nom, s.x - nw / 2, s.y - tam - 10, tam, p.oculta ? TENUE : TEXTO);
        // los jugadores solo ven la vida exacta de su bando
        int pv = PVDe(app, p), max = std::max(1, PVMaxDe(app, p));
        bool verPV = !T.vistaJugadores || p.bando == BANDO_A;
        float bw = 44;
        DrawRectangle((int)(s.x - bw / 2), (int)(s.y - 6), (int)bw, 5, Fade(BLACK, 0.6f));
        float f = std::clamp((float)pv / max, 0.0f, 1.0f);
        if (verPV) DrawRectangle((int)(s.x - bw / 2), (int)(s.y - 6), (int)(bw * f), 5, f > 0.5f ? VERDE : (f > 0.25f ? ORO : ROJO));
        else if (pv <= 0) Texto(tr("derrotado"), s.x - 26, s.y - 4, 12, ROJO);
        else if (f <= 0.5f) Texto(tr("malherido"), s.x - 26, s.y - 4, 12, ORO);
        if (p.estados) {
            std::string est;
            for (int k = 0; k < N_ESTADO; k++)
                if (p.estados & (1u << k)) est += (est.empty() ? "" : " · ") + tr(NOMBRE_ESTADO[k]);
            Texto(est, s.x - AnchoTexto(est, 12) / 2, s.y + 2, 12, Color{255, 140, 120, 255});
        }
    }
    dados3d::DibujarValores(T.cam);
    if (arr >= 0 && hayCelda) {
        Vector2 m = GetMousePosition();
        std::string t = Metros(coste);
        if (turnoDeArrastrada) t += tr(" / quedan ") + Metros(std::max(0.0f, T.movRestante));
        DrawRectangleRounded({m.x + 16, m.y + 10, AnchoTexto(t, 16) + 16, 26}, 0.4f, 4, Fade(BLACK, 0.7f));
        Texto(t, m.x + 24, m.y + 14, 16, turnoDeArrastrada && coste > T.movRestante ? ROJO : TEXTO);
    }
    if (T.herr == H_MEDIR && T.medirX0 >= 0) {
        int dx = std::abs(T.medirX1 - T.medirX0), dz = std::abs(T.medirZ1 - T.medirZ0);
        int cas = std::max(dx, dz);  // regla de cuadrícula: diagonales cuentan como 1 casilla
        float camino = CosteCamino(e, T.medirX0, T.medirZ0, T.medirX1, T.medirZ1, nullptr);
        std::string t = tr("Distancia: ") + Metros(cas * METROS_CASILLA) + " (" + std::to_string(cas) + tr(" casillas) · a pie: ") +
                        Metros(camino);
        Vector2 m = GetMousePosition();
        DrawRectangleRounded({m.x + 16, m.y + 10, AnchoTexto(t, 16) + 16, 26}, 0.4f, 4, Fade(BLACK, 0.7f));
        Texto(t, m.x + 24, m.y + 14, 16);
    }

    // ------------------------------------------------------- barra
    Panel({0, 0, W, barra}, Color{18, 19, 24, 245});
    if (Boton({10, 8, 130, 34}, tr("← Campaña"))) {
        app.GuardarEscenario();
        app.GuardarCampana();
        app.pantalla = P_CAMPANA;
        return;
    }
    float bx = W - 10;
    auto BotonBarra = [&](const std::string& t, float w, bool act = false) {
        bx -= w + 6;
        return Boton({bx, 8, w, 34}, t, act);
    };
    if (BotonBarra(tr("Ayuda (F1)"), 110, T.ayuda)) T.ayuda = !T.ayuda;
    if (BotonBarra(tr("Glosario (F2)"), 130, glosario::Visible())) glosario::Alternar();
    if (!T.vistaJugadores && BotonBarra(tr("Notas del DM (N)"), 160, T.notas)) T.notas = !T.notas;
    if (BotonBarra(T.vistaJugadores ? tr("Vista: Jugadores (V)") : tr("Vista: GM (V)"), 190, T.vistaJugadores))
        T.vistaJugadores = !T.vistaJugadores;
    if (BotonBarra(tr("Cuadrícula (G)"), 140, T.cuadricula)) T.cuadricula = !T.cuadricula;
    if (BotonBarra(tr("Deshacer"), 100) && !T.deshacer.empty()) {
        e = T.deshacer.back();
        T.deshacer.pop_back();
    }
    if (BotonBarra(tr("Guardar"), 100)) {
        app.GuardarEscenario();
        app.GuardarCampana();
        Aviso(tr("Escenario guardado"));
    }

    {
        // título recortado al hueco libre que dejan los botones
        BeginScissorMode(156, 0, std::max(0, (int)bx - 166), (int)barra);
        Texto(app.campana.nombre + "  ·  " + app.escenario, 156, 14, 19, ORO, true);
        EndScissorMode();
    }
    if (!T.vistaJugadores) {
        PanelIzquierdo(app, rIzq);
        PanelDerecho(app, rDer);
    } else {
        // en vista de jugadores solo queda el orden de iniciativa
        if (T.combate) {
            Rectangle r{W - 280, barra + 10, 270, 40.0f + 30 * T.orden.size()};
            Panel(r);
            Texto(tr("Ronda ") + std::to_string(T.ronda), r.x + 12, r.y + 10, 17, ORO, true);
            float y = r.y + 38;
            for (int i = 0; i < (int)T.orden.size(); i++) {
                int pi = IndiceUid(e, T.orden[i].uid);
                if (pi < 0 || e.piezas[pi].oculta) continue;
                Texto((i == T.turno ? "▶ " : "   ") + e.piezas[pi].nombre, r.x + 12, y, 16,
                      i == T.turno ? ORO : TEXTO);
                y += 30;
            }
        }
    }

    // info de la casilla
    if (hayCelda && libre) {
        const Celda& c = e.At(cx, cz);
        std::string t = tr("Casilla ") + std::to_string(cx + 1) + "," + std::to_string(cz + 1) + " · " +
                        tr(NOMBRE_TERRENO[c.terreno]) + (render::TerrenoDificil(c.terreno) ? tr(" (terreno difícil)") : "") +
                        tr(" · altura ") + Metros(c.altura * ALTO_NIVEL * METROS_CASILLA);
        float x0 = T.vistaJugadores ? 12 : rIzq.x + rIzq.width + 10;
        Texto(t, x0, H - 28, 15, TENUE);
    }

    if (T.notas && !T.vistaJugadores) {
        Rectangle r{W / 2 - 360, barra + 20, 720, H - barra - 80};
        Panel(r, Color{24, 26, 32, 250});
        Texto(tr("Notas del DM") + "  ·  " + app.escenario, r.x + 20, r.y + 14, 20, ORO, true);
        if (Boton({r.x + r.width - 44, r.y + 10, 34, 30}, "X")) T.notas = false;
        CampoTexto({r.x + 16, r.y + 52, r.width - 32, r.height - 68}, e.notas, 20000, true);
        RegistrarZona(r);
    }

    if (T.ayuda) {
        Rectangle r{W / 2 - 330, H / 2 - 250, 660, 500};
        Panel(r, Color{24, 26, 32, 250});
        Texto(tr("Controles"), r.x + 24, r.y + 18, 24, ORO, true);
        TextoAjustado(
            tr("Cámara: clic derecho + arrastrar = girar · rueda = zoom · clic central o WASD = desplazar · Q/E = girar\n\n"
            "Mover: arrastra una ficha con el clic izquierdo. En combate se descuenta el movimiento del personaje "
            "en turno (1,5 m por casilla; terreno difícil y desniveles cuestan el doble).\n\n"
            "R = rotar · Supr = quitar · Ctrl+Z = deshacer · Ctrl+S = guardar · Espacio = siguiente turno\n"
            "V = vista de jugadores (oculta fichas ocultas, paneles del GM y la vida de los enemigos) · G = cuadrícula\n\n"
            "Medir: regla de cuadrícula del SRD, las diagonales cuentan como una casilla.\n\n"
            "Daño: los PG temporales se pierden primero. A 0 PG un personaje cae inconsciente y hace salvaciones de "
            "muerte; si el daño restante iguala o supera sus PG máximos, muere en el acto."),
            {r.x + 24, r.y + 60, r.width - 48, r.height - 80}, 16, TEXTO);
        RegistrarZona(r);
    }
}

// Prepara una situación de prueba: personajes en el tablero, combate iniciado y dados lanzados.
void TableroPrueba(App& app) {
    Escena& e = app.escena;
    int z = 13;
    for (auto& pj : app.campana.personajes) {
        Pieza p;
        p.modelo = pj.modelo;
        p.nombre = pj.nombre;
        p.pjId = pj.id;
        p.bando = BANDO_A;
        p.x = 4;
        p.z = z++;
        e.piezas.push_back(p);
    }
    AsegurarUids(e);
    IniciarCombate(app);
    T.selUid = T.orden.empty() ? 0 : T.orden[0].uid;
    TirarYRegistrar(app, tr("Ataque"), "1d20+5", 0);
    TirarYRegistrar(app, tr("Daño"), "2d6+3", 0);
    T.objetivo = {9, 0, 10};
    T.dist = 15;
}

// Pruebas: acerca la cámara a los personajes jugadores y les da algo que hacer.
void TableroEnfocarPJ(App& app) {
    Escena& e = app.escena;
    for (auto& p : e.piezas)
        if (!p.pjId.empty()) {
            T.objetivo = {p.x + 0.5f, 0.55f, p.z + 1.6f};
            T.dist = getenv("DND_DIST") ? (float)atof(getenv("DND_DIST")) : 4.2f;
            T.yaw = getenv("DND_YAW") ? (float)atof(getenv("DND_YAW")) : 1.9f;
            T.pitch = 0.32f;
            break;
        }
    const char* anim = getenv("DND_ANIM");
    int i = 0;
    for (auto& p : e.piezas)
        if (!p.pjId.empty()) {
            p.rot = 1;
            if (anim) T.pendientes.push_back({p.uid, atoi(anim) + (i++ % 2)});
        }
}
