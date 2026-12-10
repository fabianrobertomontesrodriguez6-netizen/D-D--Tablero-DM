"""
Genera los personajes del tablero a partir de los cuerpos base CC0 de Quaternius.

Uso:
  blender -b --factory-startup --python blender/generar_personajes.py -- <salida> [modo] [razas...]
    modo = exportar (por defecto) | muestra (render de prueba con todas las razas)

Salida (por raza y sexo) en <salida>/<raza>_<m|f>/:
  cuerpo.glb      cuerpo posado + rasgos de raza + pelo, estático (sin esqueleto)
  anclajes.txt    matrices de los puntos de enganche (mano_d, mano_i, cabeza, espalda)
  torso_*.glb, piernas_*.glb, botas.glb   prendas ajustadas al cuerpo de esa raza

Convención: 1 unidad = 1 casilla (1,5 m). Mirando hacia -Y (en el juego, +Z).
"""
import bpy
import bmesh
import math
import os
import sys
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import razas as R  # noqa: E402

RAIZ = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                    "terceros", "quaternius", "Universal Base Characters[Standard]")
BASES = {
    "m": os.path.join(RAIZ, "Base Characters", "Godot - UE", "Superhero_Male_FullBody.gltf"),
    "f": os.path.join(RAIZ, "Base Characters", "Godot - UE", "Superhero_Female_FullBody.gltf"),
}
TEXTURAS = {
    ("m", "claro"): "T_Superhero_Male_Ligh.png", ("m", "oscuro"): "T_Superhero_Male_Dark.png",
    ("f", "claro"): "T_Superhero_Female_Light_BaseColor.png", ("f", "oscuro"): "T_Superhero_Female_Dark_BaseColor.png",
}
PELO_DIR = os.path.join(RAIZ, "Hairstyles", "Origin at 0", "glTF (Godot)")
METROS_CASILLA = 1.5


# ------------------------------------------------------------------ utilidades
def limpiar():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def importar(ruta):
    antes = set(bpy.context.scene.objects)
    bpy.ops.import_scene.gltf(filepath=ruta)
    return [o for o in bpy.context.scene.objects if o not in antes]


def material_color(nombre, rgb, rugosidad=0.6, metal=0.0, emision=0.0):
    m = bpy.data.materials.get(nombre)
    if m:
        return m
    m = bpy.data.materials.new(nombre)
    m.use_nodes = True
    b = m.node_tree.nodes.get("Principled BSDF")
    b.inputs["Base Color"].default_value = (*rgb, 1)
    b.inputs["Roughness"].default_value = rugosidad
    b.inputs["Metallic"].default_value = metal
    if emision > 0:
        b.inputs["Emission Color"].default_value = (*rgb, 1)
        b.inputs["Emission Strength"].default_value = emision
    m.diffuse_color = (*rgb, 1)
    return m


def quitar_mapas_extra(mat):
    """Deja solo la textura de color: el juego no usa normales ni rugosidad (archivos más ligeros)."""
    if not mat or not mat.node_tree:
        return
    nt = mat.node_tree
    b = nt.nodes.get("Principled BSDF")
    if not b:
        return
    for nombre in ("Normal", "Roughness", "Metallic", "Specular IOR Level"):
        if nombre in b.inputs:
            for l in list(b.inputs[nombre].links):
                nt.links.remove(l)
    for n in list(nt.nodes):
        if n.type == "NORMAL_MAP":
            nt.nodes.remove(n)


def material_textura(nombre, img):
    """Material simple: textura -> Base Color (lo que el juego entiende)."""
    m = bpy.data.materials.new(nombre)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes.get("Principled BSDF")
    b.inputs["Roughness"].default_value = 0.7
    t = nt.nodes.new("ShaderNodeTexImage")
    t.image = img
    nt.links.new(t.outputs["Color"], b.inputs["Base Color"])
    return m


def tenir_textura(sexo, tono, rgb, nombre, ruta=None, lado=1024):
    """Copia reducida de una textura. tono "claro"/"oscuro": multiplica la piel base por rgb;
    "color": recolorea la piel clara con rgb (razas de piel verde, azul, gris...)."""
    base = "claro" if tono == "color" else tono
    ruta = ruta or os.path.join(RAIZ, "Base Characters", "Textures", TEXTURAS[(sexo, base)])
    src = bpy.data.images.load(ruta, check_existing=True)
    img = src.copy()
    img.name = nombre
    img.scale(lado, lado)
    import numpy as np
    px = np.empty(len(img.pixels), dtype=np.float32)
    img.pixels.foreach_get(px)
    px = px.reshape(-1, 4)
    if tono == "color":
        # recolorear: conserva el sombreado (luminancia relativa) con el color pedido
        lum = px[:, 0] * 0.3 + px[:, 1] * 0.59 + px[:, 2] * 0.11
        rel = lum / max(1e-4, float(np.median(lum)))
        mx_ = px[:, :3].max(axis=1)
        mn_ = px[:, :3].min(axis=1)
        sat = (mx_ - mn_) / np.maximum(mx_, 1e-4)
        piel = np.clip((sat - 0.12) / 0.1, 0, 1)   # 0 = ropa interior (gris/negra), 1 = piel
        for k in range(3):
            px[:, k] = np.clip(rel * rgb[k], 0, 1) * piel + px[:, k] * (1 - piel)
    else:
        for k in range(3):
            px[:, k] = np.clip(px[:, k] * rgb[k], 0, 1)
    img.pixels.foreach_set(px.ravel())
    img.update()
    img.pack()
    return img


