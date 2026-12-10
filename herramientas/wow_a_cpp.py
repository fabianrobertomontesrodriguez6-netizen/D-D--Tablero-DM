"""Convierte datos/wow5e.json en src/datos_wow.inc (razas del mundo WoW 5e para el preset de campaña)."""
import json, os, sys
raiz = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
d = json.load(open(os.path.join(raiz, "datos", "wow5e.json"), encoding="utf-8"))
MODELO = {"Draenei": "draenei", "Enano": "enano", "Elfo": "elfo", "Renegado": "no_muerto", "Gnomo": "gnomo",
          "Goblin": "goblin", "Humano": "humano", "Orco": "orco", "Pandaren": "pandaren", "Tauren": "hombre_toro",
          "Trol": "trol", "Huargen": "huargen", "Elfo de sangre": "elfo_sangre", "Elfo de la noche": "elfo_noche",
          "Nocheterna": "elfo_noche", "Alto elfo": "elfo_sangre", "Elfo del Vacío": "elfo"}
ABR = {"Fuerza": "Fue", "Destreza": "Des", "Constitución": "Con", "Inteligencia": "Int", "Sabiduría": "Sab", "Carisma": "Car"}
def esc(s): return s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", " ")
out = ["// Generado por herramientas/wow_a_cpp.py a partir de datos/wow5e.json. No editar a mano.",
       "// {nombre, tamaño, velocidad m, visión m, PG extra/nivel, rasgos, modelo}"]
base = {r["nombre"] for r in d["razas"] if not r.get("variante_de")}
# las razas con subrazas jugables se representan solo por sus subrazas
con_sub = {r["variante_de"] for r in d["razas"] if r.get("variante_de")}
for r in d["razas"]:
    if r["nombre"] in con_sub:
        continue
    mej = [f"{ABR[k]} {v:+d}" for k, v in r["mejoras"].items()]
    e = r.get("mejoras_eleccion")
    if e:
        mej.append(f"+{e['valor']} a {e['cantidad']} a elegir ({', '.join(ABR[o] for o in e['opciones'])})")
    pre = ("Mejoras: " + ", ".join(mej) + ". ") if mej else ""
    pre += f"Facción: {r['faccion']}. "
    modelo = MODELO.get(r["nombre"]) or MODELO.get(r.get("variante_de", ""), "humano")
    out.append(f'{{"{esc(r["nombre"])}", "{r["tamano"]}", {float(r["velocidad_m"])}f, {float(r["vision_oscuridad_m"])}f, '
               f'{r["pg_extra_por_nivel"]}, "{esc(pre + r["rasgos"])}", "{modelo}"}},')
open(os.path.join(raiz, "src", "datos_wow.inc"), "w", encoding="utf-8").write("\n".join(out) + "\n")
print(len(out) - 2, "razas")
