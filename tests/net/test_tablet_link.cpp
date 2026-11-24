// Tablet por ENet de verdad, por 127.0.0.1 y en un solo proceso (protocolo 5, mensajes 7 y 8).
// Cada fase tiene un máximo de 5 s. La máquina de acciones vive fuera de net::Host: aquí la aplica
// el test, como hará la plataforma. La tabla es propia (criterio 16).

#include "game/actions.h"
#include "net/copilot.h"
#include "net/enet_runtime.h"
#include "net/host.h"
#include "net/protocol.h"
#include "net/tablet_wire.h"
#include "pump.h"

#include <doctest/doctest.h>

#include <chrono>
#include <cstdint>
#include <enet/enet.h>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace rally::net;
using namespace rally::game;
using rally::tests::pump;
using rally::tests::wall_seconds;

const char* const kText = R"(
action = guardar_tablet
car = any
tablet_requires = out
tablet_result = stowed
branch = copilot
hands = 2
position = copilot_seat
prepare_ms = 200
execute_ms = 400
collect_ms = 200

action = sacar_tablet
car = any
tablet_requires = stowed
tablet_result = out
branch = copilot
hands = 2
position = copilot_seat
prepare_ms = 200
execute_ms = 400
collect_ms = 200
)";

const ActionTable& table() {
    static const ActionTable t = [] {
        ActionParseResult r = parse_actions(kText);
        REQUIRE(r.ok);
        return std::move(r.table);
    }();
    return t;
}

std::unique_ptr<Host> start_host() {
    auto host = std::make_unique<Host>();
    std::string error;
    REQUIRE_MESSAGE(host->start(0, error), error);
    return host;
}

std::unique_ptr<Copilot> start_copilot(std::uint16_t port) {
    auto copilot = std::make_unique<Copilot>();
    std::string error;
    REQUIRE_MESSAGE(copilot->connect("127.0.0.1", port, error), error);
    return copilot;
}

void run_to(ActionMachine& m, std::int64_t step) {
    while (m.now() < step) {
        m.advance(rally::game::CarState{true});
    }
}

// El lado del host de un fotograma: saca las órdenes, las pasa por la función, las aplica a la
// máquina y publica el estado.
struct HostSide {
    Host* host = nullptr;
    ActionMachine machine{table()};
    TabletState state;
    std::vector<ApplyResult> results;

    void apply_orders() {
        while (host->take_tablet_order()) {
            const TabletToggle t =
                tablet_toggle(table(), machine.tablet_stowed(), machine.progress(Player::Copilot));
            REQUIRE(t.valid);
            const ApplyResult r = machine.apply(
                {static_cast<std::uint64_t>(machine.now()), Player::Copilot, t.kind, t.action});
            results.push_back(r);
            state.record(t.kind, r.reject);
        }
    }
    void publish() {
        state.observe(machine.tablet_stowed(), machine.progress(Player::Copilot), machine.now());
        host->publish_tablet(state);
    }
    void frame() {
        host->service();
        apply_orders();
        publish();
    }
};

std::uint8_t connect_with_world(HostSide& side, Copilot& copilot) {
    side.host->set_world("mundo", "coche", 1);
    std::optional<WorldInfo> info;
    REQUIRE(pump(side.host, {&copilot}, [&] {
        side.frame();
        if (!info) {
            info = copilot.take_world();
        }
        return info.has_value();
    }));
    return info->generation;
}

} // namespace