def huesos_cabeza_bbox(cuerpo, arm, hueso="Head", umbral=0.5):
    """Caja (min, max) de los vértices del cuerpo que dependen de un hueso, ya posados."""
    dg = bpy.context.evaluated_depsgraph_get()
    ev = cuerpo.evaluated_get(dg)
    me = ev.to_mesh()
    gi = cuerpo.vertex_groups[hueso].index
    mn = Vector((1e9, 1e9, 1e9))
    mx = Vector((-1e9, -1e9, -1e9))
    for v_orig, v in zip(cuerpo.data.vertices, me.vertices):
        w = 0
        for g in v_orig.groups:
            if g.group == gi:
                w = g.weight
        if w >= umbral:
            co = ev.matrix_world @ v.co
            mn = Vector(map(min, mn, co))
            mx = Vector(map(max, mx, co))
    ev.to_mesh_clear()
    return mn, mx


# -------------------------------------------------------------------- pose
def girar_hueso(arm, nombre, eje, grados):
    """Gira un hueso posado alrededor de su cabeza, con un eje en coordenadas del mundo."""
    pb = arm.pose.bones[nombre]
    mw = arm.matrix_world @ pb.matrix
    cabeza = mw.to_translation()
    rot = Matrix.Rotation(math.radians(grados), 4, eje)
    nueva = Matrix.Translation(cabeza) @ rot @ Matrix.Translation(-cabeza) @ mw
    pb.matrix = arm.matrix_world.inverted() @ nueva
    bpy.context.view_layer.update()


def pose_miniatura(arm):
    """De la pose T a una pose de figura de mesa: brazos abajo y codos algo flexionados."""
    # el personaje mira hacia -Y; su brazo izquierdo está en +X
    girar_hueso(arm, "upperarm_l", Vector((0, 1, 0)), 68)
    girar_hueso(arm, "upperarm_r", Vector((0, 1, 0)), -68)
    girar_hueso(arm, "upperarm_l", Vector((1, 0, 0)), -8)
    girar_hueso(arm, "upperarm_r", Vector((1, 0, 0)), -8)
    # antebrazos hacia delante (codo flexionado)
    girar_hueso(arm, "lowerarm_r", Vector((1, 0, 0)), -38)
    girar_hueso(arm, "lowerarm_l", Vector((1, 0, 0)), -22)
    # piernas ligeramente abiertas (postura firme)
    girar_hueso(arm, "thigh_l", Vector((0, 1, 0)), -4)
    girar_hueso(arm, "thigh_r", Vector((0, 1, 0)), 4)


def proporciones(arm, raza):
    for b in arm.data.bones:
        b.inherit_scale = "NONE"
    huesos = dict(raza["huesos"])
    # los hombros se separan tanto como se ensancha el torso
    if "spine_03" in huesos:
        sx = huesos["spine_03"][0]
        huesos.setdefault("clavicle_l", (1, sx, 1))
        huesos.setdefault("clavicle_r", (1, sx, 1))
    for nombre, s in huesos.items():
        if nombre in arm.pose.bones:
            arm.pose.bones[nombre].scale = s
    bpy.context.view_layer.update()


# ------------------------------------------------------------ rasgos de raza
def _obj_desde_bm(bm, nombre, mat):
    me = bpy.data.meshes.new(nombre)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(nombre, me)
    bpy.context.collection.objects.link(o)
    o.data.materials.append(mat)
    return o


def cono(nombre, mat, base, punta, radio, lados=6, suave=False, aplastar=None):
    """Cono de base→punta (orejas, colmillos, cuernos...). aplastar=(sx, sy) en su propio eje."""
    bm = bmesh.new()
    d = punta - base
    largo = d.length
    bmesh.ops.create_cone(bm, cap_ends=True, segments=lados, radius1=radio, radius2=0.0, depth=largo)
    if aplastar:
        bmesh.ops.scale(bm, vec=Vector((aplastar[0], aplastar[1], 1)), verts=bm.verts)
    rot = Vector((0, 0, 1)).rotation_difference(d.normalized()).to_matrix().to_4x4()
    bmesh.ops.transform(bm, matrix=Matrix.Translation(base + d * 0.5) @ rot, verts=bm.verts)
    o = _obj_desde_bm(bm, nombre, mat)
    for p in o.data.polygons:
        p.use_smooth = suave
    return o


def cuerno_curvo(nombre, mat, base, direccion, curva, radio, segmentos=6):
    """Cuerno hecho de conos encadenados que se curvan."""
    partes = []
    pos = base.copy()
    d = direccion.normalized()
    r = radio
    for i in range(segmentos):
        largo = radio * 1.6
        sig = pos + d * largo
        partes.append(cono(f"{nombre}{i}", mat, pos, sig + d * (largo * 0.25), r, 6))
        pos = sig
        d = (d + curva).normalized()
        r *= 0.8
    return partes


