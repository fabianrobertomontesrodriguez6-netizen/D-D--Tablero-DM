"""
Genera los modelos low-poly del tablero y los exporta a assets/modelos/*.glb

Uso:
  blender --background --factory-startup --python blender/generar_modelos.py -- <carpeta_salida>

Convenciones:
  - 1 unidad de Blender = 1 casilla (5 pies).
  - Origen en el centro de la base (z = 0), mirando hacia -Y (frente).
  - Las fichas NO llevan peana: el juego la dibuja con el color del bando.
"""
import bpy
import bmesh
import math
import os
import sys
from mathutils import Vector

# ---------------------------------------------------------------- utilidades
_materiales = {}


def material(nombre, rgb, rugosidad=0.85, metal=0.0, emision=None):
    clave = (nombre, rgb, emision)
    if clave in _materiales:
        return _materiales[clave]
    m = bpy.data.materials.new(nombre)
    try:
        m.use_nodes = True
    except Exception:
        pass
    m.diffuse_color = (*rgb, 1.0)
    bsdf = m.node_tree.nodes.get("Principled BSDF") if m.node_tree else None
    if bsdf:
        bsdf.inputs["Base Color"].default_value = (*rgb, 1.0)
        bsdf.inputs["Roughness"].default_value = rugosidad
        bsdf.inputs["Metallic"].default_value = metal
        if emision:
            for n in ("Emission Color", "Emission"):
                if n in bsdf.inputs:
                    bsdf.inputs[n].default_value = (*emision, 1.0)
                    break
            if "Emission Strength" in bsdf.inputs:
                bsdf.inputs["Emission Strength"].default_value = 2.0
    _materiales[clave] = m
    return m


def hex2rgb(h):
    h = h.lstrip("#")
    # Se guarda el valor sRGB tal cual: el shader del juego trabaja en sRGB
    # (estética estilizada), así el color en pantalla es el de la paleta.
    return tuple(int(h[i:i + 2], 16) / 255 for i in (0, 2, 4))


PALETA = {
    "piel": hex2rgb("#e0ac80"), "piel_osc": hex2rgb("#8d5a3b"),
    "orco": hex2rgb("#5f8a3a"), "hueso": hex2rgb("#e8e0c8"),
    "acero": hex2rgb("#a8b0b8"), "hierro": hex2rgb("#5a5f66"),
    "oro": hex2rgb("#d9a830"), "cuero": hex2rgb("#7a4e2c"),
    "madera": hex2rgb("#8a5a32"), "madera_osc": hex2rgb("#5c3a1e"),
    "azul": hex2rgb("#2f5fb0"), "morado": hex2rgb("#5b3a9a"),
    "rojo": hex2rgb("#a8322d"), "verde": hex2rgb("#3d7a3a"),
    "verde_osc": hex2rgb("#2a5a2c"), "hoja": hex2rgb("#4f9a3f"),
    "piedra": hex2rgb("#8a8a86"), "piedra_osc": hex2rgb("#5e5e5b"),
    "barba": hex2rgb("#a0522d"), "pelo": hex2rgb("#3b2a1a"),
    "gris": hex2rgb("#6e6e70"), "negro": hex2rgb("#222226"),
    "lobo": hex2rgb("#7c7f86"), "dragon": hex2rgb("#9c2a22"),
    "dragon_vientre": hex2rgb("#e0a050"), "fuego": hex2rgb("#ff8a1e"),
    "llama": hex2rgb("#ffd04a"), "magia": hex2rgb("#6fd0ff"),
    "tela": hex2rgb("#c9b48a"), "ojo": hex2rgb("#ff3020"),
    "piel_elfo": hex2rgb("#b9a0d8"), "elfo_tunica": hex2rgb("#3a3f8a"),
    "elfo_capa": hex2rgb("#22264f"), "pelo_osc": hex2rgb("#2b2440"),
    "pelo_claro": hex2rgb("#d8e4f0"), "gnomo_ropa": hex2rgb("#c0622a"),
    "pelo_rosa": hex2rgb("#e070b0"), "piel_trol": hex2rgb("#4a8a9a"),
    "pelo_rojo": hex2rgb("#d0402a"), "pelaje_toro": hex2rgb("#8a6040"),
    "piel_goblin": hex2rgb("#7ab040"), "piel_zombi": hex2rgb("#8a9a80"),
    "tela_rota": hex2rgb("#4a4048"), "magia_verde": hex2rgb("#80ff60"),
}


