#include "net/host.h"

#include "net/enet_runtime.h"
#include "net/notes_wire.h"
#include "net/tablet_wire.h"

#include <array>
#include <enet/enet.h>
#include <span>
#include <utility>
#include <vector>

namespace rally::net {

namespace {

constexpr std::size_t kEnetPeers = 4; // a nivel de ENet; la aplicación acepta uno solo

void send_reliable(ENetPeer* peer, const std::string& bytes) {
    ENetPacket* packet = enet_packet_create(bytes.data(), bytes.size(), ENET_PACKET_FLAG_RELIABLE);
    if (packet == nullptr) {
        return;
    }
    if (enet_peer_send(peer, kChannelReliable, packet) != 0) {
        enet_packet_destroy(packet);
    }
}

} // namespace

struct Host::Impl {
    ENetHost* host = nullptr;
    std::uint16_t port = 0;
    Ipv4 listen = kLoopback;
    ENetPeer* active = nullptr;

    bool has_world = false;
    std::string world_bytes;
    std::string car_text;
    std::uint64_t zone_hash = 0;
    std::uint64_t stage_ground_hash = 0;
    std::uint8_t generation = 0;

    std::int64_t last_index = -1;
    std::uint8_t reset_count = 0; // recolocaciones desde el último mundo enviado
    // Atajos del StageRun ya contados (-1: sin ver aún tras enviar el mundo). Un atajo recoloca el
    // coche en el mismo paso sin que el botón lo diga: también sube el contador.
    std::int32_t shortcuts_seen = -1;
    std::uint64_t sent = 0;
    std::uint64_t received = 0;

    // Notas (protocolo 4): buzón de órdenes aceptadas y qué revisión de la cola se mandó ya.
    std::vector<game::NoteOrder> inbox;
    std::size_t inbox_head = 0;
    std::uint64_t orders_dropped = 0;
    bool notes_published = false;
    std::uint32_t published_revision = 0;

    // Tablet (protocolo 5): órdenes pendientes y lo último publicado.
    int tablet_pending = 0;
    std::uint64_t tablet_orders_dropped = 0;
    bool tablet_published = false;
    TabletState published_tablet;

    void send_world() {
        ++generation; // cada envío del mundo sube la generación (u8, con vuelta)
        WorldInfo info;
        info.generation = generation;
        info.zone_hash = zone_hash;
        info.stage_ground_hash = stage_ground_hash;
        info.world_bytes = world_bytes;
        info.car_text = car_text;
        send_reliable(active, encode_world(info));
        last_index = -1;
        reset_count = 0;
        shortcuts_seen = -1;
        inbox.clear(); // lo aceptado del mundo anterior ya no vale
        inbox_head = 0;
        notes_published = false; // el copiloto vacía sus notas con cada mundo
        tablet_pending = 0;
        tablet_published = false;
    }

    void reject(ENetPeer* peer, const std::string& reason) {
        Reply reply;
        reply.accepted = false;
        reply.reason = reason;
        send_reliable(peer, encode_reply(reply));
        enet_peer_disconnect_later(peer, 0);
    }

    void on_hello(ENetPeer* peer, std::uint16_t version) {
        if (version != kProtocolVersion) {
            reject(peer, "protocolo " + std::to_string(version) + ", este juego usa el " +
                             std::to_string(kProtocolVersion));
            return;
        }
        if (active == peer) {
            return; // saludo repetido
        }
        if (active != nullptr) {
            reject(peer, "ya hay un copiloto");
            return;
        }
        active = peer;
        // Los estados son datos que se renuevan 30 veces por segundo y se mandan sin fiabilidad:
        // la regulación de ENet tiraría estados por culpa de un RTT alto momentáneo (el mundo en
        // vuelo, un fotograma largo), también por una red de verdad.
        enet_peer_throttle_configure(peer, ENET_PEER_PACKET_THROTTLE_INTERVAL,
                                     ENET_PEER_PACKET_THROTTLE_ACCELERATION, 0);
        Reply reply;
        reply.accepted = true;
        send_reliable(peer, encode_reply(reply));
        last_index = -1;
        if (has_world) {
            send_world();
        }
    }