def transferir_uv(obj, cuerpo):
    """Copia las UV de la piel más cercana para que los rasgos tengan el mismo tono."""
    if not cuerpo.data.uv_layers:
        return
    obj.data.uv_layers.new(name=cuerpo.data.uv_layers[0].name)
    mod = obj.modifiers.new("uv", "DATA_TRANSFER")
    mod.object = cuerpo
    mod.use_loop_data = True
    mod.data_types_loops = {"UV"}
    mod.loop_mapping = "POLYINTERP_NEAREST"
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier="uv")


def rasgos(raza, cuerpo, arm, piel):
    mn, mx = huesos_cabeza_bbox(cuerpo, arm)
    c = (mn + mx) / 2
    t = mx - mn          # tamaño de la cabeza
    frente = mn.y        # la cara mira a -Y
    hechos = []
    hueso = mat_hueso = material_color("hueso", (0.92, 0.88, 0.75), 0.5)
    for ex in raza["extras"]:
        if ex in ("orejas_elfo", "orejas_trol", "orejas_goblin", "orejas_cortas"):
            largo = {"orejas_elfo": 0.55, "orejas_trol": 0.9, "orejas_goblin": 1.0, "orejas_cortas": 0.25}[ex]
            subida = {"orejas_elfo": 0.35, "orejas_trol": 0.15, "orejas_goblin": 0.2, "orejas_cortas": 0.3}[ex]
            for s in (-1, 1):
                base = Vector((c.x + s * t.x * 0.47, c.y + t.y * 0.05, c.z + t.z * 0.02))
                punta = base + Vector((s * t.x * largo, t.y * 0.25, t.z * subida))
                hechos.append(cono("oreja", piel, base, punta, t.z * 0.13, 5, aplastar=(1, 0.4)))
        elif ex in ("colmillos", "colmillos_trol"):
            largo = 0.4 if ex == "colmillos" else 0.6
            for s in (-1, 1):
                base = Vector((c.x + s * t.x * 0.17, frente + t.y * 0.04, mn.z + t.z * 0.2))
                punta = base + Vector((s * t.x * 0.1, -t.y * 0.12, t.z * largo))
                hechos.append(cono("colmillo", mat_hueso, base, punta, t.x * 0.085, 6))
        elif ex == "nariz_gnomo" or ex == "nariz_goblin":
            largo = 0.3 if ex == "nariz_gnomo" else 0.45
            base = Vector((c.x, frente + t.y * 0.12, c.z - t.z * 0.08))
            punta = base + Vector((0, -t.y * largo, -t.z * 0.08))
            hechos.append(cono("nariz", piel, base, punta, t.x * 0.1, 6, suave=True))
        elif ex == "barba_enano":
            mat = material_color("barba", (0.45, 0.22, 0.1), 0.9)
            base = Vector((c.x, frente + t.y * 0.25, mn.z + t.z * 0.35))
            punta = base + Vector((0, -t.y * 0.15, -t.z * 0.95))
            hechos.append(cono("barba", mat, base + Vector((0, -t.y * 0.12, 0)), punta, t.x * 0.4, 7, aplastar=(1, 0.6)))
        elif ex == "cuernos_tiefling":
            mat = material_color("cuerno", (0.18, 0.12, 0.12), 0.5)
            for s in (-1, 1):
                base = Vector((c.x + s * t.x * 0.25, c.y, mx.z - t.z * 0.12))
                hechos += cuerno_curvo("cuerno", mat, base, Vector((s * 0.3, 0.6, 1)), Vector((0, 0.5, -0.3)),
                                       t.x * 0.2)
        elif ex == "cabeza_toro":
            mat = material_color("cuerno", (0.85, 0.8, 0.65), 0.5)
            hocico = Vector((c.x, frente - t.y * 0.05, c.z - t.z * 0.15))
            o = cono("hocico", piel, hocico + Vector((0, t.y * 0.4, 0)), hocico - Vector((0, t.y * 0.25, 0)),
                     t.x * 0.32, 8, suave=True)
            hechos.append(o)
            hechos.append(cono("nariz", material_color("negro", (0.1, 0.08, 0.08)), hocico - Vector((0, t.y * 0.12, 0)),
                               hocico - Vector((0, t.y * 0.28, 0)), t.x * 0.2, 8))
            for s in (-1, 1):
                base = Vector((c.x + s * t.x * 0.42, c.y, mx.z - t.z * 0.2))
                hechos += cuerno_curvo("cuerno", mat, base, Vector((s * 1, 0, 0.25)), Vector((0, -0.2, 0.45)),
                                       t.x * 0.12)
        elif ex == "cabeza_dragon":
            mat = material_color("cuerno", (0.25, 0.18, 0.15), 0.5)
            hocico = Vector((c.x, frente, c.z - t.z * 0.1))
            hechos.append(cono("hocico", piel, hocico + Vector((0, t.y * 0.5, t.z * 0.05)),
                               hocico - Vector((0, t.y * 0.6, 0)), t.x * 0.34, 6, aplastar=(1, 0.7)))
            for s in (-1, 1):
                base = Vector((c.x + s * t.x * 0.2, c.y + t.y * 0.2, mx.z - t.z * 0.15))
                hechos += cuerno_curvo("cuerno", mat, base, Vector((s * 0.2, 1, 0.5)), Vector((0, 0.2, -0.2)),
                                       t.x * 0.16, 5)
                hechos.append(cono("cresta", piel, Vector((c.x, c.y + t.y * 0.45, c.z + s * t.z * 0.2)),
                                   Vector((c.x, c.y + t.y * 0.8, c.z + s * t.z * 0.2 + t.z * 0.1)), t.x * 0.08, 4))
        elif ex in ("cola_dragon", "cola_tiefling"):
            pel = arm.matrix_world @ arm.pose.bones["pelvis"].head
            grosor = 0.07 if ex == "cola_dragon" else 0.025
            pos = Vector((pel.x, pel.y + 0.08, pel.z - 0.02))
            d = Vector((0, 1, -0.6)).normalized()
            for i in range(7 if ex == "cola_dragon" else 9):
                sig = pos + d * 0.13
                hechos.append(cono("cola", piel, pos, sig + d * 0.05, grosor * (1 - i * 0.1), 6, suave=True))
                pos = sig
                d = (d + Vector((0, 0.1, 0.22 if ex == "cola_tiefling" else 0.12))).normalized()
            if ex == "cola_tiefling":
                hechos.append(cono("punta", material_color("cuerno", (0.18, 0.12, 0.12)), pos, pos + d * 0.09, 0.04, 3))
        elif ex == "cabeza_oso":
            negro = material_color("pelaje_negro", (0.08, 0.07, 0.07), 0.9)
            blanco = material_color("pelaje_blanco", (0.92, 0.9, 0.85), 0.9)
            for s in (-1, 1):
                bm = bmesh.new()
                bmesh.ops.create_icosphere(bm, subdivisions=2, radius=t.x * 0.2)
                bmesh.ops.translate(bm, vec=Vector((c.x + s * t.x * 0.42, c.y, mx.z - t.z * 0.08)), verts=bm.verts)
                hechos.append(_obj_desde_bm(bm, "oreja", negro))
                bm = bmesh.new()
                bmesh.ops.create_icosphere(bm, subdivisions=2, radius=t.x * 0.13)
                bmesh.ops.scale(bm, vec=Vector((1, 0.4, 1.2)), verts=bm.verts)
                bmesh.ops.translate(bm, vec=Vector((c.x + s * t.x * 0.18, frente + t.y * 0.06, c.z + t.z * 0.05)),
                                    verts=bm.verts)
                hechos.append(_obj_desde_bm(bm, "mancha", negro))
            hocico = Vector((c.x, frente, c.z - t.z * 0.15))
            hechos.append(cono("hocico", blanco, hocico + Vector((0, t.y * 0.35, 0)), hocico - Vector((0, t.y * 0.22, 0)),
                               t.x * 0.26, 8, suave=True, aplastar=(1, 0.8)))
            hechos.append(cono("nariz", negro, hocico - Vector((0, t.y * 0.12, -t.z * 0.04)),
                               hocico - Vector((0, t.y * 0.24, -t.z * 0.04)), t.x * 0.1, 6))
        elif ex == "cabeza_lobo":
            negro = material_color("negro", (0.1, 0.08, 0.08))
            hocico = Vector((c.x, frente, c.z - t.z * 0.12))
            hechos.append(cono("hocico", piel, hocico + Vector((0, t.y * 0.45, t.z * 0.05)),
                               hocico - Vector((0, t.y * 0.75, t.z * 0.05)), t.x * 0.3, 7, suave=True,
                               aplastar=(1, 0.75)))
            hechos.append(cono("nariz", negro, hocico - Vector((0, t.y * 0.6, -t.z * 0.02)),
                               hocico - Vector((0, t.y * 0.8, -t.z * 0.02)), t.x * 0.08, 5))
            for s in (-1, 1):
                base = Vector((c.x + s * t.x * 0.3, c.y + t.y * 0.1, mx.z - t.z * 0.15))
                hechos.append(cono("oreja", piel, base, base + Vector((s * t.x * 0.12, t.y * 0.1, t.z * 0.55)),
                                   t.x * 0.14, 4, aplastar=(1, 0.5)))
                hechos.append(cono("melena", piel, Vector((c.x + s * t.x * 0.4, c.y, c.z - t.z * 0.2)),
                                   Vector((c.x + s * t.x * 0.75, c.y + t.y * 0.3, c.z - t.z * 0.45)), t.x * 0.18, 5))
        elif ex == "cola_lobo":
            pel = arm.matrix_world @ arm.pose.bones["pelvis"].head
            base = Vector((pel.x, pel.y + 0.1, pel.z - 0.05))
            hechos.append(cono("cola", piel, base, base + Vector((0, 0.45, -0.45)), 0.09, 7, suave=True))
        elif ex == "marcas_goliat":
            pass  # las marcas van pintadas en la textura (más adelante)
        elif ex == "ojos_brillantes":
            mat = material_color("ojo_brillante", (0.5, 1.0, 0.4), 0.3, emision=3)
            for s in (-1, 1):
                p = Vector((c.x + s * t.x * 0.17, frente + t.y * 0.12, c.z + t.z * 0.06))
                bm = bmesh.new()
                bmesh.ops.create_icosphere(bm, subdivisions=1, radius=t.x * 0.05)
                bmesh.ops.translate(bm, vec=p, verts=bm.verts)
                hechos.append(_obj_desde_bm(bm, "ojo", mat))
    for o in hechos:
        if o.data.materials and o.data.materials[0] == piel:
            transferir_uv(o, cuerpo)
    return hechos