TEST_CASE("net_tablet: the wire formats round-trip and reject what does not fit") {
    const std::string order = encode_tablet_order(7);
    CHECK(order.size() == kTabletOrderBytes);
    const auto bytes = [](const std::string& s) {
        return std::vector<std::uint8_t>(s.begin(), s.end());
    };
    std::uint8_t generation = 0;
    const std::vector<std::uint8_t> ob = bytes(order);
    REQUIRE(decode_tablet_order(ob, generation));
    CHECK(generation == 7);
    std::vector<std::uint8_t> bad = ob;
    bad.push_back(0);
    CHECK_FALSE(decode_tablet_order(bad, generation));
    bad = ob;
    bad[0] = kMsgNoteOrder;
    CHECK_FALSE(decode_tablet_order(bad, generation));
    CHECK_FALSE(decode_tablet_order(std::vector<std::uint8_t>{kMsgTabletOrder}, generation));

    TabletState s;
    s.generation = 9;
    s.orders = 3;
    s.last_kind = EventKind::Cancel;
    s.last_result = Reject::NothingToCancel;
    s.stowed = true;
    s.active = true;
    s.action = 1;
    s.phase = Phase::Done; // la rama del copiloto puede haber acabado antes que la acción
    s.start = 100;
    s.end = 292;
    const std::string wire = encode_tablet_state(s);
    CHECK(wire.size() == kTabletStateBytes);
    TabletState back;
    REQUIRE(decode_tablet_state(bytes(wire), back));
    CHECK(back == s);
    CHECK(wire.size() == 20);

    // Cada campo fuera de rango o no canónico se rechaza.
    const auto reject = [&](std::size_t index, std::uint8_t value) {
        std::vector<std::uint8_t> b = bytes(wire);
        b[index] = value;
        TabletState out;
        return !decode_tablet_state(b, out);
    };
    CHECK(reject(0, kMsgTabletOrder));
    CHECK(reject(6, 2));  // tipo de la orden
    CHECK(reject(7, 9));  // resultado
    CHECK(reject(8, 2));  // guardada
    CHECK(reject(9, 2));  // activa
    CHECK(reject(11, 5)); // fase
    std::vector<std::uint8_t> short_msg = bytes(wire);
    short_msg.pop_back();
    CHECK_FALSE(decode_tablet_state(short_msg, back));
    // Fin antes que el inicio.
    TabletState inverted = s;
    inverted.end = 50;
    CHECK_FALSE(decode_tablet_state(bytes(encode_tablet_state(inverted)), back));
    // Sin acción activa, todo lo de la acción vale 0; sin órdenes, el resultado también.
    TabletState idle_dirty;
    idle_dirty.action = 1;
    CHECK_FALSE(decode_tablet_state(bytes(encode_tablet_state(idle_dirty)), back));
    TabletState no_orders;
    no_orders.last_result = Reject::TabletState;
    CHECK_FALSE(decode_tablet_state(bytes(encode_tablet_state(no_orders)), back));
    TabletState idle;
    CHECK(decode_tablet_state(bytes(encode_tablet_state(idle)), back));
}

TEST_CASE("net_tablet: observe computes start and end from the progress and record counts") {
    TabletState s;
    ActionProgress p;
    p.active = true;
    p.action = 1;
    p.phase = Phase::Execute;
    p.elapsed = 60;
    p.total = 192;
    s.observe(true, p, 500);
    CHECK(s.stowed);
    CHECK(s.active);
    CHECK(s.start == 440);
    CHECK(s.end == 632);
    CHECK(s.phase == Phase::Execute);
    s.observe(false, ActionProgress{}, 600);
    CHECK_FALSE(s.active);
    CHECK(s.start == 0);
    CHECK(s.end == 0);
    CHECK(s.orders == 0);
    s.record(EventKind::Cancel,
             Reject::UnknownAction); // una orden sin acción posible también cuenta
    CHECK(s.orders == 1);
    CHECK(s.last_kind == EventKind::Cancel);
    CHECK(s.last_result == Reject::UnknownAction);
}

