"""
Equipo de los personajes, generado para cada cuerpo (raza y sexo) ya posado.

- Prendas y armaduras: se sacan de la superficie del propio cuerpo (zonas según el hueso que
  domina cada vértice), se inflan hacia fuera y se simplifican (aspecto facetado). Así una
  coraza de enano encaja en el enano y la de goliat en el goliat.
- Armas, escudo, cascos, sombrero, corona y capa: se modelan en la posición de la mano, el
  antebrazo, la cabeza o la espalda ya posados.

Cada objeto lleva o["grupo"] = nombre del archivo .glb en el que se exporta.
Los materiales "tela" son blancos para que el juego los tiña con el color que elija el jugador.
"""
import bmesh
import bpy
import math
from mathutils import Matrix, Vector

TORSO = {"spine_01", "spine_02", "spine_03", "clavicle_l", "clavicle_r"}
HOMBROS = {"upperarm_l", "upperarm_r"}
ANTEBRAZOS = {"lowerarm_l", "lowerarm_r"}
PIERNAS = {"thigh_l", "thigh_r", "calf_l", "calf_r"}
PIES = {"foot_l", "foot_r", "ball_l", "ball_r"}


def _mat(nombre, rgb, rugosidad=0.7, metal=0.0, emision=0.0):
    m = bpy.data.materials.get("eq_" + nombre)
    if m:
        return m
    m = bpy.data.materials.new("eq_" + nombre)
    m.use_nodes = True
    b = m.node_tree.nodes.get("Principled BSDF")
    b.inputs["Base Color"].default_value = (*rgb, 1)
    b.inputs["Roughness"].default_value = rugosidad
    b.inputs["Metallic"].default_value = metal
    if emision:
        b.inputs["Emission Color"].default_value = (*rgb, 1)
        b.inputs["Emission Strength"].default_value = emision
    m.diffuse_color = (*rgb, 1)
    return m


def materiales():
    return {
        "tela": _mat("tela", (0.92, 0.9, 0.86), 0.9),           # se tiñe en el juego
        "cuero": _mat("cuero", (0.46, 0.28, 0.15), 0.8),
        "cuero_osc": _mat("cuero_osc", (0.24, 0.15, 0.09), 0.8),
        "acero": _mat("acero", (0.52, 0.55, 0.6), 0.35, 0.9),
        "malla": _mat("malla", (0.38, 0.4, 0.44), 0.55, 0.8),
        "oro": _mat("oro", (0.92, 0.7, 0.2), 0.3, 0.9),
        "madera": _mat("madera", (0.5, 0.32, 0.17), 0.8),
        "madera_osc": _mat("madera_osc", (0.3, 0.19, 0.1), 0.8),
        "magia": _mat("magia", (0.45, 0.85, 1.0), 0.2, 0, 4),
        "cuerda": _mat("cuerda", (0.85, 0.82, 0.7), 0.9),
    }


# ------------------------------------------------------------- prendas
def _hueso_dominante(cuerpo):
    nombres = {g.index: g.name for g in cuerpo.vertex_groups}
    dom = []
    for v in cuerpo.data.vertices:
        mejor, peso = None, -1
        for g in v.groups:
            if g.weight > peso:
                mejor, peso = nombres.get(g.group), g.weight
        dom.append(mejor)
    return dom


def _z_hueso(arm, nombre):
    return arm.data.bones[nombre].head_local.z


def prenda(cuerpo, dom, grupo, huesos, inflar, mat, decimar=None, plano=False, filtro=None):
    """Copia de la piel en las zonas de 'huesos', inflada 'inflar' metros (en reposo)."""
    o = cuerpo.copy()
    o.data = cuerpo.data.copy()
    o.name = grupo
    bpy.context.collection.objects.link(o)
    o.data.materials.clear()
    o.data.materials.append(mat)
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bm.verts.ensure_lookup_table()
    quitar = [v for v in bm.verts
              if dom[v.index] not in huesos or (filtro and not filtro(v.co, dom[v.index]))]
    bmesh.ops.delete(bm, geom=quitar, context="VERTS")
    for f in bm.faces:
        f.material_index = 0
        f.smooth = not plano
    bm.to_mesh(o.data)
    bm.free()
    # inflar antes del esqueleto (en reposo) y simplificar
    d = o.modifiers.new("inflar", "DISPLACE")
    d.strength = inflar
    d.mid_level = 0
    o.modifiers.move(len(o.modifiers) - 1, 0)
    if decimar:
        dc = o.modifiers.new("simplificar", "DECIMATE")
        dc.ratio = decimar
        o.modifiers.move(len(o.modifiers) - 1, 1)
    o["grupo"] = grupo
    return o