# ------------------------------------------------------------------- montaje
def enlazar_a_hueso(obj, arm, hueso):
    """Convierte un objeto suelto en malla deformada por un solo hueso (peso 1)."""
    mw = obj.matrix_world.copy()
    obj.parent = arm
    obj.parent_type = "OBJECT"
    obj.matrix_world = mw
    for g in list(obj.vertex_groups):
        obj.vertex_groups.remove(g)
    g = obj.vertex_groups.new(name=hueso)
    g.add(range(len(obj.data.vertices)), 1.0, "REPLACE")
    if not any(m.type == "ARMATURE" for m in obj.modifiers):
        m = obj.modifiers.new("Armature", "ARMATURE")
        m.object = arm


def pose_como_reposo(arm, mallas):
    """Hornea la pose actual en las mallas y la convierte en la pose de reposo del esqueleto."""
    for o in mallas:
        mods = [m for m in o.modifiers if m.type == "ARMATURE"]
        if not mods:
            continue
        bpy.context.view_layer.objects.active = o
        nombre = mods[0].name
        bpy.ops.object.modifier_apply(modifier=nombre)
        m = o.modifiers.new("Armature", "ARMATURE")
        m.object = arm
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="POSE")
    bpy.ops.pose.select_all(action="SELECT")
    bpy.ops.pose.armature_apply(selected=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    for b in arm.data.bones:
        b.inherit_scale = "FULL"


def construir(raza_id, sexo):
    """Importa el cuerpo base, aplica la raza y deja la pose de figura como reposo.
    Devuelve (armadura, cuerpo, mallas)."""
    raza = R.RAZAS[raza_id]
    objs = importar(BASES[sexo])
    for o in list(objs):
        if o.name.startswith("Icosphere"):
            bpy.data.objects.remove(o)
            objs.remove(o)
    arm = next(o for o in objs if o.type == "ARMATURE")
    arm.name = "esqueleto"
    cuerpo = max((o for o in objs if o.type == "MESH"), key=lambda o: len(o.data.vertices))
    cuerpo.name = "cuerpo"
    tono, rgb = raza["piel"]
    img = tenir_textura(sexo, tono, rgb, f"piel_{raza_id}_{sexo}")
    piel = material_textura(f"piel_{raza_id}", img)
    cuerpo.data.materials[0] = piel
    for o in objs:
        if o.type == "MESH":
            for m in o.data.materials:
                quitar_mapas_extra(m)
    pelo = (raza.get("pelo") or {}).get(sexo)
    if pelo:
        ruta = os.path.join(PELO_DIR, pelo + ".gltf")
        if not os.path.exists(ruta):
            ruta = os.path.join(PELO_DIR, pelo + ".glb")
        if os.path.exists(ruta):
            for p in importar(ruta):
                if p.type == "MESH":
                    p.name = "pelo"
                    color = raza.get("color_pelo", (0.35, 0.22, 0.12))
                    ruta_tex = os.path.join(RAIZ, "Hairstyles", "Textures", "T_Hair_1_BaseColor.png")
                    imgp = tenir_textura(sexo, None, color, f"pelo_{raza_id}", ruta=ruta_tex, lado=512)
                    p.data.materials.clear()
                    p.data.materials.append(material_textura(f"pelo_{raza_id}", imgp))
                    enlazar_a_hueso(p, arm, "Head")
                    objs.append(p)
                elif p.type == "EMPTY":
                    bpy.data.objects.remove(p)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="POSE")
    proporciones(arm, raza)
    pose_miniatura(arm)
    bpy.ops.object.mode_set(mode="OBJECT")
    mallas = [o for o in objs if o.type == "MESH"]
    pose_como_reposo(arm, mallas)
    extras = rasgos(raza, cuerpo, arm, piel)
    for o in extras:
        # colas a la pelvis; lo demás a la cabeza
        enlazar_a_hueso(o, arm, "pelvis" if o.name.startswith(("cola", "punta")) else "Head")
    return arm, cuerpo, mallas + extras