TEST_CASE("net_tablet: an order arrives, the host applies it at its step and the copilot sees it") {
    auto host = start_host();
    HostSide side;
    side.host = host.get();
    run_to(side.machine, 100);
    auto copilot = start_copilot(host->port());
    connect_with_world(side, *copilot);
    CHECK(copilot->tablet().orders == 0);

    // Referencia: la tecla 7 en el mismo paso, sobre otra máquina.
    ActionMachine key(table());
    run_to(key, 100);
    const ApplyResult by_key = key.apply({100, Player::Copilot, EventKind::Request, 0});
    REQUIRE(by_key.ok());

    REQUIRE(copilot->send_tablet_order());
    REQUIRE(pump(host.get(), {copilot.get()}, [&] {
        side.frame();
        return copilot->tablet().orders == 1;
    }));
    REQUIRE(side.results.size() == 1);
    const ApplyResult& r = side.results[0];
    CHECK(r.reject == by_key.reject);
    CHECK(r.serial == by_key.serial);
    CHECK(r.start == by_key.start);
    CHECK(r.end == by_key.end);
    CHECK(side.machine.timeline_hash() == key.timeline_hash());
    // Lo que ve el copiloto.
    const TabletState& t = copilot->tablet();
    CHECK(t.last_kind == EventKind::Request);
    CHECK(t.last_result == Reject::Ok);
    CHECK(t.active);
    CHECK(t.action == 0);
    CHECK(t.phase == Phase::Prepare);
    CHECK(t.start == static_cast<std::uint32_t>(by_key.start));
    CHECK(t.end == static_cast<std::uint32_t>(by_key.end));
    CHECK_FALSE(t.stowed);

    // El estado cambia con la fase, sin orden nueva.
    run_to(side.machine, 100 + 60);
    REQUIRE(pump(host.get(), {copilot.get()}, [&] {
        side.frame();
        return copilot->tablet().phase == Phase::Execute;
    }));
    CHECK(copilot->tablet().orders == 1);

    // Otra orden durante la acción la cancela.
    ActionMachine key_cancel(table());
    run_to(key_cancel, 100);
    REQUIRE(key_cancel.apply({100, Player::Copilot, EventKind::Request, 0}).ok());
    run_to(key_cancel, 160);
    const ApplyResult cancel_by_key =
        key_cancel.apply({160, Player::Copilot, EventKind::Cancel, 0});
    REQUIRE(copilot->send_tablet_order());
    REQUIRE(pump(host.get(), {copilot.get()}, [&] {
        side.frame();
        return copilot->tablet().orders == 2;
    }));
    REQUIRE(side.results.size() == 2);
    CHECK(side.results[1].reject == cancel_by_key.reject);
    CHECK(side.results[1].lost_steps == cancel_by_key.lost_steps);
    CHECK(side.results[1].lost_steps > 0);
    CHECK(side.machine.timeline_hash() == key_cancel.timeline_hash());
    CHECK(copilot->tablet().last_kind == EventKind::Cancel);
    CHECK(copilot->tablet().last_result == Reject::Ok);
    CHECK_FALSE(copilot->tablet().active);
    CHECK_FALSE(copilot->tablet().stowed); // cancelada en ejecutar: la tablet no cambió
    CHECK(host->stats().tablet_orders_dropped == 0);
}

TEST_CASE("net_tablet: two orders in one frame count twice, the second sees the first applied") {
    auto host = start_host();
    HostSide side;
    side.host = host.get();
    auto copilot = start_copilot(host->port());
    connect_with_world(side, *copilot);
    REQUIRE(copilot->send_tablet_order());
    REQUIRE(copilot->send_tablet_order());
    REQUIRE(pump(host.get(), {copilot.get()}, [&] {
        side.frame();
        return copilot->tablet().orders == 2;
    }));
    REQUIRE(side.results.size() == 2);
    CHECK(side.results[0].ok());
    CHECK(side.results[1].ok());
    // Pedir y cancelar a la vez: el estado de fondo es el de antes, pero el contador lo dice.
    CHECK(copilot->tablet().last_kind == EventKind::Cancel);
    CHECK_FALSE(copilot->tablet().active);
    CHECK_FALSE(copilot->tablet().stowed);
}

