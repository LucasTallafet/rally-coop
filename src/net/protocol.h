#pragma once

// Protocolo de red 6 (1: lote 3 §2.5; 2: lote 5 §2.4, el mundo lleva el hash del suelo del
// tramo; 3: lote 6 §2.2, el estado del coche lleva s, t y «en carretera»; 4: lote 7 §2.2, los
// mensajes de notas de net/notes_wire.h; 5: lote 8, mensajes 7 y 8 de la tablet
// (net/tablet_wire.h), las marcas de la nota son u16, hay 8 peligros y «vaciar» quita todas; 6:
// lote 10, órdenes «corregir» y «borrar esta» con el ancla en mm, resultado «ya pasada» y el
// estado de las notas lleva grado, lado, marcas y distancia de cada una):
// constantes y mensajes de control. Little-endian, campo a campo; cada mensaje empieza por un u8
// con su tipo. El estado del coche (tipo 1) está en net/car_state.h. Sin ENet.

#include "net/car_state.h"

#include <cstdint>
#include <span>
#include <string>

namespace rally::net {

inline constexpr std::uint16_t kProtocolVersion = 6;
inline constexpr std::uint16_t kDefaultPort = 29470;
inline constexpr int kStateEverySteps = 8; // 30 Hz a 240 Hz
inline constexpr double kStepRate = 240.0; // pasos por segundo de la simulación
inline constexpr double kInterpolationDelay =
    0.100; // s (24 pasos); búfer local, ver buffer_policy.h
// MTU de ENet: 1200 + 28 B de IP/UDP caben en los 1280 B de Tailscale sin fragmentar en IP.
inline constexpr std::uint32_t kEnetMtu = 1200;
inline constexpr double kMaxExtrapolation = 0.100; // s; después, quieto

inline constexpr std::uint8_t kMsgWorld = 2;
inline constexpr std::uint8_t kMsgHello = 3;
inline constexpr std::uint8_t kMsgReply = 4;
inline constexpr std::uint8_t kMsgNoteOrder = 5;   // copiloto → host, canal 0 (net/notes_wire.h)
inline constexpr std::uint8_t kMsgNotesState = 6;  // host → copiloto, canal 0 (net/notes_wire.h)
inline constexpr std::uint8_t kMsgTabletOrder = 7; // copiloto → host, canal 0 (net/tablet_wire.h)
inline constexpr std::uint8_t kMsgTabletState = 8; // host → copiloto, canal 0 (net/tablet_wire.h)

// Canales de ENet: 0 fiable (control y mundo), 1 no fiable (estados).
inline constexpr int kChannelReliable = 0;
inline constexpr int kChannelStates = 1;

// Mundo que el host manda al copiloto para construirlo. `world_bytes` es lo que da
// io::serialize_world y `car_text` el archivo del coche entero; la plataforma los llama.
struct WorldInfo {
    std::uint8_t generation = 0;
    std::uint64_t zone_hash = 0;
    std::uint64_t stage_ground_hash = 0; // SimWorld::stage_ground_hash (0 sin tramo)
    std::string world_bytes;
    std::string car_text;
};

struct Reply {
    std::uint16_t version = kProtocolVersion;
    bool accepted = false;
    std::string reason; // UTF-8; vacío si se acepta
};

struct LinkStats {
    bool connected = false;
    double rtt_s = 0.0;
    // La variación del RTT tal como la da ENet: una desviación media suavizada (ganancia 1/4),
    // no una σ; con el RTT, incluye hasta un fotograma de cada lado (cada extremo atiende ENet
    // una vez por fotograma).
    double rtt_variance_s = 0.0;
    // Contadores de ENet de este extremo (todo el host, sin las cabeceras IP/UDP de 28 B por
    // datagrama): para medir el ancho de banda.
    std::uint64_t bytes_out = 0, datagrams_out = 0, bytes_in = 0, datagrams_in = 0;
    std::uint64_t sent = 0;     // mensajes de estado enviados (host) o 0 (copiloto)
    std::uint64_t received = 0; // estados recibidos (copiloto) o mensajes de control (host)
    // Host: órdenes de notas descartadas (de otro mundo o mal formadas). Una orden que cruza un
    // cambio de mundo, o una reconexión (cada envío del mundo sube la generación), se descarta.
    std::uint64_t orders_dropped = 0;
    // Host: órdenes de la tablet descartadas (de otro mundo, de un par que no es el copiloto
    // aceptado, mal formadas o con el buzón lleno).
    std::uint64_t tablet_orders_dropped = 0;
};

// Los `decode_*` devuelven false si el tamaño no cuadra con lo que dicen las longitudes o el
// tipo es otro; no leen fuera del mensaje.
std::string encode_hello(std::uint16_t version);
bool decode_hello(std::span<const std::uint8_t> in, std::uint16_t& version);
std::string encode_reply(const Reply& reply);
bool decode_reply(std::span<const std::uint8_t> in, Reply& out);
std::string encode_world(const WorldInfo& world);
bool decode_world(std::span<const std::uint8_t> in, WorldInfo& out);

} // namespace rally::net
