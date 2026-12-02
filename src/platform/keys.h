#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace rally::sim {
class SimWorld;
}

namespace rally::platform {

// Teclas del juego (sin menú de reasignación hasta los menús, fase 5). Cada componente tiene su
// tabla en su propio archivo (platform/drive_keys, platform/window_keys y las partes de la demo,
// platform/demo_*_keys) y su enum de acciones; platform/key_tables las junta en una sola: de ella
// salen la ayuda en pantalla (H) y la tabla de docs/teclas.md (keys_markdown; un test la compara
// con el documento). Una tecla repetida en dos tablas en
// contextos que se cruzan hace fallar un test (count_key_conflicts).
// Sin raylib: Key lleva los valores de KeyboardKey de raylib, y platform/keys_raylib.cpp
// comprueba cada uno con un static_assert sobre la misma lista.

// KEY(nombre, sufijo de KEY_ en raylib, valor, etiqueta, etiqueta corta de la ayuda). Etiquetas en
// Latin-1: es lo que tiene la fuente por defecto de raylib.
#define RALLY_KEYS(KEY)                                                                            \
    KEY(Space, SPACE, 32, "Espacio", "Espacio")                                                    \
    KEY(One, ONE, 49, "1", "1")                                                                    \
    KEY(Two, TWO, 50, "2", "2")                                                                    \
    KEY(Three, THREE, 51, "3", "3")                                                                \
    KEY(Four, FOUR, 52, "4", "4")                                                                  \
    KEY(Five, FIVE, 53, "5", "5")                                                                  \
    KEY(Six, SIX, 54, "6", "6")                                                                    \
    KEY(Seven, SEVEN, 55, "7", "7")                                                                \
    KEY(Eight, EIGHT, 56, "8", "8")                                                                \
    KEY(Nine, NINE, 57, "9", "9")                                                                  \
    KEY(B, B, 66, "B", "B")                                                                        \
    KEY(C, C, 67, "C", "C")                                                                        \
    KEY(D, D, 68, "D", "D")                                                                        \
    KEY(E, E, 69, "E", "E")                                                                        \
    KEY(F, F, 70, "F", "F")                                                                        \
    KEY(G, G, 71, "G", "G")                                                                        \
    KEY(H, H, 72, "H", "H")                                                                        \
    KEY(I, I, 73, "I", "I")                                                                        \
    KEY(J, J, 74, "J", "J")                                                                        \
    KEY(K, K, 75, "K", "K")                                                                        \
    KEY(L, L, 76, "L", "L")                                                                        \
    KEY(M, M, 77, "M", "M")                                                                        \
    KEY(N, N, 78, "N", "N")                                                                        \
    KEY(O, O, 79, "O", "O")                                                                        \
    KEY(P, P, 80, "P", "P")                                                                        \
    KEY(Q, Q, 81, "Q", "Q")                                                                        \
    KEY(R, R, 82, "R", "R")                                                                        \
    KEY(S, S, 83, "S", "S")                                                                        \
    KEY(T, T, 84, "T", "T")                                                                        \
    KEY(U, U, 85, "U", "U")                                                                        \
    KEY(V, V, 86, "V", "V")                                                                        \
    KEY(W, W, 87, "W", "W")                                                                        \
    KEY(X, X, 88, "X", "X")                                                                        \
    KEY(Y, Y, 89, "Y", "Y")                                                                        \
    KEY(Z, Z, 90, "Z", "Z")                                                                        \
    KEY(A, A, 65, "A", "A")                                                                        \
    KEY(Escape, ESCAPE, 256, "Esc", "Esc")                                                         \
    KEY(Enter, ENTER, 257, "Intro", "Intro")                                                       \
    KEY(Tab, TAB, 258, "Tab", "Tab")                                                               \
    KEY(Backspace, BACKSPACE, 259, "Retroceso", "Retroceso")                                       \
    KEY(Insert, INSERT, 260, "Insert", "Insert")                                                   \
    KEY(Delete, DELETE, 261, "Supr", "Supr")                                                       \
    KEY(Right, RIGHT, 262, "Derecha", "Der.")                                                      \
    KEY(Left, LEFT, 263, "Izquierda", "Izq.")                                                      \
    KEY(Down, DOWN, 264, "Abajo", "Abajo")                                                         \
    KEY(Up, UP, 265, "Arriba", "Arriba")                                                           \
    KEY(PageUp, PAGE_UP, 266, "Re Pág", "Re Pág")                                                  \
    KEY(PageDown, PAGE_DOWN, 267, "Av Pág", "Av Pág")                                              \
    KEY(Home, HOME, 268, "Inicio", "Inicio")                                                       \
    KEY(End, END, 269, "Fin", "Fin")                                                               \
    KEY(F1, F1, 290, "F1", "F1")                                                                   \
    KEY(F2, F2, 291, "F2", "F2")                                                                   \
    KEY(F3, F3, 292, "F3", "F3")                                                                   \
    KEY(F4, F4, 293, "F4", "F4")                                                                   \
    KEY(F5, F5, 294, "F5", "F5")                                                                   \
    KEY(F6, F6, 295, "F6", "F6")                                                                   \
    KEY(F7, F7, 296, "F7", "F7")                                                                   \
    KEY(F8, F8, 297, "F8", "F8")                                                                   \
    KEY(F9, F9, 298, "F9", "F9") KEY(F10, F10, 299, "F10", "F10") KEY(F11, F11, 300, "F11", "F11")

enum class Key : int {
    None = 0,
#define RALLY_KEY_ENUM(name, raylib, value, label, short_label) name = value,
    RALLY_KEYS(RALLY_KEY_ENUM)
#undef RALLY_KEY_ENUM
    // La tecla ISO de al lado de la Z («<>»): raylib no la tiene (su tabla manda ese scancode de
    // SDL a 0). No va en RALLY_KEYS, que se comprueba contra raylib: se lee con SDL
    // (platform/iso_key) y su valor no es de ninguna KeyboardKey.
    IsoLess = 1000,
};

// Etiqueta de la tecla ("" para None): la del documento y la corta de la ayuda en pantalla.
std::string_view key_label(Key key);
std::string_view key_label_short(Key key);

// Una tecla con o sin Alt. Una pulsación sin Alt no cuenta si Alt está pulsado (Alt+Intro no es
// Intro); las teclas que se mantienen (conducir, asiento) no miran Alt.
struct KeyChord {
    Key key = Key::None;
    bool alt = false;
};

// Mando, por posición (nunca por letra).
enum class PadControl : std::uint8_t {
    None,
    LeftStickX,
    RightStick, // el stick derecho, en los dos ejes (mirar)
    RightTrigger,
    LeftTrigger,
    FaceSouth, // botón de abajo de la cara derecha: A Xbox, Cruz PlayStation, B Nintendo
    FaceNorth, // el de arriba: Y Xbox, Triángulo PlayStation, X Nintendo
    LeftShoulder,
    RightShoulder,
    DPadVertical, // la cruceta, arriba y abajo (el cursor de la tablet del copiloto)
    // Los diales del copiloto (lote 7): solo para la tabla y su texto, el copiloto los lee con
    // platform/copilot_dial_input.
    Shoulders,      // los dos hombros: el lado del dial principal
    DPadHorizontal, // la cruceta, izquierda y derecha: [−] y [+] del contador
    FaceWest, // el de la izquierda de la cara derecha: X Xbox, Cuadrado PlayStation, Y Nintendo
    Back,     // Back, Select, Compartir
    FaceEast, // el de la derecha de la cara derecha: B Xbox, Círculo PlayStation, A Nintendo
    Start,    // Start, Opciones, +
    LeftStickPress,  // pulsar el stick izquierdo (L3)
    RightStickPress, // pulsar el stick derecho (R3)
};

// La familia de mando cuyos nombres de botón se enseñan (lote 9, ajustes-plataforma): Xbox (A, B,
// X, Y, LB, RB, LT, RT, View, Menu, LS, RS), PlayStation (Cruz, Círculo, Cuadrado, Triángulo, L1,
// R1, L2, R2, Share/Create, Options, L3, R3) o Switch Pro (B, A, Y, X, L, R, ZL, ZR, -, +, LS, RS).
// La del mando activo de cada papel; sin mando, Xbox.
enum class PadFamily : std::uint8_t { Xbox, PlayStation, Switch };
inline constexpr int kPadFamilyCount = 3;
// Familia de un tipo de SDL_GetGamepadStringForType («ps4», «ps5», «switchpro», «xboxone»...);
// nullptr o un tipo que no se reconoce: Xbox.
PadFamily pad_family_from_type(const char* type);
std::string_view pad_family_name(PadFamily family);

// Una tecla de una tabla, sin Alt o con él.
constexpr KeyChord chord(Key key, bool alt = false) { return KeyChord{key, alt}; }

struct KeyTable;

// Fila sin acción (la pareja de una fila que no la tiene).
inline constexpr std::uint8_t kNoAction = 0xFF;

// Una acción: su tabla y su índice en el enum de esa tabla (action() de cada componente).
struct ActionRef {
    const KeyTable* table = nullptr;
    std::uint8_t index = kNoAction;
};

// Contextos en los que vale una tecla. Solo uno está activo a la vez: la zona sin el modo a
// ciegas, la zona a ciegas, el tramo o el recinto. Una tecla puede repetirse solo en contextos
// disjuntos.
enum KeyContext : std::uint8_t {
    kContextZone = 1,
    kContextBlind = 2,
    kContextArena = 4,
    kContextStage =
        16, // el modo tramo (K; lote 5): la zona sin G, M ni Y; su U es la irregularidad
    kContextAll = kContextZone | kContextBlind | kContextArena | kContextStage,
    // La ventana de rally.exe --copiloto (lote 3). No está en kContextAll: sus teclas propias (Z)
    // nunca se disparan en el juego; las del juego que valen en el copiloto (Tab, F1, F3, H, F11,
    // Esc y Mirar) llevan además este bit y se leen con kContextCopilot.
    kContextCopilot = 8,
};

enum class KeyBlock : std::uint8_t {
    Drive,
    CameraSeat,
    Zone,
    Recording,
    Debug,
    General,
    Tablet, // la tablet del copiloto (lote 6): solo en la ventana del copiloto
    Count
};
inline constexpr int kKeyBlockCount = static_cast<int>(KeyBlock::Count);
std::string_view key_block_name(KeyBlock block);

// Una fila de una tabla. Las acciones en pareja (girar, asiento) van en una sola fila: `action`
// con `keys` y `pair_action` con `pair_keys` (la tecla i de cada una forma la pareja i). Las
// acciones son índices del enum de la tabla de la fila.
struct KeyBinding {
    std::uint8_t action = kNoAction;
    std::array<KeyChord, 2> keys{};
    std::uint8_t pair_action = kNoAction;
    std::array<KeyChord, 2> pair_keys{};
    PadControl pad = PadControl::None;
    std::uint8_t contexts = kContextAll;
    KeyBlock block = KeyBlock::General;
    std::uint16_t order = 0; // puesto en el bloque, en la ayuda y en el documento
    const char* text = "";   // corto: la ayuda y la columna Acción
    const char* detail = ""; // solo en el documento, detrás de text y ": "
    // Reconstruye el mundo o empieza otra grabación: solo con el coche parado o en pausa (KeyGate).
    bool needs_stop = false;
    const KeyTable* table = nullptr; // la de la fila; la pone join_key_tables
};

// La tabla de un componente: sus filas y cuántas acciones tiene su enum (cada una, en una fila).
struct KeyTable {
    const char* name = "";
    std::span<const KeyBinding> rows;
    std::uint8_t action_count = 0;
};

// Junta tablas en una: cada fila con su tabla, ordenadas por bloque y por `order` (las de igual
// bloque y orden, en el orden de las tablas).
std::vector<KeyBinding> join_key_tables(std::span<const KeyTable* const> tables);

// La tabla de todo el juego: las de platform/key_tables, juntas (se construye la primera vez).
std::span<const KeyBinding> key_table();

// Teclas, mando y contextos de una acción (en la fila de su pareja, si la tiene).
std::array<KeyChord, 2> chords_for(ActionRef action,
                                   std::span<const KeyBinding> table = key_table());
PadControl pad_for(ActionRef action, std::span<const KeyBinding> table = key_table());
std::uint8_t contexts_for(ActionRef action, std::span<const KeyBinding> table = key_table());

// ¿Vale la acción en el contexto activo? Sí si sus contextos incluyen alguno de los bits de
// `context`. Una acción que no está en la tabla no vale en ninguno. Es la única comprobación de
// contexto: platform/keys_raylib la usa en las cuatro consultas de teclas, que reciben siempre el
// contexto (lote 4: la B del copiloto no se disparaba porque se leía en kContextAll).
bool action_valid_in(ActionRef action, std::uint8_t context,
                     std::span<const KeyBinding> table = key_table());

// El guardián de los ajustes que reconstruyen el mundo (una sola comprobación para todos): con el
// coche en marcha no valen. Parado = por debajo de 2 km/h (constante propia de la plataforma: no es
// la de la caja de cambios, que cambia con marcha-atras), «<» estricto; en pausa siempre valen.
inline constexpr double kKeyStopSpeed = 2.0 / 3.6; // m/s
struct KeyGate {
    bool allowed = true;
};
KeyGate make_key_gate(double speed_mps, bool paused);
bool key_gate_allows(const KeyBinding& binding, const KeyGate& gate);
// El guardián de un mundo: la velocidad del cuerpo del coche (módulo de la velocidad lineal, en
// m/s) y la pausa. Es el cálculo que hace DriveDemo una vez por fotograma.
KeyGate make_key_gate(const sim::SimWorld& world, bool paused);
// Qué hace una pulsación (`hit`: la acción vale en el contexto y la tecla está pulsada) ante el
// guardián: Idle si no hubo pulsación, Blocked si es de las que piden coche parado y el guardián
// está cerrado, y Fire si se dispara. Es la única regla; keys_raylib la llama.
enum class KeyPress : std::uint8_t { Idle, Fire, Blocked };
KeyPress key_press_outcome(ActionRef action, bool hit, const KeyGate& gate,
                           std::span<const KeyBinding> table = key_table());
// ¿Lleva la acción la marca needs_stop?
bool action_needs_stop(ActionRef action, std::span<const KeyBinding> table = key_table());

// Pares de (tecla con Alt o sin él) repetidos en contextos que se cruzan, y parejas de filas con
// contextos que se cruzan y alguna entrada física del mando en común (por entrada, no por valor de
// PadControl: Shoulders y LeftShoulder chocan; las parejas de una misma fila no cuentan).
int count_key_conflicts(std::span<const KeyBinding> table);

// Etiquetas de una fila: "A/D o Izquierda/Derecha", "F11 o Alt+Intro"... (short: las cortas).
std::string keys_text(const KeyBinding& binding, bool short_labels = false);
// Mando: en el documento, la descripción y los nombres de las tres familias; en la ayuda, solo el
// nombre del botón en la familia dada (los controles que no cambian de nombre, como la cruceta, dan
// el mismo en las tres). Back y Start se llaman distinto según el modelo y no solo la familia:
// Back/Start en el Xbox 360, View/Menu en el Xbox One, Select/Start en el PS3, Share/Options en el
// PS4 y Create/Options en el PS5. `type` es el de SDL_GetGamepadStringForType; nullptr: el nombre
// de la familia.
std::string pad_text_doc(PadControl pad);
std::string_view pad_text_short(PadControl pad, PadFamily family = PadFamily::Xbox,
                                const char* type = nullptr);
// "teclas · mando" (sin mando, solo las teclas).
std::string binding_label_doc(const KeyBinding& binding);
std::string binding_label_short(const KeyBinding& binding, PadFamily family = PadFamily::Xbox,
                                const char* type = nullptr);

// Tablas de docs/teclas.md, una por bloque con teclas, en el orden de la tabla.
std::string keys_markdown(std::span<const KeyBinding> table);

} // namespace rally::platform