def mat(nombre, **kw):
    return material(nombre, PALETA[nombre], **kw)


def _fin(obj, m, nombre):
    obj.name = nombre
    obj.data.materials.clear()
    obj.data.materials.append(m)
    return obj


def caja(nombre, m, pos, dim, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=pos, rotation=rot)
    o = bpy.context.active_object
    o.scale = dim
    return _fin(o, m, nombre)


def cilindro(nombre, m, pos, radio, alto, lados=8, rot=(0, 0, 0), radio2=None):
    if radio2 is None:
        bpy.ops.mesh.primitive_cylinder_add(vertices=lados, radius=radio, depth=alto,
                                            location=pos, rotation=rot)
    else:
        bpy.ops.mesh.primitive_cone_add(vertices=lados, radius1=radio, radius2=radio2,
                                        depth=alto, location=pos, rotation=rot)
    return _fin(bpy.context.active_object, m, nombre)


def cono(nombre, m, pos, radio, alto, lados=8, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cone_add(vertices=lados, radius1=radio, radius2=0,
                                    depth=alto, location=pos, rotation=rot)
    return _fin(bpy.context.active_object, m, nombre)


def esfera(nombre, m, pos, radio, sub=1, escala=(1, 1, 1)):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=sub, radius=radio, location=pos)
    o = bpy.context.active_object
    o.scale = escala
    return _fin(o, m, nombre)


def limpiar():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete()
    for col in (bpy.data.meshes, bpy.data.materials):
        for b in list(col):
            if b.users == 0:
                col.remove(b)
    _materiales.clear()


def exportar(nombre, carpeta):
    objs = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    bpy.ops.object.join()
    o = bpy.context.active_object
    o.name = nombre
    # aspecto facetado low-poly
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bm.to_mesh(o.data)
    bm.free()
    for p in o.data.polygons:
        p.use_smooth = False
    ruta = os.path.join(carpeta, nombre + ".glb")
    bpy.ops.export_scene.gltf(filepath=ruta, export_format="GLB", use_selection=True,
                              export_apply=True, export_yup=True)
    print("[modelo]", ruta, "tris:", sum(len(p.vertices) - 2 for p in o.data.polygons))


# ---------------------------------------------------------------- humanoides
def cuerpo_humanoide(piel, torso, piernas, alto=1.0, ancho=1.0):
    """Cuerpo base: piernas, torso, brazos y cabeza. Devuelve alturas útiles."""
    a, w = alto, ancho
    for s in (-1, 1):
        caja("pierna", piernas, (0.09 * s * w, 0, 0.2 * a), (0.12 * w, 0.14, 0.4 * a))
        caja("brazo", torso, (0.25 * s * w, 0, 0.58 * a), (0.1 * w, 0.12, 0.34 * a))
        esfera("mano", piel, (0.25 * s * w, 0, 0.38 * a), 0.06 * w, 0)
    cilindro("torso", torso, (0, 0, 0.58 * a), 0.2 * w, 0.4 * a, 6, radio2=0.16 * w)
    esfera("cabeza", piel, (0, 0, 0.9 * a), 0.13 * w, 1)
    return a


