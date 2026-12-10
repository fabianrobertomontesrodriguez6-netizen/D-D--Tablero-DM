#include "aventuras.hpp"

#include <cmath>
#include <filesystem>
#include <functional>

#include "campana.hpp"
#include "escena.hpp"
#include "idioma.hpp"

namespace fs = std::filesystem;

struct Pregen {
    const char* nombre;
    const char* raza;
    const char* clase;
    int armadura;      // índice en ARMADURAS
    bool escudo;
    char sexo = 'm';
};

struct DefEscenario {
    const char* nombreEs;
    const char* nombreEn;
    std::function<void(Escena&)> construir;
    const char* notasEs;
    const char* notasEn;
    int pjX, pjZ;       // dónde aparecen los pregenerados (en fila)
};

struct DefAventura {
    const char* nombreEs;
    const char* nombreEn;
    PresetCampana preset;
    int nivel;
    const char* sesionesEs;
    const char* sesionesEn;
    const char* resumenEs;
    const char* resumenEn;
    std::vector<Pregen> pregen;
    std::vector<DefEscenario> escenarios;
};

// ------------------------------------------------------------ ayudas de mapa
static void Bosque(Escena& e, int n, unsigned semilla, int margen = 0) {
    unsigned s = semilla;
    auto R = [&](int m) { s = s * 1103515245u + 12345u; return (int)((s >> 16) % (unsigned)m); };
    for (int i = 0; i < n; i++) {
        int x = R(e.ancho), z = R(e.alto);
        bool borde = x < margen || z < margen || x >= e.ancho - margen || z >= e.alto - margen;
        if (margen && !borde) continue;
        if (e.At(x, z).terreno == HIERBA || e.At(x, z).terreno == NIEVE) e.Poner(R(3) ? "pino" : "arbol", x, z, R(4));
    }
}

static void Camino(Escena& e, int z0, float amplitud, float frecuencia, uint8_t terreno = TIERRA) {
    for (int x = 0; x < e.ancho; x++) {
        int z = z0 + (int)std::lround(amplitud * std::sin(x * frecuencia));
        e.Rellenar(x, z - 1, x, z, terreno);
    }
}

static void Habitacion(Escena& e, int x0, int z0, int x1, int z1, int puertaX = -1, int puertaZ = -1) {
    e.Rellenar(x0, z0, x1, z1, PIEDRA);
    for (int x = x0; x <= x1; x++)
        for (int z : {z0, z1})
            if (!(x == puertaX && z == puertaZ)) e.Poner("muro", x, z, 0);
    for (int z = z0 + 1; z < z1; z++)
        for (int x : {x0, x1})
            if (!(x == puertaX && z == puertaZ)) e.Poner("muro", x, z, 1);
    if (puertaX >= 0) e.Poner("puerta", puertaX, puertaZ, (puertaX == x0 || puertaX == x1) ? 1 : 0);
}