# ---------------------------------------------------------------- equipo
HUESO_GRUPO = {"espada": "hand_r", "hacha": "hand_r", "maza": "hand_r", "daga": "hand_r", "martillo": "hand_r",
               "lanza": "hand_r", "baston": "hand_r", "arco": "hand_l", "escudo": "lowerarm_l",
               "casco": "Head", "sombrero": "Head", "corona": "Head", "capa": "spine_03"}


def equipar(cuerpo, arm):
    import importlib
    import equipo as EQ
    importlib.reload(EQ)
    bbox = huesos_cabeza_bbox(cuerpo, arm)
    piezas = EQ.generar(cuerpo, arm, bbox)
    for o in piezas:
        bpy.context.view_layer.objects.active = o
        # hornear inflado/simplificado/grosor antes de deformar con el esqueleto
        for m in list(o.modifiers):
            if m.type != "ARMATURE":
                bpy.ops.object.modifier_apply(modifier=m.name)
        if not o.vertex_groups:
            grupo = o["grupo"]
            hueso = HUESO_GRUPO.get(grupo)
            if hueso is None:  # hombreras: al brazo más cercano
                cen = sum((o.matrix_world @ v.co for v in o.data.vertices), Vector()) / max(1, len(o.data.vertices))
                hueso = min(("upperarm_l", "upperarm_r"),
                            key=lambda b: (arm.matrix_world @ arm.data.bones[b].head_local - cen).length)
            enlazar_a_hueso(o, arm, hueso)
    # unir las piezas de un mismo grupo
    grupos = {}
    for o in piezas:
        grupos.setdefault(o["grupo"], []).append(o)
    final = {}
    for g, objs in grupos.items():
        bpy.ops.object.select_all(action="DESELECT")
        for o in objs:
            o.select_set(True)
        bpy.context.view_layer.objects.active = objs[0]
        if len(objs) > 1:
            bpy.ops.object.join()
        objs[0].name = g
        final[g] = objs[0]
    return final


