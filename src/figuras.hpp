// Figuras animadas de personaje (assets/personajes/<raza>_<m|f>/): cuerpo con esqueleto + piezas de equipo.
// Cada pieza del tablero que use una figura tiene un estado (animación, posición visual) por su uid.
#pragma once
#include <string>
#include <vector>

#include "raylib.h"

struct Personaje;

namespace figuras {

enum Anim { REPOSO, CAMINAR, ATACAR, RECIBIR, MUERTE, HABLAR, INTERACTUAR, N_ANIM };

struct Equipo {
    std::vector<std::string> piezas;   // nombres de los .glb (ropa_torso, espada, casco...)
    Color tela = {180, 40, 40, 255};   // tinte de las prendas de tela (ropa, capa, capucha, sombrero)
};

void Iniciar(const std::string& carpetaPersonajes);
void Terminar();

// "orco" + 'm' -> "orco_m" si existe. Devuelve "" si no hay figura para esa raza.
std::string Cuerpo(const std::string& raza, char sexo);
// Figura a partir del id de modelo de la raza o de su nombre (Humano, Elfo de sangre, Hombre-toro...)
std::string CuerpoDeRaza(const std::string& modeloRaza, const std::string& nombreRaza, char sexo);
Equipo EquipoDe(const Personaje& pj);
float Altura(const std::string& cuerpo);   // altura en unidades de casilla a escala 1

// ---------------------------------------------------------- estado por pieza
void Registrar(int uid, const std::string& cuerpo, const Equipo& eq);
bool Registrada(int uid);
float AlturaUid(int uid);
void Reproducir(int uid, Anim a);
void FijarCaido(int uid, bool caido);   // a 0 PG: tumbado (última pose de la animación de muerte)
// Avanza la posición visual hacia 'destino' caminando; devuelve la posición/giro que hay que dibujar.
void Seguir(int uid, Vector3 destino, float giroDestino, float dt, Vector3& pos, float& giro);
void Dibujar(int uid, Vector3 pos, float giroGrados, float escala, Color tinte);
void Olvidar();   // al cambiar de escenario

// Vista suelta (ficha del personaje): dibuja sin estado de tablero.
void DibujarSuelta(const std::string& cuerpo, const Equipo& eq, Anim a, float t, Vector3 pos, float giro,
                   float escala);

}  // namespace figuras