// ---------------------------------------------------------------- aventuras
static const std::vector<DefAventura>& Defs() {
    static const std::vector<DefAventura> A = {
        // =================================================================== 1
        {"Frontera en llamas", "Border in Flames", PRESET_WOW, 1, "Nivel 1 · 1-2 sesiones", "Level 1 · 1-2 sessions",
         "Una partida de saqueadores orcos y trols cae sobre una granja de la frontera. Los aventureros, de paso "
         "por la zona, deben defender a los granjeros y después seguir el rastro hasta el campamento enemigo para "
         "rescatar a la hija del granjero. Ideal como primera sesión: combate sencillo, un poco de exploración y "
         "una decisión moral al final (el jefe saqueador ofrece rendirse a cambio de información).",
         "A war band of orc and troll raiders falls upon a border farm. The adventurers, passing through, must "
         "defend the farmers and then follow the trail to the enemy camp to rescue the farmer's daughter. Ideal "
         "as a first session: simple combat, a bit of exploration and a moral choice at the end (the raider chief "
         "offers to surrender in exchange for information).",
         {{"Aldric Vela", "Humano", "Guerrero", 10, true},
          {"Tilda Martillobrón", "Enano Barbabronce", "Sacerdote", 5, true, 'f'},
          {"Sylvara Brisanoche", "Elfo de la noche", "Cazador", 2, false, 'f'},
          {"Fizzel Chispalarga", "Gnomo", "Mago", 0, false}},
         {{"1. La granja asediada", "1. The Besieged Farm",
           [](Escena& e) {
               e.Redimensionar(26, 20);
               Camino(e, 10, 1.5f, 0.3f);
               e.Rellenar(9, 3, 16, 7, MADERA);   // granero
               Habitacion(e, 9, 3, 16, 7, 12, 7);
               e.Rellenar(3, 13, 8, 17, TIERRA);  // huerto
               e.Rellenar(20, 0, 22, 19, AGUA);   // arroyo
               e.Rellenar(20, 9, 22, 10, MADERA); // puente
               Bosque(e, 120, 7, 3);
               e.Poner("barril", 17, 4);
               e.Poner("barril", 17, 5);
               e.Poner("hoguera", 13, 12);       // almiar ardiendo
               e.Poner("cofre", 10, 4, 0, L("Ahorros del granjero", "Farmer's savings"));
               e.Poner("guerrero", 11, 5, 0, L("Granjero Bram", "Farmer Bram"), BANDO_C);
               e.Poner("orco", 18, 11, 3, L("Saqueador orco", "Orc raider"));
               e.Poner("orco", 19, 8, 3, L("Saqueador orco", "Orc raider"));
               e.Poner("orco", 15, 14, 3, L("Saqueador orco", "Orc raider"));
               e.Poner("goblin", 14, 8, 2, L("Goblin incendiario", "Goblin firebug"));
               e.Poner("lobo", 23, 12, 3, L("Lobo de guerra", "War wolf"), BANDO_B, true);
               e.Poner("lobo", 24, 9, 3, L("Lobo de guerra", "War wolf"), BANDO_B, true);
           },
           "LECTURA: El humo se ve desde el camino. Gritos, un granero en llamas y figuras con hachas.\n"
           "OBJETIVO: proteger al granjero Bram (dentro del granero) durante 4 rondas o derrotar a los saqueadores.\n"
           "ENEMIGOS: 3 saqueadores orcos, 1 goblin incendiario. En la ronda 3 llegan 2 lobos de guerra por el puente "
           "(están ocultos: muéstralos cuando crucen).\n"
           "TRUCOS: el goblin intenta prender el granero (CD 12 Destreza/Agilidad para apagarlo, 1 acción). "
           "El arroyo es terreno difícil.\n"
           "TRAS EL COMBATE: Bram cuenta que se han llevado a su hija Elsa al este. Un orco herido puede ser "
           "interrogado (Intimidación CD 13) y revela el camino al campamento.\n"
           "RECOMPENSA: 25 po de los ahorros de Bram, una poción de curación.",
           "READ ALOUD: Smoke rises over the road. Screams, a burning barn and figures wielding axes.\n"
           "GOAL: protect farmer Bram (inside the barn) for 4 rounds or defeat the raiders.\n"
           "ENEMIES: 3 orc raiders, 1 goblin firebug. On round 3, 2 war wolves arrive over the bridge "
           "(hidden: reveal them when they cross).\n"
           "TRICKS: the goblin tries to set the barn ablaze (DC 12 Dexterity/Agility to put it out, 1 action). "
           "The stream is difficult terrain.\n"
           "AFTER THE FIGHT: Bram says they took his daughter Elsa east. A wounded orc can be interrogated "
           "(Intimidation DC 13) and reveals the way to the camp.\n"
           "REWARD: 25 gp from Bram's savings, a potion of healing.",
           2, 9},
          {"2. El campamento saqueador", "2. The Raider Camp",
           [](Escena& e) {
               e.Redimensionar(24, 20);
               e.Rellenar(0, 0, 23, 19, TIERRA);
               for (int z = 0; z < 20; z++)
                   for (int x = 0; x < 24; x++)
                       if (std::hypot(x - 14.0, z - 9.0) > 8.5) e.At(x, z) = Celda{HIERBA, (int8_t)std::min(3.0, (std::hypot(x - 14.0, z - 9.0) - 8.5))};
               Bosque(e, 160, 21, 2);
               e.Poner("hoguera", 14, 9);
               for (int i = 0; i < 6; i++) {
                   double a = i * 6.2831 / 6;
                   e.Poner("antorcha", 14 + (int)std::lround(5 * std::cos(a)), 9 + (int)std::lround(5 * std::sin(a)));
               }
               e.Poner("barril", 18, 5);
               e.Poner("barril", 19, 5);
               e.Poner("cofre", 19, 13, 2, L("Botín saqueado", "Looted goods"));
               e.Poner("columna", 9, 9, 0, L("Poste (Elsa atada)", "Post (Elsa tied up)"));
               e.Poner("guerrero", 10, 9, 0, L("Elsa", "Elsa"), BANDO_C).pv = 4;
               e.Poner("orco", 16, 8, 2, L("Grokk, jefe saqueador", "Grokk, raider chief")).pvMax = 32;
               e.Poner("orco", 12, 6, 1, L("Saqueador orco", "Orc raider"));
               e.Poner("orco", 16, 12, 1, L("Saqueador orco", "Orc raider"));
               e.Poner("trol", 18, 9, 2, L("Trol cazador", "Troll hunter"), BANDO_B, true);
               e.Poner("goblin", 11, 12, 0, L("Goblin vigía", "Goblin lookout"));
               for (auto& p : e.piezas)
                   if (p.pvMax == 32) p.pv = 32;
           },
           "LECTURA: Una hoguera en un claro hundido, cantos guturales y una joven atada a un poste.\n"
           "SIGILO: si el grupo se acerca en silencio (Sigilo en grupo CD 12) gana una ronda de sorpresa. "
           "El goblin vigía da la alarma si les ve.\n"
           "ENEMIGOS: Grokk (orco, 32 PG, ataca dos veces con el hacha), 2 saqueadores, 1 goblin. "
           "El trol cazador está oculto en la tienda: aparece si suena la alarma o en la ronda 2. "
           "Para un grupo pequeño, quita el trol.\n"
           "GIRO: con Grokk por debajo de la mitad de PG, ofrece rendirse y contar quién pagó la incursión "
           "(un noble humano quiere vaciar la frontera). ¿Lo dejan marchar?\n"
           "RECOMPENSA: el botín (60 po, una capa élfica) y la gratitud de Bram: el grupo sube a nivel 2.",
           "READ ALOUD: A bonfire in a sunken clearing, guttural chants and a young woman tied to a post.\n"
           "STEALTH: if the party sneaks in (group Stealth DC 12) they get a surprise round. "
           "The goblin lookout raises the alarm if it spots them.\n"
           "ENEMIES: Grokk (orc, 32 HP, attacks twice with his axe), 2 raiders, 1 goblin. "
           "The troll hunter hides in the tent: it appears if the alarm sounds or on round 2. "
           "For a small party, remove the troll.\n"
           "TWIST: once Grokk is below half HP he offers to surrender and reveal who paid for the raid "
           "(a human noble wants the border emptied). Do they let him go?\n"
           "REWARD: the loot (60 gp, an elven cloak) and Bram's gratitude: the party reaches level 2.",
           2, 17}}},
        // =================================================================== 2
        {"El paso helado", "The Frozen Pass", PRESET_WOW, 3, "Nivel 3 · 1 sesión", "Level 3 · 1 session",
         "Una caravana de la Horda ha desaparecido en un paso de montaña nevado. Los aventureros descubren que "
         "una tribu de trols de hielo ha cortado el puente y usa lobos para cazar a los viajeros. Combate en "
         "terreno difícil (nieve y hielo), un puente que puede derrumbarse y un chamán en lo alto de un risco.",
         "A Horde caravan has vanished in a snowy mountain pass. The adventurers discover that an ice troll tribe "
         "has cut the bridge and uses wolves to hunt travellers. Combat on difficult terrain (snow and ice), a "
         "bridge that may collapse and a shaman atop a cliff.",
         {{"Durak Puñohierro", "Orco", "Guerrero", 10, true},
          {"Hanu Cuernoalto", "Tauren", "Chamán", 4, true},
          {"Zalji Colmilloveloz", "Trol Lanza Negra", "Cazador", 3, false},
          {"Velaris Solbrillo", "Elfo de sangre", "Brujo", 1, false, 'f'}},
         {{"El puente del paso", "The Pass Bridge",
           [](Escena& e) {
               e.Redimensionar(28, 20);
               e.Rellenar(0, 0, 27, 19, NIEVE);
               e.Rellenar(12, 0, 15, 19, AGUA);       // río helado (abismo con agua)
               e.Rellenar(12, 9, 15, 10, MADERA);     // puente
               for (int z = 0; z < 20; z++)
                   for (int x = 0; x < 28; x++) {
                       if (x <= 3 || z <= 1 || z >= 18) e.At(x, z).altura = 3;
                       if (x >= 22 && z <= 7) {
                           e.At(x, z).altura = (int8_t)(4 + (x - 22) / 2);
                           e.At(x, z).terreno = PIEDRA;
                       }
                   }
               Camino(e, 10, 0.0f, 0.0f, PIEDRA);
               e.Rellenar(12, 9, 15, 10, MADERA);
               Bosque(e, 90, 5, 2);
               e.Poner("roca", 8, 6);
               e.Poner("roca", 18, 13);
               e.Poner("roca", 9, 14);
               e.Poner("barril", 6, 11, 0, L("Carro volcado", "Overturned cart"));
               e.Poner("cofre", 5, 12, 0, L("Mercancía de la caravana", "Caravan goods"));
               e.Poner("trol", 24, 4, 3, L("Chamán de hielo", "Ice shaman")).pvMax = 45;
               e.Poner("trol", 18, 9, 3, L("Trol de hielo", "Ice troll"));
               e.Poner("trol", 19, 12, 3, L("Trol de hielo", "Ice troll"));
               e.Poner("lobo", 17, 6, 3, L("Lobo invernal", "Winter wolf"));
               e.Poner("lobo", 17, 14, 3, L("Lobo invernal", "Winter wolf"));
               e.Poner("lobo", 9, 3, 1, L("Lobo invernal", "Winter wolf"), BANDO_B, true);
               for (auto& p : e.piezas)
                   if (p.pvMax == 45) p.pv = 45;
           },
           "LECTURA: Un carro volcado, rastros de sangre en la nieve y un puente de madera que cruje sobre un río helado.\n"
           "TERRENO: la nieve es terreno difícil. El puente aguanta a 3 criaturas medianas: con más, o si recibe 15 de "
           "daño de fuego, se rompe (salvación de Destreza/Agilidad CD 13 o caída al río: 2d6 de frío y arrastrado 3 casillas).\n"
           "ENEMIGOS: 2 trols de hielo (regeneran 5 PG por turno salvo daño de fuego o ácido), 2 lobos, 1 lobo oculto "
           "que flanquea por detrás en la ronda 2. El chamán (45 PG) lanza Rayo de escarcha desde el risco "
           "(cobertura media, trepar es CD 14 Atletismo).\n"
           "SUPERVIVIENTES: un comerciante goblin escondido bajo el carro (Percepción CD 12) cuenta que la tribu "
           "tiene más prisioneros en una cueva río arriba: gancho para la siguiente sesión.\n"
           "RECOMPENSA: 150 po en mercancía, un amuleto de resistencia al frío.",
           "READ ALOUD: An overturned cart, blood trails in the snow and a wooden bridge creaking over a frozen river.\n"
           "TERRAIN: snow is difficult terrain. The bridge holds 3 medium creatures: with more, or if it takes 15 fire "
           "damage, it breaks (DC 13 Dexterity/Agility save or fall into the river: 2d6 cold and swept 3 squares).\n"
           "ENEMIES: 2 ice trolls (regenerate 5 HP per turn unless hit by fire or acid), 2 wolves, 1 hidden wolf "
           "flanking from behind on round 2. The shaman (45 HP) casts Frost Bolt from the cliff "
           "(half cover, climbing is DC 14 Athletics).\n"
           "SURVIVORS: a goblin merchant hiding under the cart (Perception DC 12) says the tribe holds more "
           "prisoners in a cave upriver: hook for the next session.\n"
           "REWARD: 150 gp in goods, an amulet of cold resistance.",
           2, 8}}},
        // =================================================================== 3
        {"La cripta olvidada", "The Forgotten Crypt", PRESET_CLASICA, 1, "Nivel 1 · 1 sesión", "Level 1 · 1 session",
         "En el pueblo de Valleumbrío los muertos se levantan cada noche del cementerio. El sacerdote pide ayuda: "
         "algo ha profanado la cripta del antiguo barón. Dos escenarios: el cementerio (oleadas de zombis) y la "
         "cripta, con trampas sencillas y un esqueleto guardián que protege el sarcófago y la reliquia robada.",
         "In the village of Shadowvale the dead rise from the graveyard every night. The priest asks for help: "
         "something has desecrated the old baron's crypt. Two scenarios: the graveyard (zombie waves) and the "
         "crypt, with simple traps and a skeleton guardian protecting the sarcophagus and the stolen relic.",
         {{"Roland", "Humano", "Guerrero", 10, true},
          {"Ilyana", "Elfo", "Mago", 0, false, 'f'},
          {"Thrain", "Enano", "Clérigo", 5, true},
          {"Pip Matorral", "Mediano", "Pícaro", 2, false}},
         {{"1. El cementerio", "1. The Graveyard",
           [](Escena& e) {
               e.Redimensionar(22, 18);
               Camino(e, 9, 0.0f, 0.0f, TIERRA);
               for (int x = 4; x < 18; x += 3)
                   for (int z : {4, 6, 12, 14}) e.Poner("roca", x, z, 0, L("Lápida", "Gravestone"));
               Habitacion(e, 17, 6, 21, 11, 17, 9);
               e.Rellenar(18, 7, 20, 10, PIEDRA);
               Bosque(e, 60, 3, 2);
               e.Poner("antorcha", 2, 8);
               e.Poner("antorcha", 2, 11);
               e.Poner("zombi", 7, 5, 0, L("Zombi", "Zombie"));
               e.Poner("zombi", 10, 13, 0, L("Zombi", "Zombie"));
               e.Poner("zombi", 13, 5, 0, L("Zombi", "Zombie"));
               e.Poner("zombi", 13, 12, 0, L("Zombi", "Zombie"), BANDO_B, true);
               e.Poner("zombi", 16, 14, 0, L("Zombi", "Zombie"), BANDO_B, true);
           },
           "LECTURA: Niebla baja, lápidas torcidas y el olor dulzón de la tierra removida.\n"
           "ENEMIGOS: 3 zombis visibles; 2 más (ocultos) salen de sus tumbas en la ronda 2.\n"
           "REGLA ESPECIAL: Fortaleza de no muerto: si un zombi baja a 0 PG, salvación de Constitución CD 5 + daño "
           "recibido; si la supera queda a 1 PG (no funciona con daño radiante ni críticos).\n"
           "PISTA: las huellas de botas (Supervivencia CD 10) van del panteón al pueblo: alguien entró "
           "en la cripta hace poco. La puerta del panteón está abierta.",
           "READ ALOUD: Low mist, crooked gravestones and the sweet smell of freshly dug earth.\n"
           "ENEMIES: 3 visible zombies; 2 more (hidden) crawl out of their graves on round 2.\n"
           "SPECIAL RULE: Undead Fortitude: if a zombie drops to 0 HP, it makes a Constitution save DC 5 + damage "
           "taken; on a success it drops to 1 HP instead (not against radiant damage or critical hits).\n"
           "CLUE: boot prints (Survival DC 10) lead from the mausoleum to the village: someone entered "
           "the crypt recently. The mausoleum door is open.",
           1, 8},
          {"2. La cripta del barón", "2. The Baron's Crypt",
           [](Escena& e) {
               e.Redimensionar(22, 16);
               e.Rellenar(0, 0, 21, 15, PIEDRA, 0);
               Habitacion(e, 0, 5, 7, 10, 7, 7);
               Habitacion(e, 7, 2, 20, 13, 7, 7);
               for (int x = 10; x < 19; x += 4) {
                   e.Poner("columna", x, 4);
                   e.Poner("columna", x, 11);
               }
               e.Rellenar(17, 6, 19, 9, PIEDRA, 1);   // estrado
               e.Poner("cofre", 18, 7, 3, L("Sarcófago del barón", "Baron's sarcophagus"));
               e.Poner("antorcha", 9, 3);
               e.Poner("antorcha", 9, 12);
               e.Poner("esqueleto", 17, 8, 3, L("Barón esqueleto", "Skeleton baron")).pvMax = 26;
               e.Poner("esqueleto", 12, 5, 3, L("Guardia esqueleto", "Skeleton guard"));
               e.Poner("esqueleto", 12, 10, 3, L("Guardia esqueleto", "Skeleton guard"));
               e.Poner("guerrero", 15, 8, 3, L("Morwen, la ladrona", "Morwen the thief"), NEUTRAL);
               for (auto& p : e.piezas)
                   if (p.pvMax == 26) p.pv = 26;
           },
           "LECTURA: Escalones húmedos llevan a una sala de columnas. Sobre el estrado, un sarcófago abierto.\n"
           "TRAMPA: losa de presión en el pasillo de entrada (Percepción CD 13 para verla): dardos 1d6 perforante, "
           "salvación de Destreza CD 12 para la mitad.\n"
           "LA CAUSA: Morwen, una ladrona, robó el anillo del barón y eso despertó a los muertos. Está atrapada "
           "en la sala. Si se le habla (Persuasión CD 12) devuelve el anillo y ayuda en el combate.\n"
           "ENEMIGOS: el barón esqueleto (26 PG, CA 15, vulnerable al daño contundente) y 2 guardias. "
           "Si el anillo vuelve al sarcófago, todos los no muertos caen inertes.\n"
           "RECOMPENSA: 80 po del pueblo y la espada larga +1 del barón. El grupo sube a nivel 2.",
           "READ ALOUD: Damp steps lead to a pillared hall. On the dais, an open sarcophagus.\n"
           "TRAP: pressure plate in the entry corridor (Perception DC 13 to spot it): darts 1d6 piercing, "
           "Dexterity save DC 12 for half.\n"
           "THE CAUSE: Morwen, a thief, stole the baron's ring and that woke the dead. She is trapped "
           "in the hall. If spoken to (Persuasion DC 12) she returns the ring and helps in the fight.\n"
           "ENEMIES: the skeleton baron (26 HP, AC 15, vulnerable to bludgeoning) and 2 guards. "
           "If the ring returns to the sarcophagus, all undead collapse.\n"
           "REWARD: 80 gp from the village and the baron's +1 longsword. The party reaches level 2.",
           2, 6}}},
        // =================================================================== 4
        {"Emboscada en el camino real", "Ambush on the King's Road", PRESET_CLASICA, 1, "Nivel 1 · 2 horas",
         "Level 1 · 2 hours",
         "Partida corta para aprender las reglas. El grupo escolta un carro de suministros por el bosque cuando "
         "una banda de goblins lo embosca desde los árboles. Un solo combate con cobertura, un lobo y un jefe "
         "goblin cobarde que huye si pierde a la mitad de su banda.",
         "Short game to learn the rules. The party escorts a supply cart through the forest when a goblin band "
         "ambushes it from the trees. A single fight with cover, a wolf and a cowardly goblin boss who flees if "
         "half his band falls.",
         {{"Bera", "Goliat", "Bárbaro", 0, false, 'f'},
          {"Kael", "Dracónido", "Paladín", 10, true},
          {"Nim", "Gnomo", "Bardo", 2, false},
          {"Seraphine", "Tiefling", "Brujo", 2, false, 'f'}},
         {{"El camino del bosque", "The Forest Road",
           [](Escena& e) {
               e.Redimensionar(24, 18);
               Camino(e, 9, 2.0f, 0.25f);
               Bosque(e, 260, 11);
               e.Poner("barril", 11, 9, 0, L("Carro de suministros", "Supply cart"));
               e.Poner("barril", 12, 9, 0, L("Carro de suministros", "Supply cart"));
               e.Poner("roca", 15, 6);
               e.Poner("roca", 8, 13);
               e.Poner("goblin", 14, 5, 0, L("Goblin arquero", "Goblin archer"));
               e.Poner("goblin", 16, 13, 2, L("Goblin arquero", "Goblin archer"));
               e.Poner("goblin", 9, 5, 0, L("Goblin", "Goblin"));
               e.Poner("goblin", 18, 8, 3, L("Goblin", "Goblin"));
               e.Poner("goblin", 19, 11, 3, L("Jefe Narizrota", "Boss Brokennose")).pvMax = 21;
               e.Poner("lobo", 20, 9, 3, L("Lobo", "Wolf"));
               for (auto& p : e.piezas)
                   if (p.pvMax == 21) p.pv = 21;
           },
           "LECTURA: El camino se estrecha entre árboles altos. De pronto, un caballo relincha y una flecha se clava en el carro.\n"
           "SORPRESA: tirad Percepción (CD 13). Quien falle está sorprendido en la primera ronda.\n"
           "ENEMIGOS: 4 goblins (2 disparan desde los árboles con cobertura media, +2 CA), un lobo y el jefe "
           "Narizrota (21 PG). Los goblins pueden Retirarse o Esconderse como acción adicional.\n"
           "MORAL: cuando caen 3 goblins, Narizrota huye. Si lo capturan, confiesa dónde está su guarida "
           "(gancho para continuar).\n"
           "CONSEJO PARA EL DM: es un buen momento para explicar ventaja, cobertura y ataques de oportunidad. "
           "Usa el glosario si surge una duda.",
           "READ ALOUD: The road narrows between tall trees. Suddenly a horse neighs and an arrow strikes the cart.\n"
           "SURPRISE: roll Perception (DC 13). Anyone who fails is surprised in the first round.\n"
           "ENEMIES: 4 goblins (2 shoot from the trees with half cover, +2 AC), a wolf and Boss "
           "Brokennose (21 HP). Goblins can Disengage or Hide as a bonus action.\n"
           "MORALE: when 3 goblins fall, Brokennose flees. If captured, he reveals where his lair is "
           "(hook to continue).\n"
           "DM TIP: a good moment to explain advantage, cover and opportunity attacks. "
           "Use the glossary if a question comes up.",
           3, 8}}},
        // =================================================================== 5
        {"El despertar de la bestia", "The Beast Awakens", PRESET_CLASICA, 10, "Nivel 10 · 1-2 sesiones",
         "Level 10 · 1-2 sessions",
         "Un dragón rojo adulto ha despertado bajo la montaña y sus sectarios preparan un ritual para "
         "liberarlo sobre el valle. Primero hay que atravesar la antesala volcánica, con ríos de lava y "
         "sectarios, y después enfrentarse a la bestia en su guarida. Combate épico para grupos veteranos.",
         "An adult red dragon has awoken beneath the mountain and its cultists prepare a ritual to unleash it "
         "upon the valley. First the volcanic antechamber, with lava rivers and cultists, then the beast in its "
         "lair. An epic fight for veteran parties.",
         {{"Lady Corvina", "Humano", "Paladín", 12, true, 'f'},
          {"Aerendil", "Elfo", "Mago", 0, false},
          {"Gorrim", "Enano", "Clérigo", 12, true},
          {"Sombra", "Tiefling", "Pícaro", 3, false}},
         {{"1. La antesala volcánica", "1. The Volcanic Antechamber",
           [](Escena& e) {
               e.Redimensionar(26, 18);
               e.Rellenar(0, 0, 25, 17, PIEDRA, 1);
               for (int x = 0; x < 26; x++) {
                   int z = 8 + (int)std::lround(2.5 * std::sin(x * 0.4));
                   e.Rellenar(x, z - 1, x, z + 1, LAVA, 0);
               }
               e.Rellenar(12, 4, 13, 13, PIEDRA, 1);   // pasarela de roca
               for (int x = 0; x < 26; x++) {
                   e.At(x, 0).altura = 5;
                   e.At(x, 17).altura = 5;
               }
               e.Poner("columna", 6, 3);
               e.Poner("columna", 19, 3);
               e.Poner("columna", 6, 14);
               e.Poner("columna", 19, 14);
               e.Poner("antorcha", 12, 3);
               e.Poner("antorcha", 13, 14);
               e.Poner("mago", 18, 4, 3, L("Sectario de las llamas", "Flame cultist"));
               e.Poner("mago", 20, 12, 3, L("Sectario de las llamas", "Flame cultist"));
               e.Poner("mago", 22, 8, 3, L("Sumo sacerdote Vharn", "High priest Vharn")).pvMax = 60;
               e.Poner("minotauro", 15, 6, 3, L("Guardián de magma", "Magma guardian"));
               e.Poner("minotauro", 15, 11, 3, L("Guardián de magma", "Magma guardian"));
               for (auto& p : e.piezas)
                   if (p.pvMax == 60) p.pv = 60;
           },
           "LECTURA: El calor dobla el aire. Un río de lava divide la sala y solo una pasarela de roca la cruza.\n"
           "LAVA: entrar en la lava inflige 10d10 de fuego (una criatura que empieza su turno dentro, también). "
           "Empujar a alguien es una opción táctica.\n"
           "ENEMIGOS: 2 sectarios (lanzan Bola de fuego una vez), 2 guardianes de magma (bestias brutales) y el "
           "sumo sacerdote Vharn (60 PG), que intenta terminar el ritual: si sobrevive 5 rondas, el dragón "
           "llega furioso al siguiente escenario con todos sus PG y ventaja en iniciativa.\n"
           "RECOMPENSA: el bastón de Vharn y una llave de obsidiana que abre la guarida.",
           "READ ALOUD: Heat warps the air. A river of lava splits the hall and only a rock walkway crosses it.\n"
           "LAVA: entering the lava deals 10d10 fire (as does starting a turn in it). "
           "Shoving someone in is a tactical option.\n"
           "ENEMIES: 2 cultists (each casts Fireball once), 2 magma guardians (brutish beasts) and High priest "
           "Vharn (60 HP), who tries to finish the ritual: if he survives 5 rounds, the dragon arrives enraged "
           "in the next scenario at full HP with advantage on initiative.\n"
           "REWARD: Vharn's staff and an obsidian key that opens the lair.",
           2, 6},
          {"2. La guarida del dragón", "2. The Dragon's Lair",
           [](Escena& e) {
               e.Redimensionar(28, 22);
               e.Rellenar(0, 0, 27, 21, PIEDRA, 0);
               for (int z = 0; z < 22; z++)
                   for (int x = 0; x < 28; x++) {
                       double d = std::hypot(x - 16.0, z - 11.0);
                       if (d > 10) e.At(x, z).altura = (int8_t)std::min(6.0, (d - 10) * 1.5);
                       if (d > 6.5 && d < 7.5 && (x + z) % 3 == 0) e.At(x, z).terreno = LAVA;
                   }
               e.Rellenar(15, 9, 18, 12, ARENA, 1);   // montón de oro
               e.Poner("cofre", 16, 9, 0, L("Tesoro del dragón", "Dragon hoard"));
               e.Poner("cofre", 18, 12, 1, L("Tesoro del dragón", "Dragon hoard"));
               e.Poner("roca", 8, 5);
               e.Poner("roca", 9, 16);
               e.Poner("roca", 22, 4);
               e.Poner("columna", 10, 11);
               e.Poner("dragon", 15, 10, 3, L("Ignaroth, dragón rojo adulto", "Ignaroth, adult red dragon"));
           },
           "LECTURA: Una caverna inmensa iluminada por grietas de magma. Sobre una montaña de monedas, algo enorme abre un ojo.\n"
           "EL DRAGÓN (256 PG, CA 19): aliento de fuego en cono de 18 m (salvación de Destreza CD 21, 17d6, se recarga con "
           "5-6 en 1d6), presencia aterradora, ataques legendarios entre turnos (3 por ronda: garra, cola o batir alas). "
           "Usa el vuelo: las criaturas en tierra le alcanzan peor.\n"
           "ACCIONES DE GUARIDA (iniciativa 20): las grietas escupen magma en un radio de 1,5 m (salvación de Destreza CD 15, "
           "3d6 fuego) o una nube de humo crea oscuridad ligera.\n"
           "ALTERNATIVA: Ignaroth es orgulloso y codicioso; un grupo astuto puede negociar (Persuasión/Engaño CD 20) a "
           "cambio de un tesoro mayor que el suyo.\n"
           "RECOMPENSA: el tesoro (5000 po, objetos mágicos a elección del DM). Fin de la aventura.",
           "READ ALOUD: A vast cavern lit by cracks of magma. Atop a mountain of coins, something huge opens an eye.\n"
           "THE DRAGON (256 HP, AC 19): fire breath in a 60 ft cone (Dexterity save DC 21, 17d6, recharges on 5-6 "
           "on a d6), frightful presence, legendary actions between turns (3 per round: claw, tail or wing attack). "
           "It uses flight: grounded creatures struggle to reach it.\n"
           "LAIR ACTIONS (initiative 20): cracks spew magma in a 5 ft radius (Dexterity save DC 15, 3d6 fire) "
           "or a smoke cloud creates lightly obscured area.\n"
           "ALTERNATIVE: Ignaroth is proud and greedy; a cunning party can bargain (Persuasion/Deception DC 20) "
           "offering a treasure greater than its own.\n"
           "REWARD: the hoard (5000 gp, magic items of the DM's choice). End of the adventure.",
           3, 18}}},
    };
    return A;
}