def guerrero():
    a = cuerpo_humanoide(mat("piel"), mat("acero", rugosidad=0.4, metal=0.7), mat("cuero"))
    cilindro("casco", mat("acero", rugosidad=0.4, metal=0.7), (0, 0, 0.97 * a), 0.14, 0.12, 8, radio2=0.1)
    caja("cinturon", mat("cuero"), (0, 0, 0.4), (0.38, 0.3, 0.05))
    # escudo redondo en el brazo izquierdo
    cilindro("escudo", mat("azul"), (-0.34, -0.05, 0.55), 0.2, 0.05, 8, rot=(0, math.pi / 2, 0))
    cilindro("umbo", mat("oro", rugosidad=0.3, metal=0.8), (-0.37, -0.05, 0.55), 0.06, 0.04, 6,
             rot=(0, math.pi / 2, 0))
    # espada en la mano derecha
    caja("hoja", mat("acero", rugosidad=0.3, metal=0.8), (0.25, -0.08, 0.66), (0.04, 0.015, 0.5))
    caja("guarda", mat("oro", metal=0.8), (0.25, -0.08, 0.41), (0.16, 0.04, 0.03))
    caja("empunadura", mat("cuero"), (0.25, -0.08, 0.36), (0.03, 0.03, 0.08))


def mago():
    piel = mat("piel")
    tunica = mat("morado")
    cilindro("tunica", tunica, (0, 0, 0.35), 0.24, 0.7, 8, radio2=0.15)
    for s in (-1, 1):
        cilindro("manga", tunica, (0.22 * s, 0, 0.6), 0.07, 0.3, 6, radio2=0.1)
        esfera("mano", piel, (0.22 * s, 0, 0.43), 0.055, 0)
    esfera("cabeza", piel, (0, 0, 0.82), 0.12, 1)
    cono("barba", mat("tela"), (0, -0.08, 0.72), 0.08, 0.2, 6, rot=(math.pi, 0, 0))
    cilindro("ala", tunica, (0, 0, 0.9), 0.24, 0.03, 10)
    cono("sombrero", tunica, (0, 0.03, 1.1), 0.14, 0.4, 8, rot=(-0.2, 0, 0))
    cilindro("baculo", mat("madera"), (0.22, -0.05, 0.6), 0.025, 1.2, 6)
    esfera("orbe", mat("magia", emision=PALETA["magia"]), (0.22, -0.05, 1.24), 0.07, 1)


def arquero():
    a = cuerpo_humanoide(mat("piel"), mat("verde"), mat("cuero"), alto=1.0, ancho=0.9)
    cono("capucha", mat("verde_osc"), (0, 0.02, 1.0), 0.15, 0.24, 8)
    caja("capa", mat("verde_osc"), (0, 0.12, 0.6), (0.36, 0.04, 0.6))
    cilindro("carcaj", mat("cuero"), (0.1, 0.14, 0.7), 0.05, 0.4, 6, rot=(0, 0.3, 0))
    # arco: segmentos en arco
    m = mat("madera_osc")
    for i in range(5):
        ang = -0.9 + i * 0.45
        caja("arco", m, (-0.28 + 0.06 * math.cos(ang) - 0.06, -0.1, 0.6 + 0.3 * math.sin(ang)),
             (0.03, 0.03, 0.17), rot=(0, ang, 0))
    caja("cuerda", mat("tela"), (-0.3, -0.1, 0.6), (0.005, 0.005, 0.62))


def enano():
    a = cuerpo_humanoide(mat("piel"), mat("rojo"), mat("cuero"), alto=0.72, ancho=1.25)
    cono("barba", mat("barba"), (0, -0.1, 0.55), 0.14, 0.3, 6, rot=(math.pi, 0, 0))
    cilindro("casco", mat("hierro", metal=0.7, rugosidad=0.5), (0, 0, 0.72), 0.17, 0.1, 8, radio2=0.12)
    for s in (-1, 1):
        cono("cuerno", mat("hueso"), (0.17 * s, 0, 0.78), 0.035, 0.16, 5, rot=(0, 0.9 * s, 0))
    # hacha a dos manos
    cilindro("mango", mat("madera"), (0.3, -0.05, 0.45), 0.025, 0.8, 6)
    caja("filo", mat("acero", metal=0.8, rugosidad=0.3), (0.3, -0.05, 0.78), (0.04, 0.26, 0.18))