    void on_packet(ENetPeer* peer, enet_uint8 channel, const ENetPacket* packet) {
        if (channel != kChannelReliable) {
            return;
        }
        const std::span<const std::uint8_t> bytes(packet->data, packet->dataLength);
        if (!bytes.empty() && bytes[0] == kMsgTabletOrder) {
            std::uint8_t order_generation = 0;
            // Se cuentan todos los descartes, también los de un par que no es el aceptado.
            if (peer == active && has_world && decode_tablet_order(bytes, order_generation) &&
                order_generation == generation && tablet_pending < Host::kMaxTabletOrders) {
                ++received;
                ++tablet_pending;
            } else {
                ++tablet_orders_dropped;
            }
            return;
        }
        if (!bytes.empty() && bytes[0] == kMsgNoteOrder) {
            if (peer != active) {
                return; // un copiloto rechazado todavía conectado no cuenta
            }
            game::NoteOrder order;
            std::uint8_t order_generation = 0;
            if (has_world && decode_note_order(bytes, order, order_generation) &&
                order_generation == generation) {
                ++received;
                inbox.push_back(order);
            } else {
                ++orders_dropped;
            }
            return;
        }
        std::uint16_t version = 0;
        if (decode_hello(bytes, version)) {
            ++received;
            on_hello(peer, version);
        }
    }
};

Host::Host() : impl_(std::make_unique<Impl>()) {
    impl_->inbox.reserve(static_cast<std::size_t>(game::kMaxNotes));
}

Host::~Host() {
    if (impl_->host == nullptr) {
        return;
    }
    // disconnect_now vacía la cola y avisa al otro lado: no hace falta esperar a un timeout.
    for (std::size_t i = 0; i < impl_->host->peerCount; ++i) {
        ENetPeer* peer = &impl_->host->peers[i];
        if (peer->state != ENET_PEER_STATE_DISCONNECTED) {
            enet_peer_disconnect_now(peer, 0);
        }
    }
    enet_host_flush(impl_->host);
    enet_host_destroy(impl_->host);
}

bool Host::start(std::uint16_t port, std::string& error, bool open) {
    if (impl_->host != nullptr) {
        error = "el host ya está iniciado";
        return false;
    }
    ensure_enet_initialized();
    const Ipv4 listen = net::listen_address(open);
    ENetAddress address{};
    address.host = enet_host_from_ipv4(listen);
    address.port = port;
    impl_->host = enet_host_create(&address, kEnetPeers, 2, 0, 0);
    if (impl_->host == nullptr) {
        error = "no se puede escuchar en " + to_string(listen) + ":" + std::to_string(port);
        return false;
    }
    impl_->host->mtu = kEnetMtu;
    impl_->listen = listen;
    impl_->port = impl_->host->address.port;
    return true;
}

std::uint16_t Host::port() const { return impl_->port; }

Ipv4 Host::listen_address() const { return impl_->listen; }

void Host::set_world(std::string world_bytes, std::string car_text, std::uint64_t zone_hash,
                     std::uint64_t stage_ground_hash) {
    impl_->world_bytes = std::move(world_bytes);
    impl_->car_text = std::move(car_text);
    impl_->zone_hash = zone_hash;
    impl_->stage_ground_hash = stage_ground_hash;
    impl_->has_world = true;
    if (impl_->active != nullptr) {
        impl_->send_world();
    }
}

void Host::after_steps(const sim::SimWorld& world, std::uint32_t step, bool reset_since_last) {
    Impl& s = *impl_;
    if (s.active == nullptr || !s.has_world) {
        return;
    }
    if (reset_since_last) {
        ++s.reset_count; // también en un paso que la cadencia no envía: el contador lo lleva
    }
    if (const sim::StageRunState* run = world.stage_run()) {
        if (s.shortcuts_seen >= 0 && run->shortcuts != s.shortcuts_seen) {
            ++s.reset_count; // atajo: recolocado en stage_spawn(exit_s), sin pulsar el botón
        }
        s.shortcuts_seen = run->shortcuts;
    }
    const std::int64_t index = step / static_cast<std::uint32_t>(kStateEverySteps);
    if (s.last_index >= 0 && index <= s.last_index) {
        return;
    }
    const CarState state = car_state_from(world, step, s.generation, s.reset_count);
    std::array<std::uint8_t, kCarStateBytes> bytes{};
    encode(state, bytes);
    // Sin secuencia: un estado que llega tarde y desordenado todavía sirve (el búfer ordena y
    // descarta duplicados), y la red simulada y la real se comportan igual.
    ENetPacket* packet =
        enet_packet_create(bytes.data(), bytes.size(), ENET_PACKET_FLAG_UNSEQUENCED);
    if (packet != nullptr && enet_peer_send(s.active, kChannelStates, packet) != 0) {
        enet_packet_destroy(packet);
        packet = nullptr;
    }
    if (packet != nullptr) {
        enet_host_flush(s.host);
        ++s.sent;
    }
    s.last_index = index;
}

void Host::service() {
    Impl& s = *impl_;
    if (s.host == nullptr) {
        return;
    }
    ENetEvent event;
    while (enet_host_service(s.host, &event, 0) > 0) {
        switch (event.type) {
        case ENET_EVENT_TYPE_CONNECT:
            enet_peer_timeout(event.peer, 32, 3000, 6000);
            break;
        case ENET_EVENT_TYPE_RECEIVE:
            s.on_packet(event.peer, event.channelID, event.packet);
            enet_packet_destroy(event.packet);
            break;
        case ENET_EVENT_TYPE_DISCONNECT:
            if (event.peer == s.active) {
                s.active = nullptr;
            }
            break;
        case ENET_EVENT_TYPE_NONE:
            break;
        }
    }
}

bool Host::take_note_order(game::NoteOrder& out) {
    Impl& s = *impl_;
    if (s.inbox_head >= s.inbox.size()) {
        return false;
    }
    out = s.inbox[s.inbox_head++];
    if (s.inbox_head == s.inbox.size()) {
        s.inbox.clear(); // conserva la capacidad
        s.inbox_head = 0;
    }
    return true;
}

void Host::publish_notes(const game::NoteQueue& queue) {
    Impl& s = *impl_;
    if (s.active == nullptr || !s.has_world) {
        return;
    }
    if (s.notes_published && queue.revision() == s.published_revision) {
        return;
    }
    send_reliable(s.active, encode_notes_state(notes_state_from(queue, s.generation)));
    s.notes_published = true;
    s.published_revision = queue.revision();
}

bool Host::take_tablet_order() {
    Impl& s = *impl_;
    if (s.tablet_pending <= 0) {
        return false;
    }
    --s.tablet_pending;
    return true;
}

void Host::publish_tablet(const TabletState& state) {
    Impl& s = *impl_;
    if (s.active == nullptr || !s.has_world) {
        return;
    }
    TabletState sealed = state;
    sealed.generation = s.generation;
    if (s.tablet_published && sealed == s.published_tablet) {
        return;
    }
    send_reliable(s.active, encode_tablet_state(sealed));
    s.tablet_published = true;
    s.published_tablet = sealed;
}

bool Host::copilot_connected() const { return impl_->active != nullptr; }

bool Host::copilot_local() const {
    return impl_->active != nullptr &&
           is_loopback(ipv4_from_enet_host(impl_->active->address.host));
}

LinkStats Host::stats() const {
    LinkStats stats;
    stats.connected = impl_->active != nullptr;
    stats.rtt_s = stats.connected ? impl_->active->roundTripTime / 1000.0 : 0.0;
    stats.rtt_variance_s = stats.connected ? impl_->active->roundTripTimeVariance / 1000.0 : 0.0;
    if (impl_->host != nullptr) {
        stats.bytes_out = impl_->host->totalSentData;
        stats.datagrams_out = impl_->host->totalSentPackets;
        stats.bytes_in = impl_->host->totalReceivedData;
        stats.datagrams_in = impl_->host->totalReceivedPackets;
    }
    stats.sent = impl_->sent;
    stats.received = impl_->received;
    stats.orders_dropped = impl_->orders_dropped;
    stats.tablet_orders_dropped = impl_->tablet_orders_dropped;
    return stats;
}

} // namespace rally::net