TEST_CASE("net_tablet: an order from the old world is dropped and counted") {
    auto host = start_host();
    HostSide side;
    side.host = host.get();
    auto copilot = start_copilot(host->port());
    connect_with_world(side, *copilot);
    host->set_world("otro", "coche", 2);
    REQUIRE(copilot->send_tablet_order()); // aún con la generación vieja
    REQUIRE(pump(host.get(), {copilot.get()}, [&] {
        host->service();
        return host->stats().tablet_orders_dropped == 1;
    }));
    CHECK_FALSE(host->take_tablet_order());
    CHECK(host->stats().orders_dropped == 0); // el contador de notas no se toca
    // Con el mundo nuevo, las órdenes valen.
    std::optional<WorldInfo> info;
    REQUIRE(pump(host.get(), {copilot.get()}, [&] {
        side.frame();
        if (!info) {
            info = copilot->take_world();
        }
        return info.has_value();
    }));
    REQUIRE(copilot->send_tablet_order());
    REQUIRE(pump(host.get(), {copilot.get()}, [&] {
        side.frame();
        return copilot->tablet().orders == 1;
    }));
    CHECK(host->stats().tablet_orders_dropped == 1);
}

TEST_CASE(
    "net_tablet: orders from a peer that is not the accepted copilot are dropped and counted") {
    auto host = start_host();
    HostSide side;
    side.host = host.get();
    auto first = start_copilot(host->port());
    connect_with_world(side, *first);
    ensure_enet_initialized();
    ENetAddress local{};
    enet_address_set_host_ip(&local, "127.0.0.1");
    local.port = 0;
    ENetHost* client = enet_host_create(&local, 1, 2, 0, 0);
    REQUIRE(client != nullptr);
    ENetAddress server{};
    enet_address_set_host_ip(&server, "127.0.0.1");
    server.port = host->port();
    ENetPeer* peer = enet_host_connect(client, &server, 2, 0);
    REQUIRE(peer != nullptr);
    bool sent = false;
    const double end = wall_seconds() + 3.0;
    while (wall_seconds() < end) {
        side.frame();
        first->service(wall_seconds());
        ENetEvent event;
        while (enet_host_service(client, &event, 0) > 0) {
            if (event.type == ENET_EVENT_TYPE_CONNECT) {
                // La orden va ANTES del saludo (como en las de notas): el par está conectado pero
                // nunca fue el copiloto aceptado. Las tres generaciones posibles dan lo mismo.
                for (std::uint8_t g = 0; g < 3; ++g) {
                    const std::string order = encode_tablet_order(g);
                    enet_peer_send(
                        peer, 0,
                        enet_packet_create(order.data(), order.size(), ENET_PACKET_FLAG_RELIABLE));
                }
                const std::string hello = encode_hello(kProtocolVersion);
                enet_peer_send(
                    peer, 0,
                    enet_packet_create(hello.data(), hello.size(), ENET_PACKET_FLAG_RELIABLE));
                sent = true;
            } else if (event.type == ENET_EVENT_TYPE_RECEIVE) {
                enet_packet_destroy(event.packet);
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    enet_peer_disconnect_now(peer, 0);
    enet_host_flush(client);
    enet_host_destroy(client);
    REQUIRE(sent);
    CHECK(host->stats().tablet_orders_dropped == 3);
    CHECK(side.results.empty());
    CHECK(host->stats().orders_dropped == 0);
    // El primero sigue conectado y sus órdenes valen.
    CHECK(host->copilot_connected());
    REQUIRE(first->send_tablet_order());
    REQUIRE(pump(host.get(), {first.get()}, [&] {
        side.frame();
        return side.results.size() == 1;
    }));
}

TEST_CASE("net_tablet: a full mailbox drops and counts what does not fit") {
    auto host = start_host();
    HostSide side;
    side.host = host.get();
    auto copilot = start_copilot(host->port());
    connect_with_world(side, *copilot);
    for (int i = 0; i < Host::kMaxTabletOrders + 2; ++i) {
        REQUIRE(copilot->send_tablet_order());
    }
    REQUIRE(pump(host.get(), {copilot.get()}, [&] {
        host->service();
        return host->stats().tablet_orders_dropped == 2;
    }));
    int taken = 0;
    while (host->take_tablet_order()) {
        ++taken;
    }
    CHECK(taken == Host::kMaxTabletOrders);
    CHECK_FALSE(host->take_tablet_order());
}

TEST_CASE("net_tablet: a malformed order from the accepted copilot is dropped and counted") {
    // Un copiloto a mano (ENet crudo) que sí es el aceptado: saluda, recibe el mundo y manda dos
    // órdenes mal formadas (3 B y 1 B) y una buena.
    auto host = start_host();
    host->set_world("mundo", "coche", 1);
    ensure_enet_initialized();
    ENetAddress local{};
    enet_address_set_host_ip(&local, "127.0.0.1");
    local.port = 0;
    ENetHost* client = enet_host_create(&local, 1, 2, 0, 0);
    REQUIRE(client != nullptr);
    ENetAddress server{};
    enet_address_set_host_ip(&server, "127.0.0.1");
    server.port = host->port();
    ENetPeer* peer = enet_host_connect(client, &server, 2, 0);
    REQUIRE(peer != nullptr);
    const auto send = [&](const std::string& bytes) {
        enet_peer_send(peer, 0,
                       enet_packet_create(bytes.data(), bytes.size(), ENET_PACKET_FLAG_RELIABLE));
    };
    bool sent = false;
    const double end = wall_seconds() + 5.0;
    while (wall_seconds() < end && host->stats().tablet_orders_dropped < 2) {
        host->service();
        ENetEvent event;
        while (enet_host_service(client, &event, 0) > 0) {
            if (event.type == ENET_EVENT_TYPE_CONNECT) {
                send(encode_hello(kProtocolVersion));
            } else if (event.type == ENET_EVENT_TYPE_RECEIVE) {
                WorldInfo world;
                const std::span<const std::uint8_t> bytes(event.packet->data,
                                                          event.packet->dataLength);
                if (!sent && decode_world(bytes, world)) {
                    std::string three = encode_tablet_order(world.generation);
                    three.push_back('\0');
                    send(three);
                    send(std::string(1, static_cast<char>(kMsgTabletOrder)));
                    send(encode_tablet_order(world.generation));
                    sent = true;
                }
                enet_packet_destroy(event.packet);
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    enet_peer_disconnect_now(peer, 0);
    enet_host_flush(client);
    enet_host_destroy(client);
    REQUIRE(sent);
    CHECK(host->stats().tablet_orders_dropped == 2);
    CHECK(host->take_tablet_order()); // la buena
    CHECK_FALSE(host->take_tablet_order());
}

TEST_CASE("net_tablet: a new world and a disconnect empty the copilot state") {
    auto host = start_host();
    HostSide side;
    side.host = host.get();
    auto copilot = start_copilot(host->port());
    CHECK_FALSE(copilot->send_tablet_order()); // sin conexión
    REQUIRE(pump(host.get(), {copilot.get()}, [&] {
        host->service();
        return copilot->stats().connected;
    }));
    CHECK_FALSE(copilot->send_tablet_order()); // conectado, sin mundo

    connect_with_world(side, *copilot);
    for (int i = 0; i < 3; ++i) {
        REQUIRE(copilot->send_tablet_order());
    }
    REQUIRE(pump(host.get(), {copilot.get()}, [&] {
        side.frame();
        return copilot->tablet().orders == 3;
    }));

    // Mundo nuevo: el copiloto lo vacía; el primer estado del mundo nuevo es la base, con el
    // contador en 3 (no se reinicia).
    host->set_world("otro mundo", "coche", 2);
    std::optional<WorldInfo> info;
    REQUIRE(pump(host.get(), {copilot.get()}, [&] {
        host->service();
        info = copilot->take_world();
        return info.has_value();
    }));
    CHECK(copilot->tablet() == TabletState{});
    REQUIRE(pump(host.get(), {copilot.get()}, [&] {
        side.publish();
        return copilot->tablet().generation == info->generation && copilot->tablet().orders == 3;
    }));

    // Al desconectarse, vacío y sin poder mandar.
    host.reset();
    REQUIRE(pump(nullptr, {copilot.get()}, [&] { return !copilot->stats().connected; }, 2.0));
    CHECK(copilot->tablet() == TabletState{});
    CHECK_FALSE(copilot->send_tablet_order());
}