def orco(con_hacha=True):
    a = cuerpo_humanoide(mat("orco"), mat("cuero"), mat("pelo"), alto=1.15, ancho=1.25)
    caja("hombrera", mat("hierro", metal=0.6), (-0.32, 0, 0.82), (0.18, 0.2, 0.08))
    for s in (-1, 1):
        cono("colmillo", mat("hueso"), (0.05 * s, -0.14, 1.0), 0.02, 0.07, 4)
    caja("ceja", mat("orco"), (0, -0.1, 1.1), (0.22, 0.06, 0.04))
    caja("cresta", mat("negro"), (0, 0.02, 1.2), (0.04, 0.22, 0.08))
    if not con_hacha:
        return
    # hacha grande
    cilindro("mango", mat("madera_osc"), (0.31, -0.08, 0.6), 0.03, 0.95, 6)
    cilindro("hoja", mat("hierro", metal=0.7, rugosidad=0.5), (0.31, -0.08, 1.0), 0.2, 0.04, 6,
             rot=(0, math.pi / 2, 0))


def esqueleto():
    hueso = mat("hueso")
    for s in (-1, 1):
        caja("pierna", hueso, (0.08 * s, 0, 0.22), (0.05, 0.05, 0.44))
        caja("brazo", hueso, (0.2 * s, 0, 0.6), (0.05, 0.05, 0.34))
    for i in range(4):
        caja("costilla", hueso, (0, 0, 0.5 + i * 0.07), (0.3 - i * 0.02, 0.18, 0.03))
    caja("columna", hueso, (0, 0.06, 0.6), (0.05, 0.05, 0.4))
    caja("pelvis", hueso, (0, 0, 0.44), (0.24, 0.12, 0.06))
    esfera("craneo", hueso, (0, 0, 0.9), 0.13, 1, escala=(0.9, 1, 1))
    for s in (-1, 1):
        esfera("ojo", mat("ojo", emision=PALETA["ojo"]), (0.045 * s, -0.11, 0.91), 0.03, 0)
    caja("espada", mat("hierro", metal=0.6), (0.2, -0.06, 0.62), (0.035, 0.015, 0.45))
    cilindro("escudo", mat("madera_osc"), (-0.26, -0.03, 0.55), 0.15, 0.04, 6, rot=(0, math.pi / 2, 0))


def lobo():
    m = mat("lobo")
    caja("cuerpo", m, (0, 0.05, 0.42), (0.3, 0.7, 0.3))
    caja("pecho", m, (0, -0.25, 0.47), (0.32, 0.2, 0.34))
    caja("cabeza", m, (0, -0.42, 0.6), (0.22, 0.22, 0.2))
    caja("hocico", m, (0, -0.58, 0.55), (0.12, 0.16, 0.1))
    caja("nariz", mat("negro"), (0, -0.66, 0.58), (0.05, 0.03, 0.04))
    for s in (-1, 1):
        cono("oreja", m, (0.07 * s, -0.4, 0.75), 0.05, 0.12, 4)
        esfera("ojo", mat("oro", emision=PALETA["oro"]), (0.07 * s, -0.53, 0.64), 0.022, 0)
        for y in (-0.2, 0.3):
            caja("pata", m, (0.11 * s, y, 0.15), (0.08, 0.09, 0.3))
    caja("cola", m, (0, 0.5, 0.5), (0.08, 0.35, 0.08), rot=(-0.6, 0, 0))


