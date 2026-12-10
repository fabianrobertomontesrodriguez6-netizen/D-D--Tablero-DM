// Interfaz inmediata mínima sobre raylib (botones, campos, selectores, listas).
#pragma once
#include <string>
#include <vector>

#include "raylib.h"

namespace ui {

// Paleta (tema "pergamino oscuro")
inline const Color FONDO{22, 24, 30, 255};
inline const Color PANEL{30, 32, 40, 238};
inline const Color PANEL2{40, 43, 54, 255};
inline const Color HOVER{58, 62, 78, 255};
inline const Color BORDE{70, 74, 90, 255};
inline const Color TEXTO{232, 226, 210, 255};
inline const Color TENUE{150, 148, 140, 255};
inline const Color ORO{217, 168, 48, 255};
inline const Color ROJO{200, 70, 60, 255};
inline const Color VERDE{90, 170, 90, 255};
inline const Color AZUL{80, 130, 210, 255};

void Iniciar(const std::string& rutaFuente, const std::string& rutaFuenteNegrita);
void Terminar();
void ComenzarFrame();  // llamar al inicio de cada frame
bool RatonEnUI();      // el ratón estaba sobre algún panel en el frame anterior
bool EscribiendoTexto();
void RegistrarZona(Rectangle r);  // marca un área como UI (bloquea el tablero)

Font& Fuente(bool negrita = false);
void Texto(const std::string& s, float x, float y, float tam = 18, Color c = TEXTO, bool negrita = false);
void TextoCentrado(const std::string& s, Rectangle r, float tam = 18, Color c = TEXTO, bool negrita = false);
float AnchoTexto(const std::string& s, float tam = 18, bool negrita = false);
// Texto con salto de línea automático; devuelve la altura usada
float TextoAjustado(const std::string& s, Rectangle r, float tam = 16, Color c = TEXTO);

void Panel(Rectangle r, Color c = PANEL);
bool Boton(Rectangle r, const std::string& t, bool activo = false, Color acento = ORO, bool habilitado = true);
bool BotonPeligro(Rectangle r, const std::string& t);
bool Casilla(Rectangle r, const std::string& t, bool& v);   // checkbox
bool CampoTexto(Rectangle r, std::string& s, int maxBytes = 64, bool multilinea = false);
bool Numero(Rectangle r, int& v, int min, int max, int paso = 1);   // [-] v [+]
bool NumeroF(Rectangle r, float& v, float min, float max, float paso);
bool Selector(Rectangle r, const std::vector<std::string>& opciones, int& idx);  // < opción >
void Separador(float x, float y, float w);

// Lista con desplazamiento: dibuja dentro de r con scroll de rueda.
struct Scroll {
    float desplazamiento = 0;
    float contenido = 0;
};
void ComenzarScroll(Rectangle r, Scroll& s);  // activa recorte y desplaza
float ScrollY(const Scroll& s);               // offset a restar a las coordenadas y
void TerminarScroll(Rectangle r, Scroll& s, float alturaContenido);

// Mensajes emergentes
void Aviso(const std::string& msg, Color c = ORO);
void DibujarAvisos();

}  // namespace ui
