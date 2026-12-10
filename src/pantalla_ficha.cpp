// Ficha de personaje con los cálculos del SRD 5.2.1.
#include <algorithm>

#include "app.hpp"
#include "figuras.hpp"
#include "render.hpp"
#include "idioma.hpp"
#include "retratos.hpp"
#include "ui.hpp"

using namespace ui;

template <class T>
static std::vector<std::string> Nombres(const std::vector<T>& v) {
    std::vector<std::string> o;
    for (auto& e : v) o.push_back(e.nombre);
    return o;
}

// Copia traducida de una lista de nombres (para mostrar en un Selector)
static std::vector<std::string> Traducidos(const std::vector<std::string>& v) {
    std::vector<std::string> o;
    for (auto& e : v) o.push_back(tr(e));
    return o;
}

// Sustituye %1, %2... en un texto traducido
static std::string Rellenar(std::string s, std::initializer_list<std::string> args) {
    int n = 1;
    for (auto& a : args) {
        std::string marca = "%" + std::to_string(n++);
        if (size_t k = s.find(marca); k != std::string::npos) s.replace(k, marca.size(), a);
    }
    return s;
}

static int Indice(const std::vector<std::string>& v, const std::string& s) {
    auto it = std::find(v.begin(), v.end(), s);
    return it == v.end() ? 0 : (int)(it - v.begin());
}

static void Dato(const std::string& etiqueta, const std::string& valor, float x, float y, float w) {
    DrawRectangleRounded({x, y, w, 58}, 0.15f, 4, PANEL2);
    TextoCentrado(valor, {x, y + 4, w, 32}, 24, TEXTO, true);
    TextoCentrado(etiqueta, {x, y + 34, w, 20}, 13, TENUE);
}

// ----------------------------------------------------- vista previa 3D de la figura
static struct {
    RenderTexture2D rt{};
    int w = 0, h = 0;
    bool visible = false;
    std::string cuerpo;
    figuras::Equipo eq;
    int anim = 0;
    double inicio = 0;
} F;

void FichaPreRender(App&) {
    if (!F.visible || F.cuerpo.empty() || F.w <= 0) return;
    F.visible = false;
    if (F.rt.id == 0 || F.rt.texture.width != F.w || F.rt.texture.height != F.h) {
        if (F.rt.id) UnloadRenderTexture(F.rt);
        F.rt = LoadRenderTexture(F.w, F.h);
    }
    float alto = figuras::Altura(F.cuerpo);
    Camera3D cam{};
    cam.target = {0, alto * 0.5f, 0};
    cam.position = {0, alto * 0.62f, alto * 2.6f + 0.6f};
    cam.up = {0, 1, 0};
    cam.fovy = 30;
    cam.projection = CAMERA_PERSPECTIVE;
    BeginTextureMode(F.rt);
    ClearBackground(PANEL2);
    render::PrepararFrame(cam);
    BeginMode3D(cam);
    DrawCylinder({0, -0.03f, 0}, 0.45f, 0.45f, 0.03f, 24, Color{60, 64, 78, 255});
    float t = (float)(GetTime() - F.inicio);
    figuras::DibujarSuelta(F.cuerpo, F.eq, (figuras::Anim)F.anim, t, {0, 0, 0}, (float)GetTime() * 20.0f, 1.0f);
    EndMode3D();
    EndTextureMode();
}