def dragon():
    """Criatura grande: ocupa 2x2 casillas."""
    m = mat("dragon", rugosidad=0.6)
    v = mat("dragon_vientre")
    esfera("cuerpo", m, (0, 0.1, 0.75), 0.45, 1, escala=(1, 1.5, 0.9))
    esfera("vientre", v, (0, 0, 0.62), 0.36, 1, escala=(0.9, 1.4, 0.8))
    # cuello y cabeza
    cilindro("cuello", m, (0, -0.65, 1.15), 0.16, 0.7, 6, rot=(-0.7, 0, 0), radio2=0.12)
    caja("cabeza", m, (0, -0.95, 1.45), (0.28, 0.4, 0.22))
    caja("mandibula", v, (0, -1.05, 1.35), (0.22, 0.32, 0.08))
    for s in (-1, 1):
        cono("cuerno", mat("hueso"), (0.1 * s, -0.8, 1.62), 0.05, 0.3, 5, rot=(0.9, 0, 0.3 * s))
        esfera("ojo", mat("llama", emision=PALETA["llama"]), (0.13 * s, -1.06, 1.5), 0.035, 0)
        # patas
        for y in (-0.35, 0.5):
            caja("pata", m, (0.33 * s, y, 0.25), (0.16, 0.2, 0.5))
            caja("garra", mat("hueso"), (0.33 * s, y - 0.1, 0.03), (0.18, 0.1, 0.06))
        # alas: membrana triangular + hueso
        bm = bmesh.new()
        p = [Vector((0.3 * s, 0, 1.1)), Vector((1.4 * s, 0.1, 1.7)),
             Vector((1.3 * s, 0.9, 0.95)), Vector((0.3 * s, 0.6, 1.0))]
        vs = [bm.verts.new(q) for q in p]
        bm.faces.new(vs if s > 0 else list(reversed(vs)))
        me = bpy.data.meshes.new("ala")
        bm.to_mesh(me)
        bm.free()
        ob = bpy.data.objects.new("ala", me)
        bpy.context.collection.objects.link(ob)
        mod = ob.modifiers.new("grosor", "SOLIDIFY")
        mod.thickness = 0.04
        bpy.context.view_layer.objects.active = ob
        ob.select_set(True)
        bpy.ops.object.modifier_apply(modifier="grosor")
        ob.data.materials.append(mat("rojo"))
        caja("hueso_ala", m, (0.85 * s, 0.05, 1.4), (1.15, 0.07, 0.07), rot=(0, -0.5 * s, 0))
    # cola en segmentos
    for i in range(5):
        r = 0.18 - i * 0.03
        cilindro("cola", m, (0, 0.85 + i * 0.25, 0.6 - i * 0.1), r, 0.3, 6,
                 rot=(math.pi / 2 + 0.3, 0, 0), radio2=r * 0.8)
    cono("punta", m, (0, 2.1, 0.12), 0.1, 0.25, 4, rot=(math.pi / 2 + 0.3, 0, 0))


def elfo():
    a = cuerpo_humanoide(mat("piel_elfo"), mat("elfo_tunica"), mat("pelo_osc"), alto=1.12, ancho=0.85)
    for s in (-1, 1):
        cono("oreja", mat("piel_elfo"), (0.15 * s, 0.0, 1.05), 0.035, 0.28, 4, rot=(0, 1.1 * s, 0))
    cono("pelo", mat("pelo_claro"), (0, 0.05, 0.98), 0.15, 0.45, 6, rot=(math.pi + 0.25, 0, 0))
    caja("capa", mat("elfo_capa"), (0, 0.12, 0.66), (0.34, 0.04, 0.62))
    # dos hojas curvas
    for s in (-1, 1):
        caja("hoja", mat("acero", metal=0.8, rugosidad=0.3), (0.24 * s, -0.12, 0.45),
             (0.03, 0.3, 0.04), rot=(0.4, 0, 0))


def gnomo():
    a = cuerpo_humanoide(mat("piel"), mat("gnomo_ropa"), mat("cuero"), alto=0.55, ancho=1.0)
    esfera("cabezota", mat("piel"), (0, 0, 0.52), 0.13, 1)
    for s in (-1, 1):
        esfera("pelo", mat("pelo_rosa"), (0.12 * s, 0.03, 0.6), 0.07, 0)
        cilindro("gafas", mat("oro", metal=0.8), (0.05 * s, -0.12, 0.55), 0.035, 0.02, 8,
                 rot=(math.pi / 2, 0, 0))
    cilindro("llave", mat("acero", metal=0.8), (0.18, -0.05, 0.35), 0.02, 0.35, 6, rot=(0.3, 0, 0))
    caja("cabeza_llave", mat("acero", metal=0.8), (0.18, -0.1, 0.52), (0.1, 0.04, 0.06))