def escalar(arm, factor):
    """Escala el conjunto (esqueleto + hijos) y aplica la escala."""
    bpy.ops.object.select_all(action="DESELECT")
    arm.scale = (factor, factor, factor)
    arm.select_set(True)
    for o in arm.children:
        o.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)


def simplificar(obj, ratio):
    m = obj.modifiers.new("simplificar", "DECIMATE")
    m.ratio = ratio
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_move_to_index(modifier=m.name, index=0)
    bpy.ops.object.modifier_apply(modifier=m.name)


# ------------------------------------------------------------- animaciones
FPS = 24


def _girar(arm, hueso, eje, grados, pivote=None):
    pb = arm.pose.bones[hueso]
    mw = arm.matrix_world @ pb.matrix
    c = pivote if pivote is not None else mw.to_translation()
    rot = Matrix.Rotation(math.radians(grados), 4, Vector(eje))
    pb.matrix = arm.matrix_world.inverted() @ (Matrix.Translation(c) @ rot @ Matrix.Translation(-c) @ mw)
    bpy.context.view_layer.update()


def _mover(arm, hueso, delta):
    pb = arm.pose.bones[hueso]
    mw = arm.matrix_world @ pb.matrix
    pb.matrix = arm.matrix_world.inverted() @ (Matrix.Translation(Vector(delta)) @ mw)
    bpy.context.view_layer.update()


X, Y, Z = (1, 0, 0), (0, 1, 0), (0, 0, 1)