void PantallaFicha(App& app) {
    if (!app.campanaFicha) app.campanaFicha = &app.campana;
    Campana& c = *app.campanaFicha;
    Personaje* pp = c.BuscarPJ(app.pjEditando);
    if (!pp) {
        app.pantalla = app.volverDeFicha;
        return;
    }
    Personaje& p = *pp;
    const Raza* rz = c.BuscarRaza(p.raza);
    float W = (float)GetScreenWidth(), H = (float)GetScreenHeight();

    if (Boton({W - 180, 22, 150, 36}, tr("← Volver"), true) || (IsKeyPressed(KEY_ESCAPE) && !EscribiendoTexto())) {
        if (&c == &app.biblioteca) app.GuardarBiblioteca();
        else app.GuardarCampana();
        app.pantalla = app.volverDeFicha;
        return;
    }
    Texto(p.nombre.empty() ? tr("(sin nombre)") : p.nombre, 30, 20, 30, ORO, true);
    Texto(tr(p.raza) + " · " + tr(p.clase) + tr(" · nivel ") + std::to_string(p.nivel) + "   (" + c.nombre + ")", 32, 58, 17,
          TENUE);
    if (!rz) Texto(Rellenar(tr("⚠ La raza \"%1\" no existe en esta campaña"), {tr(p.raza)}), 600, 58, 17, ROJO);

    // ------------------------------------------------------------- identidad
    Rectangle a{30, 96, 380, H - 126};
    Panel(a);
    float x = a.x + 18, w = a.width - 36, y = a.y + 14;
    auto Campo = [&](const std::string& et) {
        Texto(et, x, y, 14, TENUE);
        y += 20;
    };
    // retrato + nombre/jugador
    if (p.uid.empty()) p.uid = NuevoUidGlobal();
    Rectangle foto{x, y, 120, 150};
    retratos::Dibujar(p.uid, foto, p.nombre);
    if (CheckCollisionPointRec(GetMousePosition(), foto))
        DrawRectangleRounded(foto, 0.12f, 6, Fade(BLACK, 0.35f)),
            TextoAjustado(tr("Arrastra aquí una imagen PNG o JPG"), {foto.x + 8, foto.y + 50, foto.width - 16, 60}, 13, TEXTO);
    float fx = x + 132, fw = w - 132;
    Texto(tr("Nombre"), fx, y, 14, TENUE);
    CampoTexto({fx, y + 20, fw, 34}, p.nombre, 60);
    Texto(tr("Jugador"), fx, y + 62, 14, TENUE);
    CampoTexto({fx, y + 82, fw, 34}, p.jugador, 60);
    if (retratos::Tiene(p.uid) && Boton({fx, y + 122, fw, 26}, tr("Quitar retrato"), false, ROJO)) retratos::Quitar(p.uid);
    y += 160;
    static std::string rutaRetrato;
    bool enter = CampoTexto({x, y, w - 90, 30}, rutaRetrato, 400);
    if ((Boton({x + w - 84, y, 84, 30}, tr("Cargar")) || enter) && !rutaRetrato.empty()) {
        std::string ruta = rutaRetrato;
        if (ruta.size() > 1 && (ruta.front() == '"' || ruta.front() == '\'')) ruta = ruta.substr(1, ruta.size() - 2);
        std::string err = retratos::Importar(p.uid, ruta);
        if (err.empty()) { Aviso(tr("Retrato actualizado"), VERDE); rutaRetrato.clear(); }
        else Aviso(err, ROJO);
    }
    if (rutaRetrato.empty()) Texto(tr("ruta de una imagen .png/.jpg..."), x + 8, y + 7, 14, Fade(TENUE, 0.6f));
    y += 40;
    // soltar un archivo sobre la ventana
    if (IsFileDropped()) {
        FilePathList fl = LoadDroppedFiles();
        if (fl.count > 0) {
            std::string err = retratos::Importar(p.uid, fl.paths[0]);
            if (err.empty()) Aviso(tr("Retrato actualizado"), VERDE);
            else Aviso(err, ROJO);
        }
        UnloadDroppedFiles(fl);
    }
    Campo(tr("Raza"));
    std::vector<std::string> razas = Nombres(c.razas);
    if (!razas.empty()) {
        int ir = Indice(razas, p.raza);
        if (Selector({x, y, w, 34}, Traducidos(razas), ir)) {
            p.raza = razas[ir];
            if (const Raza* nr = c.BuscarRaza(p.raza)) p.modelo = nr->modelo;
        }
    }
    y += 44;
    Campo(tr("Clase"));
    std::vector<std::string> clases = c.clases;
    if (clases.empty()) clases = Nombres(CLASES);
    int ic = Indice(clases, p.clase);
    if (Selector({x, y, w, 34}, Traducidos(clases), ic)) p.clase = clases[ic];
    y += 44;
    Campo(tr("Trasfondo"));
    std::vector<std::string> tras = Nombres(TRASFONDOS);
    int it = Indice(tras, p.trasfondo);
    if (Selector({x, y, w, 34}, Traducidos(tras), it)) p.trasfondo = tras[it];
    y += 44;
    Campo(tr("Modelo 3D"));
    std::vector<std::string> modelos;
    for (auto& m : Catalogo())
        if (m.ficha) modelos.push_back(m.id);
    int imo = Indice(modelos, p.modelo);
    if (Selector({x, y, w, 34}, modelos, imo)) p.modelo = modelos[imo];
    y += 50;
    Separador(x, y, w);
    y += 12;
    Texto(tr("Nivel ") + std::to_string(p.nivel), x, y, 22, TEXTO, true);
    Texto(std::to_string(p.px) + tr(" PX"), x + 130, y + 4, 17, TENUE);
    if (p.nivel < 20) Texto(tr("(sig. ") + std::to_string(PXParaNivel(p.nivel + 1)) + ")", x + 230, y + 4, 15, TENUE);
    y += 34;
    if (Boton({x, y, w * 0.5f - 4, 34}, tr("Subir nivel"), false, VERDE, p.nivel < 20)) {
        p.SubirNivel(rz);
        Aviso(p.nombre + tr(" sube a nivel ") + std::to_string(p.nivel), VERDE);
    }
    static int pxGanados = 100;
    Numero({x + w * 0.5f + 4, y, w * 0.5f - 4, 34}, pxGanados, 0, 100000, 50);
    y += 40;
    if (Boton({x + w * 0.5f + 4, y, w * 0.5f - 4, 30}, tr("+ PX"))) {
        p.px += pxGanados;
        int objetivo = NivelPorPX(p.px);
        while (p.nivel < objetivo) p.SubirNivel(rz);
    }
    y += 44;
    Campo(tr("Notas"));
    CampoTexto({x, y, w, std::max(60.0f, a.y + a.height - y - 14)}, p.notas, 4000, true);

    // ---------------------------------------------------- características
    Rectangle b{430, 96, 430, H - 126};
    Panel(b);
    x = b.x + 18;
    y = b.y + 14;
    Texto(tr("Características"), x, y, 20, TEXTO, true);
    if (Boton({b.x + b.width - 200, y - 4, 182, 30}, tr("Conjunto estándar"))) p.AplicarConjuntoEstandar();
    y += 34;
    Texto(tr("Base"), x + 112, y, 13, TENUE);
    Texto(tr("Mejora"), x + 236, y, 13, TENUE);
    Texto(tr("Total"), x + 300, y, 13, TENUE);
    Texto(tr("Salv."), x + 350, y, 13, TENUE);
    y += 18;
    const Clase* cl = BuscarClase(p.clase);
    for (int i = 0; i < N_CAR; i++) {
        bool comp = cl && (cl->salvaciones[0] == i || cl->salvaciones[1] == i);
        Texto(tr(NOMBRE_CAR[i]), x, y + 8, 16, TEXTO);
        Numero({x + 104, y, 120, 34}, p.base[i], 3, 20);
        // repartir mejoras pendientes
        bool puedeSubir = p.puntosMejoraPendientes > 0 && p.Puntuacion((Car)i) < 20;
        if (Boton({x + 232, y, 26, 34}, "+", false, ORO, puedeSubir)) {
            p.mejoras[i]++;
            p.puntosMejoraPendientes--;
        }
        Texto(ConSigno(p.mejoras[i]).c_str(), x + 264, y + 8, 15, p.mejoras[i] ? ORO : TENUE);
        DrawRectangleRounded({x + 296, y, 46, 34}, 0.2f, 4, PANEL2);
        TextoCentrado(std::to_string(p.Puntuacion((Car)i)) + " ", {x + 296, y, 46, 18}, 13, TENUE);
        TextoCentrado(ConSigno(p.Mod((Car)i)), {x + 296, y + 12, 46, 22}, 17, TEXTO, true);
        Texto(ConSigno(p.Salvacion((Car)i)) + (comp ? " ●" : ""), x + 352, y + 8, 16, comp ? ORO : TEXTO);
        y += 42;
    }
    if (p.puntosMejoraPendientes > 0)
        Texto(tr("Mejoras por repartir: ") + std::to_string(p.puntosMejoraPendientes) + tr(" (máx. 20)"), x, y, 15, ORO);
    else if (p.mejoras[0] + p.mejoras[1] + p.mejoras[2] + p.mejoras[3] + p.mejoras[4] + p.mejoras[5] > 0 &&
             Boton({x, y - 4, 200, 26}, tr("Quitar mejoras")))
        for (int i = 0; i < N_CAR; i++) {
            p.puntosMejoraPendientes += p.mejoras[i];
            p.mejoras[i] = 0;
        }
    y += 30;
    // coste por compra de puntos (informativo): 8=0 ... 15=9
    int coste = 0;
    bool fuera = false;
    for (int i = 0; i < N_CAR; i++) {
        static const int tabla[] = {0, 1, 2, 3, 4, 5, 7, 9};
        if (p.base[i] < 8 || p.base[i] > 15) fuera = true;
        else coste += tabla[p.base[i] - 8];
    }
    Texto(fuera ? tr("Compra de puntos: fuera de rango (incluye trasfondo)") : tr("Compra de puntos: ") + std::to_string(coste) + " / 27",
          x, y, 14, TENUE);
    y += 30;
    Separador(x, y, b.width - 36);
    y += 12;
    Texto(Rellenar(tr("Habilidades (%1 competencia)"), {ConSigno(p.Competencia())}), x, y, 18, TEXTO, true);
    y += 28;
    for (int h = 0; h < (int)HABILIDADES.size(); h++) {
        float hx = x + (h % 2) * 200, hy = y + (h / 2) * 28;
        bool on = (p.habilidades >> h) & 1u;
        std::string et = ConSigno(p.BonoHabilidad(h)) + " " + tr(HABILIDADES[h].nombre);
        if (Casilla({hx, hy, 196, 26}, et, on)) p.habilidades ^= 1u << h;
    }

    // ----------------------------------------------------------- combate
    Rectangle d{880, 96, W - 910, H - 126};
    Panel(d);
    x = d.x + 18;
    y = d.y + 14;
    float cw = (d.width - 36 - 4 * 8) / 5;
    Dato(tr("CA"), std::to_string(p.CA()), x, y, cw);
    Dato(tr("Iniciativa"), ConSigno(p.Iniciativa()), x + (cw + 8), y, cw);
    char vel[16];
    snprintf(vel, sizeof vel, "%.1f m", p.Velocidad(rz));
    std::string v = vel;
    for (auto& ch : v) if (ch == '.') ch = ',';
    Dato(tr("Velocidad"), v, x + 2 * (cw + 8), y, cw);
    Dato(tr("Competencia"), ConSigno(p.Competencia()), x + 3 * (cw + 8), y, cw);
    Dato(tr("Percep. pasiva"), std::to_string(p.PercepcionPasiva()), x + 4 * (cw + 8), y, cw);
    y += 74;
    int pvMax = p.PVMax(rz);
    int pv = p.pvActual < 0 ? pvMax : p.pvActual;
    Texto(tr("Puntos de golpe"), x, y, 18, TEXTO, true);
    Texto(Rellenar(tr("máx. %1  (d%2 por nivel)"), {std::to_string(pvMax), std::to_string(cl ? cl->dadoGolpe : 8)}), x + 170, y + 2,
          15, TENUE);
    y += 28;
    if (Numero({x, y, 200, 36}, pv, 0, pvMax)) p.pvActual = pv;
    Texto(tr("Temporales"), x + 220, y + 9, 15, TENUE);
    Numero({x + 310, y, 150, 36}, p.pvTemporales, 0, 999);
    if (Boton({x + 480, y, 150, 36}, tr("Descanso largo"))) {
        p.pvActual = -1;
        p.pvTemporales = 0;
        p.cansancio = std::max(0, p.cansancio - 1);
        p.salvMuerteExitos = p.salvMuerteFallos = 0;
        Aviso(tr("Descanso largo: PG al máximo y −1 de cansancio"), VERDE);
    }
    y += 50;
    Texto(tr("Armadura"), x, y, 15, TENUE);
    Texto(tr("CA manual (0 = calcular)"), x + 330, y, 15, TENUE);
    y += 20;
    std::vector<std::string> arm;
    for (auto& ar : ARMADURAS) {
        std::string s = tr(ar.nombre) + " (" + std::to_string(ar.base);
        s += ar.maxDes < 0 ? tr(" + Des)") : (ar.maxDes == 0 ? std::string(")") : tr(" + Des máx. 2)"));
        arm.push_back(s);
    }
    Selector({x, y, 310, 34}, arm, p.armadura);
    Numero({x + 330, y, 150, 34}, p.caManual, 0, 30);
    y += 42;
    Casilla({x, y, 200, 28}, tr("Escudo (+2 CA)"), p.escudo);
    Texto(tr("Cansancio"), x + 220, y + 6, 15, TENUE);
    Numero({x + 310, y, 150, 30}, p.cansancio, 0, CANSANCIO_MAX);
    if (p.cansancio > 0)
    {
        char buf[64];
        snprintf(buf, sizeof buf, "%.1f", 1.5f * p.cansancio);
        std::string t = Rellenar(tr("−%1 a pruebas d20, −%2 m velocidad"), {std::to_string(2 * p.cansancio), buf});
        for (auto& ch : t) if (ch == '.') ch = ',';
        Texto(t, x + 470, y + 6, 14, ROJO);
    }
    y += 44;
    Separador(x, y, d.width - 36);
    y += 12;
    // ------------------------------------------------------- aspecto (figura 3D)
    {
        std::string cuerpo = figuras::CuerpoDeRaza(rz ? rz->modelo : "", p.raza, p.sexo);
        float pw = std::clamp((d.width - 36) * 0.34f, 140.0f, 220.0f), ph = std::round(pw * 1.3f);
        Rectangle prev{x, y, pw, ph};
        if (!cuerpo.empty()) {
            F.visible = true;
            F.cuerpo = cuerpo;
            F.eq = figuras::EquipoDe(p);
            F.w = (int)pw;
            F.h = (int)ph;
            if (F.rt.id) DrawTextureRec(F.rt.texture, {0, 0, pw, -ph}, {prev.x, prev.y}, WHITE);
        } else {
            DrawRectangleRounded(prev, 0.05f, 4, PANEL2);
            TextoAjustado(tr("Esta raza todavía no tiene figura 3D: en el tablero se usa su modelo sencillo."),
                          {prev.x + 10, prev.y + 100, pw - 20, 100}, 14, TENUE);
        }
        DrawRectangleLinesEx(prev, 1, BORDE);
        float ex = x + pw + 16, ew = d.x + d.width - 18 - ex, ey = y;
        Texto(tr("Aspecto y equipo visible"), ex, ey, 17, TEXTO, true);
        ey += 28;
        auto Fila = [&](const std::string& et) {
            Texto(et, ex, ey + 8, 14, TENUE);
        };
        float lw = std::min(110.0f, ew * 0.3f);
        float sx = ex + lw, sw = ew - lw;
        Fila(tr("Cuerpo"));
        if (Boton({sx, ey, sw / 2 - 2, 30}, tr("Masculino"), p.sexo != 'f')) p.sexo = 'm';
        if (Boton({sx + sw / 2 + 2, ey, sw / 2 - 2, 30}, tr("Femenino"), p.sexo == 'f')) p.sexo = 'f';
        ey += 38;
        static const std::vector<std::string> ARMAS = {"", "espada", "hacha", "maza", "martillo", "daga", "lanza",
                                                       "baston", "arco"};
        static const std::vector<std::string> NOMBRES_ARMAS = {"Sin arma", "Espada", "Hacha", "Maza", "Martillo",
                                                               "Daga", "Lanza", "Bastón", "Arco"};
        int ia = std::max(0, Indice(ARMAS, p.arma));
        Fila(tr("Arma"));
        if (Selector({sx, ey, sw, 30}, Traducidos(NOMBRES_ARMAS), ia)) p.arma = ARMAS[ia];
        ey += 38;
        static const std::vector<std::string> CABEZAS = {"", "casco", "capucha", "sombrero", "corona"};
        static const std::vector<std::string> NOMBRES_CABEZAS = {"Nada", "Casco", "Capucha", "Sombrero", "Corona"};
        int ic = std::max(0, Indice(CABEZAS, p.cabeza));
        Fila(tr("Cabeza"));
        if (Selector({sx, ey, sw, 30}, Traducidos(NOMBRES_CABEZAS), ic)) p.cabeza = CABEZAS[ic];
        ey += 38;
        Casilla({sx, ey, sw, 28}, tr("Capa"), p.capa);
        ey += 36;
        Fila(tr("Color de la ropa"));
        static const Color PAL[] = {{170, 40, 40, 255}, {40, 80, 170, 255},  {50, 130, 60, 255},  {120, 60, 150, 255},
                                    {200, 160, 60, 255}, {60, 60, 66, 255},  {225, 220, 205, 255}, {130, 85, 50, 255}};
        float lado = std::min(26.0f, (sw - 7 * 4) / 8);
        for (int i = 0; i < 8; i++) {
            Rectangle cr{sx + i * (lado + 4), ey + 2, lado, lado};
            DrawRectangleRounded(cr, 0.3f, 4, PAL[i]);
            if (i == p.colorRopa) DrawRectangleRoundedLinesEx(cr, 0.3f, 4, 2, ORO);
            if (CheckCollisionPointRec(GetMousePosition(), cr) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) p.colorRopa = i;
        }
        ey += 38;
        static const std::vector<std::string> ANIMS = {"Reposo", "Caminar", "Atacar", "Recibir golpe", "Muerte",
                                                       "Hablar", "Interactuar"};
        Fila(tr("Animación"));
        if (Selector({sx, ey, sw, 30}, Traducidos(ANIMS), F.anim)) F.inicio = GetTime();
        ey += 38;
        if (Boton({ex, ey, ew, 30}, tr("Equipo típico de su clase"))) {
            p.EquipoPorClase();
            Aviso(tr("Equipo de clase aplicado (también la armadura y el escudo)"), VERDE);
        }
        y += ph + 12;
    }
    if (rz) {
        Texto(tr("Rasgos de ") + tr(rz->nombre), x, y, 18, TEXTO, true);
        y += 26;
        Texto(NombreTamano(rz->tamano) + (rz->vision > 0 ? tr(" · visión en la oscuridad") : std::string()), x, y, 14, TENUE);
        y += 22;
        y += TextoAjustado(rz->rasgos, {x, y, d.width - 36, 200}, 15, TEXTO) + 10;
    }
    if (cl) {
        Texto(tr("Clase: ") + tr(cl->nombre), x, y, 18, TEXTO, true);
        y += 26;
        std::string s = Rellenar(tr("Dado de golpe d%1 · característica principal %2 · salvaciones de %3 y %4"),
                                 {std::to_string(cl->dadoGolpe), tr(NOMBRE_CAR[cl->principal]),
                                  tr(NOMBRE_CAR[cl->salvaciones[0]]), tr(NOMBRE_CAR[cl->salvaciones[1]])}) +
                        (cl->lanzador ? tr(" · lanzador de conjuros") : std::string());
        y += TextoAjustado(s, {x, y, d.width - 36, 100}, 15, TEXTO) + 10;
    }
    if (!p.campanaOrigen.empty() && p.campanaOrigen != c.nombre)
        Texto(tr("Procede de la campaña: ") + p.campanaOrigen, x, y, 14, TENUE);
}