def trol():
    piel = mat("piel_trol")
    cuerpo_humanoide(piel, mat("cuero"), mat("tela"), alto=1.3, ancho=1.0)
    caja("joroba", piel, (0, 0.08, 0.95), (0.3, 0.2, 0.16))
    for s in (-1, 1):
        cono("colmillo", mat("hueso"), (0.06 * s, -0.15, 1.17), 0.03, 0.2, 4, rot=(0, -0.3 * s, 0))
        cono("oreja", piel, (0.16 * s, 0, 1.2), 0.04, 0.22, 4, rot=(0, 1.3 * s, 0))
    cono("cresta", mat("pelo_rojo"), (0, 0.02, 1.36), 0.08, 0.3, 5)
    cilindro("lanza", mat("madera"), (0.33, -0.08, 0.8), 0.022, 1.5, 6)
    cono("punta", mat("hierro", metal=0.7), (0.33, -0.08, 1.62), 0.05, 0.16, 4)


def minotauro():
    """Hombre-toro grande y robusto."""
    piel = mat("pelaje_toro")
    cuerpo_humanoide(piel, mat("cuero"), piel, alto=1.35, ancho=1.45)
    caja("hocico", mat("piel_osc"), (0, -0.2, 1.15), (0.16, 0.12, 0.12))
    esfera("aro", mat("oro", metal=0.8), (0, -0.27, 1.1), 0.03, 0)
    for s in (-1, 1):
        cono("cuerno", mat("hueso"), (0.22 * s, 0, 1.33), 0.05, 0.28, 5, rot=(0, 1.2 * s, 0))
        caja("pezuna", mat("negro"), (0.13 * s, -0.02, 0.04), (0.18, 0.2, 0.08))
    cilindro("totem", mat("madera"), (0.4, -0.08, 0.75), 0.04, 1.4, 6)
    cilindro("maza", mat("madera_osc"), (0.4, -0.08, 1.45), 0.13, 0.25, 6)


def goblin():
    piel = mat("piel_goblin")
    cuerpo_humanoide(piel, mat("cuero"), mat("pelo"), alto=0.6, ancho=0.9)
    esfera("cabezota", piel, (0, -0.02, 0.6), 0.14, 1)
    cono("nariz", piel, (0, -0.16, 0.58), 0.035, 0.14, 4, rot=(math.pi / 2, 0, 0))
    for s in (-1, 1):
        cono("oreja", piel, (0.2 * s, 0, 0.64), 0.05, 0.28, 4, rot=(0, 1.4 * s, 0))
    caja("bomba_mecha", mat("tela"), (-0.22, -0.05, 0.42), (0.02, 0.02, 0.08))
    esfera("bomba", mat("negro"), (-0.22, -0.05, 0.33), 0.08, 1)
    caja("daga", mat("hierro", metal=0.7), (0.22, -0.08, 0.35), (0.025, 0.015, 0.2))


def zombi():
    piel = mat("piel_zombi")
    for s in (-1, 1):
        caja("pierna", mat("tela_rota"), (0.09 * s, 0, 0.2), (0.11, 0.13, 0.4))
        # brazos extendidos hacia delante
        caja("brazo", piel, (0.2 * s, -0.2, 0.72), (0.09, 0.38, 0.09))
    cilindro("torso", mat("tela_rota"), (0, 0.02, 0.58), 0.18, 0.4, 6, radio2=0.15, rot=(0.15, 0, 0))
    esfera("cabeza", piel, (0.03, -0.04, 0.9), 0.12, 1)
    caja("costillas", mat("hueso"), (0.08, -0.16, 0.6), (0.1, 0.04, 0.12))
    for s in (-1, 1):
        esfera("ojo", mat("magia_verde", emision=PALETA["magia_verde"]), (0.045 * s + 0.03, -0.14, 0.92), 0.025, 0)


