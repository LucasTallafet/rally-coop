#include "game/copilot_bot.h"
#include "game/direction_changes.h"
#include "net/copilot.h"
#include "net/host.h"
#include "platform/notes_host.h"
#include "sim/reference_speed.h"
#include "sim/stage_track.h"
#include "stage_driver.h"

#include <doctest/doctest.h>

#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
#include <vector>

// El copiloto bot en el host (lote 8, conexiones): NotesSession lo llama en cada paso de la
// simulación; sus órdenes entran por la cola y el registro. Sin ventana ni mando.
namespace rally::platform {
namespace {

constexpr double kSpeed = 20.0;
constexpr std::uint64_t kStep0 = 5000; // el número de paso no empieza en 0

struct Fixture {
    sim::StageTrack track;
    std::vector<game::DirectionChange> changes;
    std::filesystem::path dir;
    std::string log_path;

    explicit Fixture(const std::string& text = tests::lazadas_stage_text()) {
        const sim::StageParseResult r = sim::StageTrack::build(text, track);
        REQUIRE_MESSAGE(r.ok, r.error);
        changes = game::direction_changes(track.axis());
        dir = std::filesystem::temp_directory_path() / "rally_bot_test";
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
        log_path = (dir / "pasada-notas.csv").string();
    }
    ~Fixture() {
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
    }
    double length() const { return track.axis().length(); }
    void start(NotesSession& session) {
        session.start_stage(length(), changes, "prueba", log_path);
        session.attach_bot(track.axis());
    }
    sim::ReferenceSpeedProfile profile() const {
        return sim::ReferenceSpeedProfile::build(track.axis());
    }
};

// Guion: s(paso) a 20 m/s desde −5 m hasta pasada la meta.
std::uint64_t script_steps(double length) {
    return static_cast<std::uint64_t>((length + 40.0) / kSpeed * 240.0);
}
double script_s(std::uint64_t i) { return -5.0 + kSpeed * static_cast<double>(i) / 240.0; }

// Lo que saca un CopilotBot solo con el mismo guion.
std::vector<BotApplied> reference_orders(const Fixture& f) {
    const sim::ReferenceSpeedProfile profile = f.profile();
    game::CopilotBot bot(f.track.axis(), f.changes, profile);
    std::vector<BotApplied> out;
    for (std::uint64_t i = 0; i < script_steps(f.length()); ++i) {
        game::NoteOrder o;
        if (bot.update(kStep0 + i, script_s(i), kSpeed, o)) {
            out.push_back({kStep0 + i, script_s(i), o});
        }
    }
    return out;
}

// Pasa el guion por la sesión; cada `flush_every` pasos aplica el buzón (1: cada paso; 4: 60 fps).
// `before` se llama antes de cada paso con su índice.
template <typename Before>
void run_session(NotesSession& session, const Fixture& f, std::uint64_t flush_every,
                 Before before) {
    const std::uint64_t n = script_steps(f.length());
    for (std::uint64_t i = 0; i < n; ++i) {
        before(i);
        session.bot_step(kStep0 + i, script_s(i), kSpeed);
        if ((i + 1) % flush_every == 0) {
            session.flush_bot(kStep0 + i, script_s(i));
        }
    }
    session.flush_bot(kStep0 + n, script_s(n));
}

int count_kind(const std::vector<BotApplied>& v, game::NoteOrderKind kind) {
    int n = 0;
    for (const BotApplied& a : v) {
        n += a.order.kind == kind ? 1 : 0;
    }
    return n;
}

void check_none_behind(const std::vector<BotApplied>& v) {
    for (const BotApplied& a : v) {
        if (a.order.kind == game::NoteOrderKind::Corner ||
            a.order.kind == game::NoteOrderKind::Hazard) {
            CHECK(a.order.s >= a.s - 1e-9);
        }
    }
}

} // namespace

TEST_CASE("bot host: one order per frame at most") {
    CHECK(kMaxStepsPerFrame < static_cast<int>(game::kBotOrderGapSteps));
}

TEST_CASE("bot host: the queue and the log get what a lone bot sings, at the same steps") {
    Fixture f;
    const std::vector<BotApplied> want = reference_orders(f);
    REQUIRE(!want.empty());
    // Tantas notas como tiene el plan (una curva o un peligro por nota).
    const sim::ReferenceSpeedProfile profile = f.profile();
    const game::CopilotBot plan_bot(f.track.axis(), f.changes, profile);
    int notes = 0;
    for (const BotApplied& a : want) {
        notes += a.order.kind == game::NoteOrderKind::Corner ||
                         a.order.kind == game::NoteOrderKind::Hazard
                     ? 1
                     : 0;
    }
    CHECK(notes == static_cast<int>(plan_bot.plan().size()));
    for (const std::uint64_t flush_every : {std::uint64_t{1}, std::uint64_t{4}}) {
        INFO("flush cada ", flush_every, " pasos");
        NotesSession session;
        std::vector<BotApplied> got;
        session.set_bot_trace(&got);
        f.start(session);
        session.set_bot_enabled(true);
        session.flush_bot(kStep0, script_s(0)); // resuelve el encendido
        run_session(session, f, flush_every, [](std::uint64_t) {});
        REQUIRE(got.size() == want.size());
        for (std::size_t i = 0; i < want.size(); ++i) {
            CHECK(got[i].step == want[i].step);
            CHECK(got[i].s == want[i].s);
            CHECK(got[i].order == want[i].order);
        }
        CHECK(session.bot_started() == plan_bot.plan().size());
        CHECK(session.bot_log_open());
        CHECK_FALSE(session.log_open()); // el de una persona no se abre
        CHECK(session.queue().size() > 0);
        session.close();
        CHECK(std::filesystem::exists(f.dir / "pasada-notas-bot.csv"));
        CHECK_FALSE(std::filesystem::exists(f.dir / "pasada-notas.csv"));
    }
}

TEST_CASE("bot host: the mirror of the bot's count equals the bot's own, after every order") {
    Fixture f;
    const sim::ReferenceSpeedProfile profile = f.profile();
    game::CopilotBot lone(f.track.axis(), f.changes, profile);
    NotesSession session;
    f.start(session);
    for (std::uint64_t i = 0; i < script_steps(f.length()); ++i) {
        game::NoteOrder o;
        lone.update(kStep0 + i, script_s(i), kSpeed, o);
        session.bot_step(kStep0 + i, script_s(i), kSpeed);
        CHECK(session.bot_started() == lone.started());
    }
}

TEST_CASE("bot host: switched off, the bot adds no orders but keeps its place") {
    Fixture f;
    NotesSession session;
    std::vector<BotApplied> got;
    session.set_bot_trace(&got);
    f.start(session);
    run_session(session, f, 1, [](std::uint64_t) {});
    CHECK(got.empty());
    CHECK(session.queue().size() == 0);
    CHECK_FALSE(session.bot_log_open());
    CHECK(session.bot_started() > 0); // corrió igual
}

TEST_CASE("bot host: parked before the start, it sings only when the first note is within reach") {
    Fixture f;
    const sim::ReferenceSpeedProfile profile = f.profile();
    const game::CopilotBot plan_bot(f.track.axis(), f.changes, profile);
    REQUIRE(!plan_bot.plan().empty());
    const double anchor = plan_bot.plan()[0].anchor_s;
    for (const auto& [offset, expect] : {std::pair{-61.0, false}, std::pair{-59.0, true}}) {
        NotesSession session;
        std::vector<BotApplied> got;
        session.set_bot_trace(&got);
        f.start(session);
        session.set_bot_enabled(true);
        session.flush_bot(kStep0, 0.0);
        for (std::uint64_t i = 0; i < 2000; ++i) {
            session.bot_step(kStep0 + i, anchor + offset, 0.0);
            session.flush_bot(kStep0 + i, anchor + offset);
        }
        CHECK(!got.empty() == expect);
    }
}

TEST_CASE("bot host: switched on mid-pass drops the rest of a half-sung note and clears once") {
    Fixture f;
    const std::vector<BotApplied> all = reference_orders(f);
    REQUIRE(all.size() > 8);
    // Se enciende justo tras la primera orden de la primera nota (que tiene más de una).
    const std::uint64_t on_at = all[0].step - kStep0 + 1;
    const sim::ReferenceSpeedProfile profile = f.profile();
    const game::CopilotBot plan_bot(f.track.axis(), f.changes, profile);
    REQUIRE(plan_bot.plan()[0].count > 1);
    NotesSession session;
    std::vector<BotApplied> got;
    session.set_bot_trace(&got);
    f.start(session);
    // Una nota de una persona en la cola: al encender, se vacía con una sola orden.
    session.apply_person_order(game::corner_order(100.0, game::NoteGrade::G3, game::NoteSide::Left),
                               kStep0, 0.0);
    REQUIRE(session.queue().size() == 1);
    run_session(session, f, 4, [&](std::uint64_t i) {
        if (i == on_at) {
            session.set_bot_enabled(true);
        }
    });
    CHECK(count_kind(got, game::NoteOrderKind::ClearAll) == 1);
    check_none_behind(got);
    // Lo que se canta es exactamente lo que el bot saca desde la segunda nota: las órdenes que
    // quedaban de la primera (orders[1..]) se tiran, comparadas enteras y en su sitio.
    const std::size_t first_count = static_cast<std::size_t>(plan_bot.plan()[0].count);
    std::vector<BotApplied> sung;
    for (const BotApplied& a : got) {
        if (a.order.kind != game::NoteOrderKind::ClearAll) {
            sung.push_back(a);
        }
    }
    REQUIRE(sung.size() == all.size() - first_count);
    for (std::size_t k = 0; k < sung.size(); ++k) {
        CHECK(sung[k].step == all[first_count + k].step);
        CHECK(sung[k].order == all[first_count + k].order);
    }
    CHECK(count_kind(got, game::NoteOrderKind::Corner) > 0);
}

TEST_CASE("bot host: relocating keeps the queue and the bot; a new world empties both") {
    Fixture f;
    NotesSession session;
    std::vector<BotApplied> got;
    session.set_bot_trace(&got);
    f.start(session);
    session.set_bot_enabled(true);
    session.flush_bot(kStep0, script_s(0));
    std::uint64_t i = 0;
    for (; i < 2400; ++i) {
        session.bot_step(kStep0 + i, script_s(i), kSpeed);
        session.flush_bot(kStep0 + i, script_s(i));
    }
    const int size = session.queue().size();
    const std::size_t sung = got.size();
    REQUIRE(size > 0);
    // Recolocar hacia atrás: la cola no se vacía y el bot sigue donde iba.
    for (std::uint64_t k = 0; k < 400; ++k, ++i) {
        session.bot_step(kStep0 + i, 20.0, kSpeed);
        session.flush_bot(kStep0 + i, 20.0);
    }
    CHECK(session.queue().size() >= size);
    CHECK(got.size() >= sung);
    CHECK(count_kind(got, game::NoteOrderKind::ClearAll) == 0);
    // Hacia delante (atajo): lo mismo.
    for (std::uint64_t k = 0; k < 400; ++k, ++i) {
        session.bot_step(kStep0 + i, 1200.0, kSpeed);
        session.flush_bot(kStep0 + i, 1200.0);
    }
    CHECK(session.queue().size() >= size);
    CHECK(count_kind(got, game::NoteOrderKind::ClearAll) == 0);
    // Mundo nuevo: cola vacía y el bot canta otra vez lo mismo desde el principio.
    f.start(session);
    CHECK(session.queue().size() == 0);
    CHECK(session.bot_started() == 0); // el espejo también empieza de cero
    got.clear();
    session.flush_bot(kStep0, script_s(0));
    const std::vector<BotApplied> want = reference_orders(f);
    run_session(session, f, 1, [](std::uint64_t) {});
    REQUIRE(got.size() == want.size());
    for (std::size_t k = 0; k < want.size(); ++k) {
        CHECK(got[k].step == want[k].step);
        CHECK(got[k].order == want[k].order);
    }
}

TEST_CASE("bot host: a new world while the old one was mid-note starts the mirror from zero") {
    Fixture f;
    const std::vector<BotApplied> all = reference_orders(f);
    const sim::ReferenceSpeedProfile profile = f.profile();
    const game::CopilotBot plan_bot(f.track.axis(), f.changes, profile);
    const std::size_t first_count = static_cast<std::size_t>(plan_bot.plan()[0].count);
    REQUIRE(first_count > 1);
    REQUIRE(all.size() > first_count);
    NotesSession session;
    std::vector<BotApplied> got;
    session.set_bot_trace(&got);
    f.start(session);
    session.set_bot_enabled(true);
    session.flush_bot(kStep0, script_s(0));
    // Mundo viejo: se corre hasta mitad de la segunda nota.
    const std::uint64_t until = all[first_count].step - kStep0 + 1;
    for (std::uint64_t i = 0; i < until; ++i) {
        session.bot_step(kStep0 + i, script_s(i), kSpeed);
        session.flush_bot(kStep0 + i, script_s(i));
    }
    REQUIRE(session.bot_started() == 2);
    // Mundo nuevo: el bot y su espejo empiezan de cero; se enciende a media nota.
    session.set_bot_enabled(false);
    f.start(session);
    CHECK(session.bot_started() == 0);
    got.clear();
    const std::uint64_t on_at = all[0].step - kStep0 + 1;
    run_session(session, f, 4, [&](std::uint64_t i) {
        if (i == on_at) {
            session.set_bot_enabled(true);
        }
    });
    std::vector<BotApplied> sung;
    for (const BotApplied& a : got) {
        if (a.order.kind != game::NoteOrderKind::ClearAll) {
            sung.push_back(a);
        }
    }
    REQUIRE(sung.size() == all.size() - first_count);
    for (std::size_t k = 0; k < sung.size(); ++k) {
        CHECK(sung[k].order == all[first_count + k].order);
    }
}

TEST_CASE("bot host: a world without a stage has no bot and drops its orders") {
    NotesSession session;
    session.start_without_stage();
    session.set_bot_enabled(true);
    CHECK_FALSE(session.bot_present());
    CHECK_FALSE(session.bot_active());
    session.bot_step(kStep0, 0.0, 20.0);
    CHECK(session.flush_bot(kStep0, 0.0) == 0);
    CHECK(session.queue().size() == 0);
}

namespace {

template <typename Done>
bool pump_until(net::Host& host, net::Copilot& copilot, Done done) {
    const auto start = std::chrono::steady_clock::now();
    const auto now = [&] {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    };
    while (now() < 5.0) {
        host.service();
        copilot.service(now());
        if (done()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return done();
}

} // namespace

TEST_CASE("bot host: a copilot silences the bot and empties its notes; when it leaves, one clear") {
    Fixture f;
    net::Host host;
    std::string error;
    REQUIRE_MESSAGE(host.start(0, error), error);
    NotesSession session;
    std::vector<BotApplied> got;
    session.set_bot_trace(&got);
    f.start(session);
    session.set_bot_enabled(true);
    const std::uint64_t n = script_steps(f.length());
    const std::uint64_t third = n / 3;
    std::uint64_t i = 0;
    const auto drive = [&](std::uint64_t until) {
        for (; i < until; ++i) {
            session.bot_step(kStep0 + i, script_s(i), kSpeed);
            if (i % 4 == 3) {
                host.service();
                session.pump(host, kStep0 + i, script_s(i));
            }
        }
    };
    // Primer tercio, sin copiloto: el bot canta.
    drive(third);
    CHECK(session.bot_active());
    CHECK(session.queue().size() > 0);
    const std::size_t sung_alone = got.size();
    CHECK(sung_alone > 0);

    // Llega un copiloto: la cola del bot se vacía antes de su primera orden y el bot calla.
    auto copilot = std::make_unique<net::Copilot>();
    REQUIRE_MESSAGE(copilot->connect("127.0.0.1", host.port(), error), error);
    host.set_world("mundo", "coche", 1);
    REQUIRE(pump_until(host, *copilot, [&] { return host.copilot_connected(); }));
    session.pump(host, kStep0 + i, script_s(i));
    CHECK(session.copilot_present());
    CHECK_FALSE(session.bot_active());
    CHECK(session.queue().size() == 0);
    const int clears_arriving = count_kind(got, game::NoteOrderKind::ClearAll);
    CHECK(clears_arriving == 1);
    drive(2 * third);
    CHECK(got.size() == sung_alone + 1); // solo el vaciado: 0 órdenes del bot con copiloto
    CHECK(session.queue().size() == 0);

    // El copiloto se va: una sola orden de vaciar como mucho y nada con el ancla ya pasada.
    session.apply_person_order(
        game::corner_order(script_s(i) + 100.0, game::NoteGrade::G3, game::NoteSide::Left),
        kStep0 + i, script_s(i));
    REQUIRE(session.queue().size() == 1);
    copilot.reset(); // al destruirse se desconecta
    {
        const auto begin = std::chrono::steady_clock::now();
        while (host.copilot_connected() &&
               std::chrono::steady_clock::now() - begin < std::chrono::seconds(10)) {
            host.service();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE_FALSE(host.copilot_connected());
    }
    drive(n);
    session.flush_bot(kStep0 + n, script_s(n));
    CHECK(session.bot_active());
    CHECK(count_kind(got, game::NoteOrderKind::ClearAll) == 2);
    check_none_behind(got);
    CHECK(got.size() > sung_alone + 2);
    session.close();
}

namespace {

// Una visita de un copiloto: llega al primer tercio del guion y se va al segundo. `bot_on`: el
// bot estaba encendido al llegar; `off_while_present`: se apaga con F mientras el copiloto está.
// Devuelve todas las órdenes del bot, el índice de la primera tras irse (`first_after`) y el
// paso en que se fue. Repite el montaje de «a copilot silences the bot…» (que comprueba otras
// cosas, como los vaciados al llegar) porque aquí hace falta variarlo (bot apagado, apagado
// durante la visita) y mirar lo posterior.
struct Visit {
    std::vector<BotApplied> all;
    std::size_t first_after = 0;
    std::uint64_t left_at = 0;
    bool active_at_end = false;
};

Visit run_visit(bool bot_on, bool off_while_present) {
    Fixture f;
    net::Host host;
    std::string error;
    REQUIRE_MESSAGE(host.start(0, error), error);
    NotesSession session;
    Visit v;
    session.set_bot_trace(&v.all);
    f.start(session);
    session.set_bot_enabled(bot_on);
    const std::uint64_t n = script_steps(f.length());
    const std::uint64_t third = n / 3;
    std::uint64_t i = 0;
    const auto drive = [&](std::uint64_t until) {
        for (; i < until; ++i) {
            session.bot_step(kStep0 + i, script_s(i), kSpeed);
            if (i % 4 == 3) {
                host.service();
                session.pump(host, kStep0 + i, script_s(i));
            }
        }
    };
    drive(third);
    auto copilot = std::make_unique<net::Copilot>();
    REQUIRE_MESSAGE(copilot->connect("127.0.0.1", host.port(), error), error);
    host.set_world("mundo", "coche", 1);
    REQUIRE(pump_until(host, *copilot, [&] { return host.copilot_connected(); }));
    session.pump(host, kStep0 + i, script_s(i));
    REQUIRE(session.copilot_present());
    drive(2 * third);
    if (off_while_present) {
        session.set_bot_enabled(false); // F con el copiloto presente
    }
    copilot.reset();
    const auto begin = std::chrono::steady_clock::now();
    while (host.copilot_connected() &&
           std::chrono::steady_clock::now() - begin < std::chrono::seconds(10)) {
        host.service();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE_FALSE(host.copilot_connected());
    v.first_after = v.all.size();
    v.left_at = kStep0 + i;
    drive(n);
    session.flush_bot(kStep0 + n, script_s(n));
    v.active_at_end = session.bot_active();
    session.close();
    return v;
}

} // namespace

TEST_CASE("bot host: when the copilot leaves the bot sings the next note without pressing F") {
    const Fixture f;
    const std::vector<BotApplied> reference = reference_orders(f);
    const Visit v = run_visit(true, false);
    CHECK(v.active_at_end);
    // Tras irse: un vaciado como mucho y, a continuación, notas enteras del propio bot.
    bool first_sung = true;
    int sung = 0;
    int clears = 0;
    for (std::size_t k = v.first_after; k < v.all.size(); ++k) {
        const BotApplied& a = v.all[k];
        if (a.order.kind == game::NoteOrderKind::ClearAll) {
            ++clears;
            continue;
        }
        CHECK(a.step >= v.left_at);
        if (first_sung) {
            // La siguiente: entre el último paso al que llega el pump tras irse (+3) y esta orden
            // el bot no tenía ninguna nota que empezar (no se salta ninguna).
            for (const BotApplied& r : reference) {
                if (r.step > v.left_at + 3 && r.step < a.step) {
                    CHECK_FALSE((r.order.kind == game::NoteOrderKind::Corner ||
                                 r.order.kind == game::NoteOrderKind::Hazard));
                }
            }
            // Empieza en una nota (no en la mitad de la que cantaba) y no es una orden cualquiera:
            // el bot la habría mandado igual solo.
            CHECK((a.order.kind == game::NoteOrderKind::Corner ||
                   a.order.kind == game::NoteOrderKind::Hazard));
            first_sung = false;
        }
        bool in_reference = false;
        for (const BotApplied& r : reference) {
            in_reference = in_reference || (r.step == a.step && r.order == a.order);
        }
        CHECK(in_reference);
        ++sung;
    }
    CHECK(sung > 0);
    CHECK(clears <= 1);
}

TEST_CASE("bot host: a bot switched off by hand does not come back when the copilot leaves") {
    // Apagado antes de llegar el copiloto.
    const Visit before = run_visit(false, false);
    CHECK_FALSE(before.active_at_end);
    CHECK(before.all.empty());
    // Apagado con F mientras el copiloto estaba.
    const Visit during = run_visit(true, true);
    CHECK_FALSE(during.active_at_end);
    CHECK(during.all.size() == during.first_after);
}

TEST_CASE("bot host: the bot costs little per step (measured)") {
    for (const bool sierra : {false, true}) {
        Fixture f(sierra ? tests::sierra_stage_text() : tests::lazadas_stage_text());
        const auto t0 = std::chrono::steady_clock::now();
        NotesSession built;
        f.start(built);
        const double build_ms =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0)
                .count();
        built.set_bot_enabled(true);
        built.flush_bot(kStep0, script_s(0));
        const std::uint64_t n = script_steps(f.length());
        const auto t1 = std::chrono::steady_clock::now();
        for (std::uint64_t i = 0; i < n; ++i) {
            built.bot_step(kStep0 + i, script_s(i), kSpeed);
            if (i % 4 == 3) {
                built.flush_bot(kStep0 + i, script_s(i));
            }
        }
        const double per_step_ns =
            std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t1)
                .count() /
            static_cast<double>(n);
        const std::string name = sierra ? "sierra" : "lazadas";
        MESSAGE(name, ": construir el bot ", build_ms, " ms; bot_step ", per_step_ns,
                " ns por paso");
        CHECK(per_step_ns < 50000.0);
    }
}

} // namespace rally::platform
