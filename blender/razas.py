"""
Definición de razas a partir de los cuerpos base CC0 de Quaternius (Universal Base Characters).

Cada raza indica:
  escala      altura global respecto al humano
  huesos      escala por hueso (x, y, z) en el espacio del hueso; y = a lo largo del hueso
  piel        tinte RGB que multiplica la textura de piel clara ("claro") u oscura ("oscuro")
  extras      rasgos modelados: orejas, colmillos, cuernos, hocico, cola, barba...
  pelo        peinado por defecto (Quaternius) o None
"""

# Grupos de huesos para no repetir
PIERNAS = ["thigh_l", "thigh_r", "calf_l", "calf_r"]
BRAZOS = ["upperarm_l", "upperarm_r", "lowerarm_l", "lowerarm_r"]
TORSO = ["spine_01", "spine_02", "spine_03"]


def _h(grupo, s):
    return {b: s for b in grupo}


RAZAS = {
    # ------------------------------------------------------------ SRD 5.2.1
    "humano": dict(color_pelo=(0.35, 0.2, 0.1), escala=1.0, huesos={}, piel=("claro", (1.0, 0.95, 0.9)),
                   extras=[], pelo={"m": "Hair_SimpleParted", "f": "Hair_Long"}),
    "elfo": dict(color_pelo=(0.92, 0.88, 0.7), escala=1.02, huesos={**_h(TORSO, (0.9, 1.0, 0.9)), **_h(BRAZOS, (0.88, 1.0, 0.88)),
                                       **_h(PIERNAS, (0.9, 1.06, 0.9))},
                 piel=("claro", (1.0, 0.97, 0.95)), extras=["orejas_elfo"],
                 pelo={"m": "Hair_Long", "f": "Hair_Long"}),
    "enano": dict(color_pelo=(0.6, 0.25, 0.08), escala=0.74, huesos={**_h(PIERNAS, (1.25, 0.72, 1.25)), **_h(TORSO, (1.22, 0.95, 1.2)),
                                        **_h(BRAZOS, (1.2, 0.86, 1.2)), "Head": (1.12, 1.12, 1.12),
                                        "neck_01": (1.3, 0.6, 1.3)},
                  piel=("claro", (1.0, 0.88, 0.8)), extras=["barba_enano"],
                  pelo={"m": "Hair_Buzzed", "f": "Hair_Buns"}),
    "mediano": dict(color_pelo=(0.45, 0.3, 0.15), escala=0.55, huesos={"Head": (1.18, 1.18, 1.18), **_h(PIERNAS, (1.1, 0.95, 1.1)),
                                          "foot_l": (1.25, 1.25, 1.25), "foot_r": (1.25, 1.25, 1.25)},
                    piel=("claro", (1.0, 0.92, 0.85)), extras=["orejas_cortas"],
                    pelo={"m": "Hair_SimpleParted", "f": "Hair_Buns"}),
    "gnomo": dict(color_pelo=(0.95, 0.5, 0.7), escala=0.5, huesos={"Head": (1.35, 1.35, 1.35), **_h(TORSO, (1.05, 0.95, 1.05))},
                  piel=("claro", (1.0, 0.9, 0.86)), extras=["orejas_cortas", "nariz_gnomo"],
                  pelo={"m": "Hair_Buzzed", "f": "Hair_Buns"}),
    "orco": dict(color_pelo=(0.08, 0.07, 0.07), escala=1.06, huesos={**_h(TORSO, (1.15, 1.0, 1.12)), **_h(BRAZOS, (1.15, 1.0, 1.15)),
                                       "neck_01": (1.35, 0.8, 1.35)},
                 piel=("color", (0.36, 0.55, 0.24)), extras=["colmillos", "orejas_cortas"],
                 pelo={"m": "Hair_Buzzed", "f": "Hair_Long"}),
    "goliat": dict(escala=1.22, huesos={**_h(TORSO, (1.1, 1.0, 1.08)), **_h(BRAZOS, (1.08, 1.0, 1.08))},
                   piel=("color", (0.62, 0.64, 0.68)), extras=["marcas_goliat"], pelo=None),
    "draconido": dict(escala=1.08, huesos={**_h(TORSO, (1.1, 1.0, 1.1)), "Head": (0.75, 0.75, 0.75)},
                      piel=("color", (0.72, 0.26, 0.16)), extras=["cabeza_dragon", "cola_dragon"], pelo=None),
    "tiefling": dict(color_pelo=(0.25, 0.1, 0.3), escala=1.0, huesos={}, piel=("color", (0.72, 0.22, 0.24)),
                     extras=["cuernos_tiefling", "cola_tiefling"],
                     pelo={"m": "Hair_SimpleParted", "f": "Hair_Long"}),
    # ---------------------------------------------- mundo de facciones (extra)
    "trol": dict(color_pelo=(0.85, 0.25, 0.15), escala=1.12, huesos={**_h(TORSO, (0.92, 1.0, 0.92)), **_h(BRAZOS, (0.85, 1.12, 0.85)),
                                       **_h(PIERNAS, (0.85, 1.05, 0.85))},
                 piel=("color", (0.33, 0.55, 0.66)), extras=["orejas_trol", "colmillos_trol"],
                 pelo={"m": "Hair_Long", "f": "Hair_Long"}),
    "hombre_toro": dict(escala=1.3, huesos={**_h(TORSO, (1.25, 1.0, 1.25)), **_h(BRAZOS, (1.25, 1.0, 1.25)),
                                             **_h(PIERNAS, (1.15, 0.95, 1.15)), "neck_01": (1.6, 0.6, 1.6)},
                        piel=("oscuro", (0.85, 0.65, 0.5)), extras=["cabeza_toro"], pelo=None),
    "no_muerto": dict(color_pelo=(0.55, 0.55, 0.5), escala=0.98, huesos={**_h(TORSO, (0.82, 1.0, 0.82)), **_h(BRAZOS, (0.78, 1.0, 0.78)),
                                            **_h(PIERNAS, (0.8, 1.0, 0.8))},
                      piel=("color", (0.6, 0.64, 0.56)), extras=["ojos_brillantes"],
                      pelo={"m": "Hair_Long", "f": "Hair_Long"}),
    "goblin": dict(escala=0.55, huesos={"Head": (1.4, 1.3, 1.4), **_h(BRAZOS, (0.9, 1.08, 0.9))},
                   piel=("color", (0.45, 0.68, 0.24)), extras=["orejas_goblin", "nariz_goblin"], pelo=None),
    # ------------------------------------------- razas adicionales del manual wow5e
    "elfo_noche": dict(color_pelo=(0.35, 0.55, 0.75), escala=1.12,
                       huesos={**_h(TORSO, (0.95, 1.0, 0.95)), **_h(PIERNAS, (0.92, 1.08, 0.92))},
                       piel=("color", (0.62, 0.52, 0.86)), extras=["orejas_trol"],
                       pelo={"m": "Hair_Long", "f": "Hair_Long"}),
    "elfo_sangre": dict(color_pelo=(0.95, 0.8, 0.45), escala=1.0,
                        huesos={**_h(TORSO, (0.9, 1.0, 0.9)), **_h(BRAZOS, (0.88, 1.0, 0.88))},
                        piel=("color", (0.96, 0.8, 0.68)), extras=["orejas_trol"],
                        pelo={"m": "Hair_SimpleParted", "f": "Hair_Long"}),
    "draenei": dict(color_pelo=(0.15, 0.15, 0.3), escala=1.15,
                    huesos={**_h(TORSO, (1.05, 1.0, 1.05))},
                    piel=("color", (0.45, 0.56, 0.92)), extras=["cuernos_tiefling", "cola_tiefling"],
                    pelo={"m": "Hair_Long", "f": "Hair_Long"}),
    "pandaren": dict(escala=1.05, huesos={**_h(TORSO, (1.3, 1.0, 1.3)), "pelvis": (1.25, 1.0, 1.25),
                                          **_h(PIERNAS, (1.15, 0.9, 1.15)), "Head": (1.2, 1.2, 1.2)},
                     piel=("color", (0.92, 0.89, 0.82)), extras=["cabeza_oso"], pelo=None),
    "huargen": dict(escala=1.2, huesos={**_h(TORSO, (1.15, 1.0, 1.15)), **_h(BRAZOS, (1.1, 1.1, 1.1))},
                    piel=("color", (0.42, 0.31, 0.21)), extras=["cabeza_lobo", "cola_lobo"], pelo=None),
}