# ------------------------------------------------- piezas para la intro animada
def intro_orco():
    orco(con_hacha=False)


def intro_hacha():
    """Hacha a dos manos con el origen en la empuñadura y el mango hacia arriba (+Z)."""
    cilindro("mango", mat("madera_osc"), (0, 0, 0.45), 0.035, 1.15, 6)
    for s in (-1, 1):
        cilindro("hoja", mat("hierro", metal=0.7, rugosidad=0.5), (0, 0.13 * s, 0.9), 0.24, 0.05, 6,
                 rot=(0, math.pi / 2, 0))
    cono("punta", mat("hierro", metal=0.7), (0, 0, 1.1), 0.05, 0.16, 4)


def intro_flecha():
    """Flecha a lo largo de -Y (en el juego, +Z), centrada en el origen."""
    cilindro("asta", mat("madera"), (0, 0, 0), 0.015, 0.7, 5, rot=(math.pi / 2, 0, 0))
    cono("punta", mat("hierro", metal=0.7), (0, -0.4, 0), 0.035, 0.1, 4, rot=(math.pi / 2, 0, 0))
    for s in (-1, 1):
        caja("pluma", mat("rojo"), (0, 0.3, 0), (0.005 * (1 if s > 0 else 12), 0.12, 0.06 * (12 if s > 0 else 1) / 12))


INTRO = {"orco": intro_orco, "hacha": intro_hacha, "flecha": intro_flecha}


# ---------------------------------------------------------------- decorado
def pino():
    cilindro("tronco", mat("madera_osc"), (0, 0, 0.25), 0.08, 0.5, 6)
    for i, (r, h) in enumerate(((0.45, 0.6), (0.36, 0.55), (0.25, 0.45))):
        cono("copa", mat("verde_osc"), (0, 0, 0.6 + i * 0.35), r, h, 7, rot=(0, 0, i * 0.4))


def arbol():
    cilindro("tronco", mat("madera"), (0, 0, 0.35), 0.1, 0.7, 6, radio2=0.07)
    esfera("copa", mat("hoja"), (0, 0, 1.0), 0.42, 1, escala=(1, 1, 0.85))
    esfera("copa2", mat("verde"), (0.2, 0.1, 0.85), 0.25, 1)
    esfera("copa3", mat("verde"), (-0.18, -0.12, 0.9), 0.22, 1)


def roca():
    esfera("roca", mat("piedra", rugosidad=1.0), (0, 0, 0.18), 0.38, 1, escala=(1.1, 0.9, 0.6))
    esfera("roca2", mat("piedra_osc", rugosidad=1.0), (0.25, 0.2, 0.1), 0.2, 1, escala=(1, 0.8, 0.7))
    # deformación para que no parezca una esfera perfecta
    import random
    random.seed(7)
    for o in bpy.context.scene.objects:
        if o.type == "MESH":
            for vtx in o.data.vertices:
                vtx.co += Vector((random.uniform(-0.12, 0.12) for _ in range(3)))


def muro():
    """Muro de piedra de 1 casilla de largo (eje X)."""
    caja("base", mat("piedra_osc", rugosidad=1.0), (0, 0, 0.06), (1.0, 0.3, 0.12))
    for fila in range(5):
        off = 0.0 if fila % 2 == 0 else 0.25
        for i in range(-1, 2):
            x = i * 0.5 + off
            if abs(x) > 0.5:
                continue
            ancho = 0.48 if abs(x) < 0.26 else 0.24
            x = max(-0.5 + ancho / 2, min(0.5 - ancho / 2, x))
            caja("bloque", mat("piedra" if (fila + i) % 2 else "piedra_osc", rugosidad=1.0),
                 (x, 0, 0.17 + fila * 0.2), (ancho, 0.26, 0.18))