def _objeto(nombre, bm, mat, grupo, plano=True):
    me = bpy.data.meshes.new(nombre)
    bm.to_mesh(me)
    bm.free()
    for p in me.polygons:
        p.use_smooth = not plano
    o = bpy.data.objects.new(nombre, me)
    bpy.context.collection.objects.link(o)
    o.data.materials.append(mat)
    o["grupo"] = grupo
    return o


def _caja(m, centro, tam, mat, grupo):
    """Caja en el marco m (Matrix 4x4: columnas = ejes locales, traslación = origen)."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1)
    bmesh.ops.scale(bm, vec=Vector(tam), verts=bm.verts)
    bmesh.ops.translate(bm, vec=Vector(centro), verts=bm.verts)
    bmesh.ops.transform(bm, matrix=m, verts=bm.verts)
    return _objeto(grupo, bm, mat, grupo)


def _cilindro(m, desde, hasta, radio, mat, grupo, lados=8, radio2=None, plano=False):
    """Cilindro/cono entre dos puntos locales (en el marco m)."""
    a, b = m @ Vector(desde), m @ Vector(hasta)
    d = b - a
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=lados, radius1=radio,
                          radius2=radio if radio2 is None else radio2, depth=d.length)
    rot = Vector((0, 0, 1)).rotation_difference(d.normalized()).to_matrix().to_4x4()
    bmesh.ops.transform(bm, matrix=Matrix.Translation((a + b) / 2) @ rot, verts=bm.verts)
    return _objeto(grupo, bm, mat, grupo, plano)


def _esfera(m, centro, radio, mat, grupo, sub=1, escala=(1, 1, 1)):
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=radio)
    bmesh.ops.scale(bm, vec=Vector(escala), verts=bm.verts)
    bmesh.ops.translate(bm, vec=m @ Vector(centro), verts=bm.verts)
    return _objeto(grupo, bm, mat, grupo)


def _marco(origen, eje_y, eje_ref):
    """Marco con Y = eje_y y X perpendicular a eje_ref."""
    y = eje_y.normalized()
    x = eje_ref.cross(y)
    if x.length < 1e-4:
        x = Vector((1, 0, 0)).cross(y)
    x.normalize()
    z = x.cross(y).normalized()
    m = Matrix.Identity(4)
    m.col[0][:3] = x
    m.col[1][:3] = y
    m.col[2][:3] = z
    m.col[3][:3] = origen
    return m


def _mundo(arm, hueso, cola=False):
    pb = arm.pose.bones[hueso]
    return arm.matrix_world @ (pb.tail if cola else pb.head)


# ----------------------------------------------------------- generación
def generar(cuerpo, arm, bbox_cabeza):
    """Crea todas las piezas de equipo. bbox_cabeza = (min, max) de la cabeza ya posada."""
    M = materiales()
    dom = _hueso_dominante(cuerpo)
    z_pelvis = _z_hueso(arm, "pelvis")
    z_rodilla = _z_hueso(arm, "calf_l")
    z_tobillo = _z_hueso(arm, "foot_l")
    z_muslo_medio = (z_pelvis + z_rodilla) / 2
    hechos = []

    # ---------------------------------------------------------------- ropa
    hechos.append(prenda(cuerpo, dom, "ropa_torso", TORSO | HOMBROS | {"pelvis", "neck_01"}, 0.007, M["tela"], 0.45,
                         filtro=lambda co, b: (b != "pelvis" or co.z > z_pelvis - 0.02) and
                         (b != "neck_01" or co.z < _z_hueso(arm, "neck_01") + 0.02)))
    hechos.append(prenda(cuerpo, dom, "ropa_piernas", PIERNAS | {"pelvis"}, 0.008, M["tela"], 0.45,
                         filtro=lambda co, b: (b != "pelvis" or co.z <= z_pelvis + 0.03) and
                         (not b.startswith("calf") or co.z > z_tobillo + 0.12)))
    hechos.append(prenda(cuerpo, dom, "botas", PIES | {"calf_l", "calf_r"}, 0.014, M["cuero_osc"], 0.3, plano=True,
                         filtro=lambda co, b: co.z < z_tobillo + (z_rodilla - z_tobillo) * 0.55))
    # ------------------------------------------------------------ armaduras
    hechos.append(prenda(cuerpo, dom, "cuero_torso", TORSO | HOMBROS | {"pelvis"}, 0.014, M["cuero"], 0.22,
                         plano=True, filtro=lambda co, b: b != "pelvis" or co.z > z_pelvis - 0.06))
    hechos.append(prenda(cuerpo, dom, "malla_torso", TORSO | HOMBROS | {"pelvis", "thigh_l", "thigh_r"}, 0.017,
                         M["malla"], 0.3, plano=True,
                         filtro=lambda co, b: not b.startswith("thigh") or co.z > z_muslo_medio))
    pt = prenda(cuerpo, dom, "placas_torso", TORSO | {"pelvis"}, 0.032, M["acero"], 0.1, plano=True,
                filtro=lambda co, b: b != "pelvis" or co.z > z_pelvis - 0.05)
    hechos.append(pt)
    hechos.append(prenda(cuerpo, dom, "placas_piernas", PIERNAS, 0.024, M["acero"], 0.14, plano=True,
                         filtro=lambda co, b: co.z > z_tobillo + 0.1))
    hechos.append(prenda(cuerpo, dom, "guanteletes",
                         ANTEBRAZOS | {"hand_l", "hand_r"},
                         0.016, M["acero"], 0.2, plano=True))
    # hombreras (en el mundo, ya posadas)
    for lado in ("l", "r"):
        p = _mundo(arm, f"upperarm_{lado}")
        s = 1 if lado == "l" else -1
        o = _esfera(Matrix.Identity(4), p + Vector((s * 0.03, 0, 0.04)), 0.11, M["acero"], "placas_torso", 1,
                    (1.1, 1.0, 0.75))
        hechos.append(o)

    # ------------------------------------------------------------- cabeza
    mn, mx = bbox_cabeza
    c, t = (mn + mx) / 2, mx - mn
    # capucha: piel de cabeza y cuello, sin la cara
    dz_cara = None
    cab_rep = [v.co for v, b in zip(cuerpo.data.vertices, dom) if b == "Head"]
    cmin = Vector((min(v.x for v in cab_rep), min(v.y for v in cab_rep), min(v.z for v in cab_rep)))
    cmax = Vector((max(v.x for v in cab_rep), max(v.y for v in cab_rep), max(v.z for v in cab_rep)))
    cc = (cmin + cmax) / 2
    ct = cmax - cmin
    sin_cara = lambda co, b: not (co.y < cc.y - ct.y * 0.05 and co.z < cc.z + ct.z * 0.22 and co.z > cmin.z + ct.z * 0.05)
    hechos.append(prenda(cuerpo, dom, "capucha", {"Head", "neck_01"}, 0.04, M["tela"], 0.3, plano=True,
                         filtro=lambda co, b: sin_cara(co, b) and (b != "neck_01" or True)))
    hechos.append(prenda(cuerpo, dom, "casco", {"Head"}, 0.03, M["acero"], 0.15, plano=True,
                         filtro=lambda co, b: co.z > cc.z - ct.z * 0.02))
    # nasal y cresta del casco (mundo, posados)
    I = Matrix.Identity(4)
    hechos.append(_caja(I, (c.x, mn.y - 0.012, c.z + t.z * 0.05), (t.x * 0.07, 0.02, t.z * 0.4), M["acero"], "casco"))
    hechos.append(_caja(I, (c.x, c.y, mx.z + 0.035), (0.03, t.y * 0.9, 0.05), M["oro"], "casco"))
    # sombrero de mago
    ala = _cilindro(I, (c.x, c.y, mx.z - t.z * 0.18), (c.x, c.y, mx.z - t.z * 0.14), t.x * 0.95, M["tela"],
                    "sombrero", 12)
    hechos.append(ala)
    hechos.append(_cilindro(I, (c.x, c.y, mx.z - t.z * 0.16), (c.x, c.y + t.y * 0.25, mx.z + t.z * 0.9),
                            t.x * 0.55, M["tela"], "sombrero", 10, radio2=0.0, plano=True))
    # corona
    for i in range(8):
        a = i * math.tau / 8
        p = Vector((c.x + math.cos(a) * t.x * 0.5, c.y + math.sin(a) * t.y * 0.48, mx.z - t.z * 0.1))
        hechos.append(_cilindro(I, p, p + Vector((0, 0, t.z * (0.28 if i % 2 == 0 else 0.18))), 0.018,
                                M["oro"], "corona", 4, radio2=0.0, plano=True))
    hechos.append(_cilindro(I, (c.x, c.y, mx.z - t.z * 0.12), (c.x, c.y, mx.z - t.z * 0.04), t.x * 0.52,
                            M["oro"], "corona", 12, plano=True))

    # --------------------------------------------------------------- capa
    hechos.append(_capa(cuerpo, dom, arm, M["tela"]))

    # -------------------------------------------------------------- armas
    hechos += _armas(arm, M)
    return hechos


def _capa(cuerpo, dom, arm, mat):
    hl, hr = _mundo(arm, "upperarm_l"), _mundo(arm, "upperarm_r")
    cuello = _mundo(arm, "neck_01")
    rodilla = _mundo(arm, "calf_l")
    ancho = (hl - hr).length * 1.05
    # la espalda está en +Y: buscamos el punto más retrasado del torso posado
    dg = bpy.context.evaluated_depsgraph_get()
    ev = cuerpo.evaluated_get(dg)
    me = ev.to_mesh()
    atras = max((ev.matrix_world @ v.co).y for v, b in zip(me.vertices, dom) if b in ("spine_02", "spine_03"))
    ev.to_mesh_clear()
    z0, z1 = cuello.z - 0.04, rodilla.z - 0.05
    filas, cols = 8, 6
    bm = bmesh.new()
    vs = []
    for i in range(filas + 1):
        f = i / filas
        fila = []
        w = ancho * (0.85 + 0.45 * f)
        for j in range(cols + 1):
            u = j / cols - 0.5
            x = cuello.x + u * w
            # la capa se separa del cuerpo hacia abajo y se curva alrededor
            y = atras + 0.03 + 0.1 * f * f + 0.08 * (1 - (2 * u) ** 2) * f - 0.12 * abs(u) * (1 - f)
            z = z0 + (z1 - z0) * f
            fila.append(bm.verts.new((x, y, z)))
        vs.append(fila)
    for i in range(filas):
        for j in range(cols):
            bm.faces.new((vs[i][j], vs[i][j + 1], vs[i + 1][j + 1], vs[i + 1][j]))
    # cuello de la capa
    o = _objeto("capa", bm, mat, "capa", plano=False)
    s = o.modifiers.new("grosor", "SOLIDIFY")
    s.thickness = 0.012
    return o


def _armas(arm, M):
    hechos = []
    # ---- mano derecha: el arma apunta hacia delante, perpendicular a la mano
    h = _mundo(arm, "hand_r")
    k = _mundo(arm, "middle_01_r")
    d = (k - h).normalized()
    agarre = h + (k - h) * 0.75 + Vector((0, 0, -0.01))
    adelante = Vector((0, -1, 0))
    hoja = Vector((0, -1, 0.75)).normalized()   # hacia delante y arriba, como una figura de mesa
    F = _marco(agarre, hoja, d)      # Y = hoja, X = canto, Z = plano
    # espada larga
    hechos.append(_esfera(F, (0, -0.13, 0), 0.03, M["oro"], "espada", 1))
    hechos.append(_cilindro(F, (0, -0.12, 0), (0, 0.06, 0), 0.02, M["cuero_osc"], "espada", 6))
    hechos.append(_caja(F, (0, 0.07, 0), (0.035, 0.03, 0.24), M["oro"], "espada"))
    hechos.append(_caja(F, (0, 0.48, 0), (0.012, 0.8, 0.06), M["acero"], "espada"))
    hechos.append(_cilindro(F, (0, 0.88, 0), (0, 0.98, 0), 0.03, M["acero"], "espada", 4, radio2=0.0, plano=True))
    # hacha de batalla
    hechos.append(_cilindro(F, (0, -0.15, 0), (0, 0.72, 0), 0.022, M["madera"], "hacha", 6))
    hechos.append(_caja(F, (0, 0.62, 0.1), (0.02, 0.2, 0.16), M["acero"], "hacha"))
    hechos.append(_cilindro(F, (0, 0.52, 0.18), (0, 0.72, 0.18), 0.012, M["acero"], "hacha", 4))
    hechos.append(_caja(F, (0, 0.62, -0.05), (0.025, 0.06, 0.08), M["acero"], "hacha"))
    # maza
    hechos.append(_cilindro(F, (0, -0.1, 0), (0, 0.5, 0), 0.02, M["madera_osc"], "maza", 6))
    hechos.append(_esfera(F, (0, 0.56, 0), 0.075, M["acero"], "maza", 1))
    for a in range(6):
        ang = a * math.tau / 6
        hechos.append(_caja(F, (math.cos(ang) * 0.07, 0.56, math.sin(ang) * 0.07), (0.03, 0.14, 0.03),
                            M["acero"], "maza"))
    # daga
    hechos.append(_cilindro(F, (0, -0.08, 0), (0, 0.04, 0), 0.016, M["cuero_osc"], "daga", 6))
    hechos.append(_caja(F, (0, 0.05, 0), (0.025, 0.02, 0.12), M["acero"], "daga"))
    hechos.append(_caja(F, (0, 0.18, 0), (0.008, 0.24, 0.035), M["acero"], "daga"))
    # martillo de guerra
    hechos.append(_cilindro(F, (0, -0.15, 0), (0, 0.7, 0), 0.022, M["madera_osc"], "martillo", 6))
    hechos.append(_caja(F, (0, 0.7, 0), (0.1, 0.12, 0.26), M["acero"], "martillo"))
    # lanza y bastón: verticales, apoyados en el suelo
    V = _marco(agarre, Vector((0, 0, 1)), Vector((0, -1, 0)))
    base = -agarre.z + 0.02
    hechos.append(_cilindro(V, (0, base, 0), (0, 1.15, 0), 0.02, M["madera"], "lanza", 6))
    hechos.append(_cilindro(V, (0, 1.15, 0), (0, 1.38, 0), 0.04, M["acero"], "lanza", 4, radio2=0.0, plano=True))
    hechos.append(_cilindro(V, (0, base, 0), (0, 0.75, 0), 0.025, M["madera_osc"], "baston", 6))
    hechos.append(_esfera(V, (0, 0.83, 0), 0.07, M["magia"], "baston", 1))
    for a in range(3):
        ang = a * math.tau / 3
        hechos.append(_cilindro(V, (0, 0.7, 0), (math.cos(ang) * 0.07, 0.86, math.sin(ang) * 0.07), 0.012,
                                M["madera_osc"], "baston", 4))

    # ---- mano izquierda: arco vertical
    hl = _mundo(arm, "hand_l")
    kl = _mundo(arm, "middle_01_l")
    agarre_l = hl + (kl - hl) * 0.75
    B = _marco(agarre_l, Vector((0, 0, 1)), Vector((0, -1, 0)))
    prev = None
    n = 10
    for i in range(n + 1):
        f = i / n * 2 - 1                     # -1..1
        p = (0, f * 0.65, -0.12 * (1 - f * f))  # se curva hacia delante (Z local)
        if prev:
            hechos.append(_cilindro(B, prev, p, 0.018 * (1.2 - abs(f) * 0.5), M["madera"], "arco", 5))
        prev = p
    hechos.append(_cilindro(B, (0, -0.65, 0), (0, 0.65, 0), 0.004, M["cuerda"], "arco", 3))

    # ---- antebrazo izquierdo: escudo redondo mirando hacia fuera y adelante
    a0, a1 = _mundo(arm, "lowerarm_l"), _mundo(arm, "lowerarm_l", cola=True)
    centro = (a0 + a1) / 2 + Vector((0.07, -0.02, 0))
    normal = Vector((1, -0.7, 0)).normalized()
    E = _marco(centro, normal, Vector((0, 0, 1)))
    hechos.append(_cilindro(E, (0, 0, 0), (0, 0.035, 0), 0.3, M["madera"], "escudo", 12, plano=True))
    hechos.append(_cilindro(E, (0, -0.005, 0), (0, 0.03, 0), 0.32, M["acero"], "escudo", 12, plano=True))
    hechos.append(_esfera(E, (0, 0.05, 0), 0.07, M["oro"], "escudo", 1, (1, 0.6, 1)))
    return hechos