std::vector<InfoAventura> Aventuras() {
    std::vector<InfoAventura> v;
    for (auto& a : Defs()) {
        const char* mundo = a.preset == PRESET_WOW ? "WoW 5e" : L("D&D clásico (SRD)", "Classic D&D (SRD)");
        v.push_back({L(a.nombreEs, a.nombreEn), mundo, L(a.sesionesEs, a.sesionesEn), L(a.resumenEs, a.resumenEn)});
    }
    return v;
}

std::string CrearAventura(const std::string& raiz, int indice) {
    if (indice < 0 || indice >= (int)Defs().size()) return "";
    const DefAventura& a = Defs()[indice];
    Campana c = CrearCampana(raiz, L(a.nombreEs, a.nombreEn), a.preset);
    c.descripcion = L(a.resumenEs, a.resumenEn);
    c.nivelInicial = a.nivel;
    for (auto& g : a.pregen) {
        const Raza* raza = c.BuscarRaza(g.raza);
        Personaje p;
        p.id = c.NuevoId();
        p.uid = NuevoUidGlobal();
        p.nombre = g.nombre;
        p.raza = g.raza;
        p.clase = g.clase;
        p.modelo = raza ? raza->modelo : "guerrero";
        p.armadura = g.armadura;
        p.escudo = g.escudo;
        p.jugador = L("(pregenerado)", "(pregenerated)");
        p.campanaOrigen = c.nombre;
        p.AplicarConjuntoEstandar();
        p.EquipoPorClase();
        p.armadura = g.armadura;
        p.escudo = g.escudo;
        p.sexo = g.sexo;
        while (p.nivel < a.nivel) p.SubirNivel(raza);
        p.px = PXParaNivel(p.nivel);
        AnotarHistorial(p, c.nombre);
        c.personajes.push_back(p);
    }
    if (!c.Guardar()) return "";
    std::error_code ec;
    fs::create_directories(fs::path(c.carpeta) / "escenarios", ec);
    for (auto& d : a.escenarios) {
        Escena e;
        e.Redimensionar(24, 18);
        d.construir(e);
        e.notas = L(d.notasEs, d.notasEn);
        if (a.preset == PRESET_WOW) {
            e.nombreBando[BANDO_A] = L("Aventureros", "Adventurers");
        }
        // pregenerados en fila en la zona de inicio
        int i = 0;
        for (auto& pj : c.personajes) {
            Pieza& p = e.Poner(pj.modelo, d.pjX, d.pjZ + i, 1, pj.nombre, BANDO_A);
            p.pjId = pj.id;
            p.tam = 1;
            i++;
        }
        if (!e.Guardar(c.RutaEscenario(L(d.nombreEs, d.nombreEn)))) return "";
    }
    return c.carpeta;
}