def puerta():
    caja("marco_i", mat("piedra_osc"), (-0.44, 0, 0.6), (0.12, 0.3, 1.2))
    caja("marco_d", mat("piedra_osc"), (0.44, 0, 0.6), (0.12, 0.3, 1.2))
    caja("dintel", mat("piedra_osc"), (0, 0, 1.15), (1.0, 0.3, 0.14))
    for i in range(4):
        caja("tabla", mat("madera" if i % 2 else "madera_osc"), (-0.285 + i * 0.19, 0, 0.54),
             (0.18, 0.08, 1.06))
    for z in (0.25, 0.85):
        caja("herraje", mat("hierro", metal=0.7), (0, -0.05, z), (0.76, 0.02, 0.06))
    esfera("pomo", mat("oro", metal=0.8), (0.25, -0.07, 0.55), 0.035, 0)


def barril():
    cilindro("cuerpo", mat("madera"), (0, 0, 0.3), 0.24, 0.6, 10)
    for z in (0.1, 0.5):
        cilindro("aro", mat("hierro", metal=0.7), (0, 0, z), 0.25, 0.05, 10)


def cofre():
    caja("caja", mat("madera"), (0, 0, 0.17), (0.6, 0.4, 0.34))
    cilindro("tapa", mat("madera_osc"), (0, 0, 0.34), 0.2, 0.6, 6, rot=(0, math.pi / 2, 0))
    for x in (-0.22, 0.22):
        caja("refuerzo", mat("oro", metal=0.8), (x, 0, 0.27), (0.05, 0.44, 0.5))
    caja("cerradura", mat("oro", metal=0.8), (0, -0.21, 0.32), (0.08, 0.03, 0.1))


def columna():
    caja("base", mat("piedra_osc"), (0, 0, 0.08), (0.6, 0.6, 0.16))
    cilindro("fuste", mat("piedra"), (0, 0, 0.9), 0.2, 1.5, 8)
    caja("capitel", mat("piedra_osc"), (0, 0, 1.72), (0.56, 0.56, 0.14))


def hoguera():
    for i in range(5):
        ang = i * math.tau / 5
        esfera("piedra", mat("piedra_osc"), (0.3 * math.cos(ang), 0.3 * math.sin(ang), 0.06), 0.1, 0)
    for i in range(3):
        caja("tronco", mat("madera_osc"), (0, 0, 0.08), (0.45, 0.08, 0.08), rot=(0, 0, i * math.pi / 3))
    cono("fuego", mat("fuego", emision=PALETA["fuego"]), (0, 0, 0.3), 0.18, 0.4, 6)
    cono("llama", mat("llama", emision=PALETA["llama"]), (0.03, 0.02, 0.3), 0.1, 0.3, 5)


def antorcha():
    cilindro("palo", mat("madera_osc"), (0, 0, 0.5), 0.04, 1.0, 6)
    cilindro("cabeza", mat("tela"), (0, 0, 1.05), 0.07, 0.12, 6)
    cono("llama", mat("llama", emision=PALETA["llama"]), (0, 0, 1.22), 0.08, 0.24, 5)


MODELOS = {
    # fichas
    "guerrero": guerrero, "mago": mago, "arquero": arquero, "enano": enano,
    "orco": orco, "esqueleto": esqueleto, "lobo": lobo, "dragon": dragon,
    "elfo": elfo, "gnomo": gnomo, "trol": trol, "minotauro": minotauro,
    "goblin": goblin, "zombi": zombi,
    # decorado
    "pino": pino, "arbol": arbol, "roca": roca, "muro": muro, "puerta": puerta,
    "barril": barril, "cofre": cofre, "columna": columna, "hoguera": hoguera,
    "antorcha": antorcha,
}


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    carpeta = os.path.abspath(args[0] if args else "assets/modelos")
    os.makedirs(carpeta, exist_ok=True)
    for nombre, fn in MODELOS.items():
        limpiar()
        fn()
        exportar(nombre, carpeta)
    # piezas de la intro en una subcarpeta (no aparecen en el catálogo del tablero)
    sub = os.path.join(carpeta, "intro")
    os.makedirs(sub, exist_ok=True)
    for nombre, fn in INTRO.items():
        limpiar()
        fn()
        exportar(nombre, sub)


if __name__ == "__main__":
    main()