def animaciones(arm, altura):
    """Animaciones genéricas. El personaje mira a -Y; su izquierda está en +X.
    Girar sobre X con ángulo negativo lleva una extremidad hacia delante."""
    h = altura
    pie = Vector((0, 0.12 * h, 0))   # pivote para caer de espaldas (tras los talones)

    def brazos_sueltos(a):
        return []

    A = {
        # nombre: (fotogramas, bucle, [(fotograma, [operaciones])])
        "reposo": [
            (0, []),
            (24, [("rot", "spine_02", X, 2), ("rot", "upperarm_l", Y, -2), ("rot", "upperarm_r", Y, 2),
                  ("mov", "pelvis", (0, 0, -0.004 * h))]),
            (48, []),
        ],
        "caminar": [
            (0, [("rot", "thigh_l", X, -24), ("rot", "thigh_r", X, 20), ("rot", "calf_r", X, 22),
                 ("rot", "upperarm_l", X, 16), ("rot", "upperarm_r", X, -16), ("mov", "pelvis", (0, 0, -0.01 * h))]),
            (6, [("rot", "thigh_l", X, -6), ("rot", "thigh_r", X, -4), ("rot", "calf_r", X, 45),
                 ("rot", "upperarm_l", X, 5), ("rot", "upperarm_r", X, -5), ("mov", "pelvis", (0, 0, 0.012 * h))]),
            (12, [("rot", "thigh_r", X, -24), ("rot", "thigh_l", X, 20), ("rot", "calf_l", X, 22),
                  ("rot", "upperarm_r", X, 16), ("rot", "upperarm_l", X, -16), ("mov", "pelvis", (0, 0, -0.01 * h))]),
            (18, [("rot", "thigh_r", X, -6), ("rot", "thigh_l", X, -4), ("rot", "calf_l", X, 45),
                  ("rot", "upperarm_r", X, 5), ("rot", "upperarm_l", X, -5), ("mov", "pelvis", (0, 0, 0.012 * h))]),
            (24, [("rot", "thigh_l", X, -24), ("rot", "thigh_r", X, 20), ("rot", "calf_r", X, 22),
                  ("rot", "upperarm_l", X, 16), ("rot", "upperarm_r", X, -16), ("mov", "pelvis", (0, 0, -0.01 * h))]),
        ],
        "atacar": [
            (0, []),
            (8, [("rot", "spine_02", Z, -20), ("rot", "spine_02", X, 8), ("rot", "upperarm_r", X, -120),
                 ("rot", "lowerarm_r", X, -40), ("rot", "thigh_r", X, 10), ("rot", "thigh_l", X, -8)]),
            (12, [("rot", "spine_02", Z, 25), ("rot", "spine_02", X, -15), ("rot", "upperarm_r", X, -45),
                  ("rot", "lowerarm_r", X, 5), ("rot", "hand_r", X, 75), ("rot", "thigh_r", X, 14),
                  ("rot", "thigh_l", X, -20), ("mov", "pelvis", (0, -0.05 * h, -0.02 * h))]),
            (16, [("rot", "spine_02", Z, 15), ("rot", "spine_02", X, -8), ("rot", "upperarm_r", X, -35),
                  ("rot", "thigh_l", X, -10)]),
            (26, []),
        ],
        "recibir_golpe": [
            (0, []),
            (4, [("rot", "spine_02", X, 18), ("rot", "neck_01", X, 15), ("rot", "upperarm_l", Y, 20),
                 ("rot", "upperarm_r", Y, -20), ("mov", "pelvis", (0, 0.04 * h, -0.01 * h))]),
            (14, []),
        ],
        "muerte": [
            (0, []),
            (8, [("rot", "spine_02", X, -20), ("rot", "neck_01", X, -15), ("rot", "calf_l", X, 30),
                 ("rot", "calf_r", X, 25), ("mov", "pelvis", (0, 0, -0.05 * h))]),
            (22, [("rot", "root", X, 80, pie), ("rot", "upperarm_l", Y, 40), ("rot", "upperarm_r", Y, -50),
                  ("rot", "neck_01", X, 20), ("rot", "thigh_l", X, -10)]),
            (26, [("rot", "root", X, 88, pie), ("rot", "upperarm_l", Y, 50), ("rot", "upperarm_r", Y, -60),
                  ("rot", "neck_01", X, 10), ("rot", "thigh_l", X, -10)]),
            (36, [("rot", "root", X, 88, pie), ("rot", "upperarm_l", Y, 50), ("rot", "upperarm_r", Y, -60),
                  ("rot", "neck_01", X, 10), ("rot", "thigh_l", X, -10)]),
        ],
        "hablar": [
            (0, []),
            (8, [("rot", "Head", X, -6), ("rot", "upperarm_r", X, -25), ("rot", "lowerarm_r", X, -35),
                 ("rot", "hand_r", Y, 25)]),
            (16, [("rot", "Head", Z, 8), ("rot", "upperarm_r", X, -30), ("rot", "lowerarm_r", X, -25),
                  ("rot", "hand_r", Y, -15)]),
            (26, [("rot", "Head", X, 5), ("rot", "upperarm_l", X, -20), ("rot", "lowerarm_l", X, -40),
                  ("rot", "upperarm_r", X, -10)]),
            (36, [("rot", "Head", Z, -6), ("rot", "upperarm_l", X, -10), ("rot", "lowerarm_l", X, -20)]),
            (48, []),
        ],
        "interactuar": [
            (0, []),
            (10, [("rot", "spine_01", X, -14), ("rot", "upperarm_r", X, -55), ("rot", "lowerarm_r", X, 20),
                  ("rot", "Head", X, 10), ("rot", "calf_l", X, 10), ("rot", "calf_r", X, 10),
                  ("mov", "pelvis", (0, 0, -0.02 * h))]),
            (20, [("rot", "spine_01", X, -14), ("rot", "upperarm_r", X, -55), ("rot", "lowerarm_r", X, 20),
                  ("rot", "hand_r", X, 30), ("rot", "Head", X, 10), ("rot", "calf_l", X, 10),
                  ("rot", "calf_r", X, 10), ("mov", "pelvis", (0, 0, -0.02 * h))]),
            (30, []),
        ],
    }
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="POSE")
    if arm.animation_data is None:
        arm.animation_data_create()
    usados = sorted({op[1] for claves in A.values() for _, ops in claves for op in ops})
    for nombre, claves in A.items():
        act = bpy.data.actions.new(nombre)
        act.use_fake_user = True
        arm.animation_data.action = act
        for f, ops in claves:
            for pb in arm.pose.bones:
                pb.rotation_mode = "QUATERNION"
                pb.rotation_quaternion = (1, 0, 0, 0)
                pb.location = (0, 0, 0)
                pb.scale = (1, 1, 1)
            bpy.context.view_layer.update()
            for op in ops:
                if op[0] == "rot":
                    _girar(arm, op[1], op[2], op[3], op[4] if len(op) > 4 else None)
                else:
                    _mover(arm, op[1], op[2])
            for b in usados:
                pb = arm.pose.bones[b]
                pb.keyframe_insert("rotation_quaternion", frame=f)
                pb.keyframe_insert("location", frame=f)
    arm.animation_data.action = None
    for pb in arm.pose.bones:
        pb.rotation_quaternion = (1, 0, 0, 0)
        pb.location = (0, 0, 0)
    bpy.ops.object.mode_set(mode="OBJECT")


