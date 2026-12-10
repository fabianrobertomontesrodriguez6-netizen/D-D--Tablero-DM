// Estado global de la aplicación y pantallas.
#pragma once
#include <string>

#include "campana.hpp"
#include "escena.hpp"

enum PantallaId { P_INICIO, P_VISOR, P_CAMPANA, P_FICHA, P_TABLERO };

struct App {
    std::string dirBase;        // carpeta del ejecutable (recursos)
    std::string dirDatos;       // carpeta de datos del usuario
    std::string dirCampanas;    // <base>/campanas
    std::string dirModelos;     // <base>/assets/modelos
    std::string dirBiblioteca;  // <base>/personajes (personajes sin campaña)
    PantallaId pantalla = P_INICIO;
    bool salir = false;

    Campana campana;
    bool hayCampana = false;
    Campana biblioteca;         // personajes creados desde el visor
    Campana* campanaFicha = nullptr;  // campaña a la que pertenece el personaje de la ficha
    std::string pjEditando;     // id del personaje abierto en la ficha
    PantallaId volverDeFicha = P_CAMPANA;

    Escena escena;
    std::string escenario;      // nombre del escenario abierto

    // última campaña/escenario usados (config.txt)
    std::string ultimaCampana;
    std::string ultimoEscenario;

    void AbrirCampana(const std::string& carpeta);
    void GuardarCampana();
    void AbrirEscenario(const std::string& nombre);
    void GuardarEscenario();
    void CargarBiblioteca();
    void GuardarBiblioteca();
    void GuardarConfig();
    void CargarConfig();
};

void PantallaInicio(App& app);   // intro + menú principal
void PantallaVisor(App& app);    // visor de personajes
void PantallaCampana(App& app);
void PantallaFicha(App& app);
void PantallaTablero(App& app);
void TableroAlEntrar(App& app);  // reinicia cámara/selección al abrir un escenario

// utilidades para el modo de captura automática (pruebas)
void InicioIrAMenu();
void InicioCrear();
void TableroEnfocarPJ(App& app);
void FichaPreRender(App& app);
void InicioPreRender(App& app);
void CampanaIrATab(int tab);
void TableroPrueba(App& app);