# ---------------------------------------------------------------- exportar
def exportar_glb(ruta, arm, mallas, animar):
    bpy.ops.object.select_all(action="DESELECT")
    arm.select_set(True)
    for o in mallas:
        o.select_set(True)
    bpy.context.view_layer.objects.active = arm
    kw = dict(filepath=ruta, export_format="GLB", use_selection=True, export_apply=True, export_skins=True,
              export_animations=animar, export_yup=True, export_image_format="JPEG", export_jpeg_quality=85)
    if animar:
        kw.update(export_animation_mode="ACTIONS", export_force_sampling=True, export_frame_range=False,
                  export_anim_single_armature=True, export_reset_pose_bones=True)
    bpy.ops.export_scene.gltf(**kw)


def generar(raza_id, sexo, carpeta):
    limpiar()
    arm, cuerpo, mallas = construir(raza_id, sexo)
    equipo = equipar(cuerpo, arm)
    simplificar(cuerpo, 0.5)
    escalar(arm, R.RAZAS[raza_id]["escala"] / METROS_CASILLA)
    altura = max((arm.matrix_world @ v.co).z for v in cuerpo.data.vertices)
    animaciones(arm, altura)
    os.makedirs(carpeta, exist_ok=True)
    exportar_glb(os.path.join(carpeta, "cuerpo.glb"), arm, mallas, True)
    for g, o in equipo.items():
        exportar_glb(os.path.join(carpeta, g + ".glb"), arm, [o], False)
    with open(os.path.join(carpeta, "info.txt"), "w") as f:
        f.write(f"altura={altura:.4f}\n")
    return arm, mallas, equipo


# -------------------------------------------------------------------- modos
def muestra(salida, lista, equipo_ver=(), anim=None, fotograma=0):
    """Render de comprobación: todas las razas en fila (con equipo y/o un fotograma de animación)."""
    limpiar()
    x = 0.0
    for rid in lista:
        for sexo in ("m", "f"):
            nuevos_antes = set(bpy.data.objects)
            arm, cuerpo, mallas = construir(rid, sexo)
            eq = equipar(cuerpo, arm) if equipo_ver or anim else {}
            escalar(arm, R.RAZAS[rid]["escala"] / METROS_CASILLA)
            if anim:
                altura = max((arm.matrix_world @ v.co).z for v in cuerpo.data.vertices)
                animaciones(arm, altura)
                arm.animation_data.action = bpy.data.actions[anim]
                if hasattr(arm.animation_data, "action_slot") and bpy.data.actions[anim].slots:
                    arm.animation_data.action_slot = bpy.data.actions[anim].slots[0]
                for a in list(bpy.data.actions):
                    if a.name.startswith(anim) and a != bpy.data.actions[anim]:
                        pass
            for g, o in eq.items():
                if g not in equipo_ver:
                    bpy.data.objects.remove(o)
            arm.location.x += x
            # renombrar acciones para que la siguiente figura cree las suyas
            for a in bpy.data.actions:
                if not a.name.startswith("_"):
                    a.name = f"_{x}_{a.name}"
            x += 0.6
    bpy.context.scene.frame_set(fotograma)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    bpy.context.scene.collection.objects.link(cam)
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = x + 0.3
    cam.location = (x / 2 - 0.3, -10, 0.7)
    cam.rotation_euler = (math.radians(90), 0, 0)
    if os.environ.get("VISTA") == "34":       # tres cuartos: cada figura girada hacia la cámara
        for o in bpy.data.objects:
            if o.type == "ARMATURE":
                o.rotation_euler.z = math.radians(-35)
    if os.environ.get("VISTA") == "lado":   # de perfil, con las figuras escalonadas en Y
        for i, o in enumerate([o for o in bpy.data.objects if o.type == "ARMATURE"]):
            o.location = (0, i * 1.6, 0)
        cam.data.ortho_scale = 1.6 * i + 2
        cam.location = (10, 0.8 * i, 0.7)
        cam.rotation_euler = (math.radians(90), 0, math.radians(90))
    bpy.context.scene.camera = cam
    s = bpy.context.scene
    s.render.engine = "BLENDER_WORKBENCH"
    s.display.shading.light = "STUDIO"
    s.display.shading.color_type = "TEXTURE"
    s.render.resolution_x = 2400
    s.render.resolution_y = max(400, int(2400 * 1.6 / (x + 0.3)))
    s.render.filepath = salida
    bpy.ops.render.render(write_still=True)


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    salida = args[0] if args else "assets/personajes"
    modo = args[1] if len(args) > 1 else "exportar"
    lista = args[2:] or list(R.RAZAS.keys())
    if modo == "muestra":
        muestra(salida, lista)
    elif modo == "equipo":
        muestra(salida, lista, equipo_ver=tuple(os.environ.get("EQUIPO", "placas_torso,casco,espada,escudo").split(",")))
    elif modo == "anim":
        muestra(salida, lista, equipo_ver=tuple(os.environ.get("EQUIPO", "").split(",")),
                anim=os.environ.get("ANIM", "caminar"), fotograma=int(os.environ.get("FOTOGRAMA", "6")))
    else:
        for rid in lista:
            for sexo in ("m", "f"):
                generar(rid, sexo, os.path.join(salida, f"{rid}_{sexo}"))
                print("HECHO", rid, sexo, flush=True)


if __name__ == "__main__":
    main()
