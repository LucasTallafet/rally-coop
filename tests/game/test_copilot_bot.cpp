#include "game/actions.h"
#include "game/copilot_bot.h"
#include "game/direction_changes.h"
#include "game/notes.h"
#include "new_counter.h"
#include "sim/reference_speed.h"
#include "sim/rmath.h"
#include "sim/stage_axis.h"
#include "stage_driver.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

using namespace rally::game;
using rally::sim::ReferenceSpeedProfile;
using rally::sim::StageAxis;

namespace {

constexpr double kStepS = 1.0 / 240.0;
constexpr double kPi = 3.14159265358979323846;

// Un tramo con todo lo que necesita el bot.
struct Stage {
    StageAxis axis;
    std::vector<DirectionChange> changes;
    ReferenceSpeedProfile profile;
    explicit Stage(const std::string& text) {
        const rally::sim::StageParseResult r = StageAxis::parse(text, axis);
        INFO(r.error);
        REQUIRE(r.ok);
        changes = direction_changes(axis);
        profile = ReferenceSpeedProfile::build(axis);
    }
    CopilotBot bot() const { return CopilotBot(axis, changes, profile); }
};

const Stage& lazadas() {
    static const Stage s(rally::tests::lazadas_stage_text());
    return s;
}
const Stage& sierra() {
    static const Stage s(rally::tests::sierra_stage_text());
    return s;
}

struct Emitted {
    std::uint64_t step = 0;
    double car_s = 0.0;
    NoteOrder order;
    NoteApplied applied;
};

// Conduce el bot a velocidad constante desde `s0` hasta `s_end`, a 240 Hz, y aplica sus órdenes a
// una cola real. `first_step`: el número del primer paso.
std::vector<Emitted> drive(const Stage& st, CopilotBot& bot, NoteQueue& queue, double s0,
                           double speed, double s_end, std::uint64_t first_step = 0) {
    std::vector<Emitted> out;
    queue.reset(st.axis.length());
    double s = s0;
    std::uint64_t step = first_step;
    NoteOrder order;
    while (s <= s_end) {
        if (bot.update(step, s, speed, order)) {
            Emitted e;
            e.step = step;
            e.car_s = s;
            e.order = order;
            e.applied = queue.apply(order, s);
            out.push_back(e);
        }
        s += speed * kStepS;
        ++step;
    }
    return out;
}

std::vector<Emitted> corners(const std::vector<Emitted>& all) {
    std::vector<Emitted> c;
    for (const Emitted& e : all) {
        if (e.order.kind == NoteOrderKind::Corner || e.order.kind == NoteOrderKind::Hazard) {
            c.push_back(e);
        }
    }
    return c;
}

std::string plan_text(const BotItem& item) {
    NoteQueue q;
    q.reset(100000.0);
    for (int i = 0; i < item.count; ++i) {
        q.apply(item.orders[static_cast<std::size_t>(i)], 0.0);
    }
    return q.has_last() ? note_text(q.last()) : std::string();
}

NoteGrade expected_grade(const Stage& st, std::size_t i) {
    const DirectionChange& c = st.changes[i];
    return static_cast<NoteGrade>(rally::sim::reference_grade(
        st.profile.corner_speed(c.s_start, c.s_end).local_min, c.angle));
}

bool has_mark(const BotItem& item, NoteMark mark) {
    for (int i = 0; i < item.count; ++i) {
        const NoteOrder& o = item.orders[static_cast<std::size_t>(i)];
        if (o.kind == NoteOrderKind::Mark && o.mark == mark) {
            return true;
        }
    }
    return false;
}

std::size_t first_change_after(const Stage& st, double s) {
    for (std::size_t i = 0; i < st.changes.size(); ++i) {
        if (st.changes[i].s_start > s) {
            return i;
        }
    }
    return st.changes.size();
}

const BotItem* item_of_change(const CopilotBot& bot, std::size_t change) {
    for (const BotItem& it : bot.plan()) {
        if (it.corner && it.change == static_cast<int>(change)) {
            return &it;
        }
    }
    return nullptr;
}

// Cociente de los giros de las dos mitades de un cambio (la segunda entre la primera).
double half_ratio(const Stage& st, const DirectionChange& c) {
    const double mid = 0.5 * (c.s_start + c.s_end);
    const double a = std::abs(st.axis.pose(mid).heading - st.axis.pose(c.s_start).heading);
    const double b = std::abs(st.axis.pose(c.s_end).heading - st.axis.pose(mid).heading);
    return b / a;
}

} // namespace

TEST_CASE("copilot bot: lazadas table, grade side distance and 5 s lead") {
    const Stage& st = lazadas();
    CopilotBot bot = st.bot();
    NoteQueue queue;
    const std::vector<Emitted> all = drive(st, bot, queue, -20.0, 20.0, 1100.0);
    const std::vector<Emitted> cs = corners(all);
    REQUIRE(cs.size() == 6);
    REQUIRE(queue.size() == 6);
    const char* dist[6] = {"140", "y", "80", "70", "50", ""};
    const char* side[6] = {"derecha", "izquierda", "derecha", "derecha", "izquierda", "derecha"};
    std::string table;
    for (std::size_t i = 0; i < 6; ++i) {
        INFO("cambio ", i + 1);
        CHECK(bot.plan()[i].count <= 2);
        const Note& n = queue.at(static_cast<int>(i));
        CHECK(n.grade == expected_grade(st, i));
        CHECK(n.marks == 0);
        CHECK(n.s == doctest::Approx(st.changes[i].s_start));
        CHECK(distance_text(n.distance) == dist[i]);
        CHECK(note_call_text(n).find(side[i]) != std::string::npos);
        if (i == 3 || i == 4) {
            CHECK(n.grade == NoteGrade::Hairpin);
        }
        // A 5 s de su ancla, con un paso de margen y sin retraso por la separación.
        const double ahead = n.s - cs[i].car_s;
        CHECK(ahead <= 100.0 + 1e-9);
        CHECK(ahead >= 100.0 - 20.0 * kStepS - 1e-9);
        table += note_text(n) + " (ancla " + std::to_string(n.s) + ") | ";
    }
    for (const Emitted& e : all) {
        CHECK(e.applied.result == NoteResult::Applied);
    }
    MESSAGE("lazadas: ", table);
}

TEST_CASE("copilot bot: at 150 kmh no note is sung closer than 60 m") {
    for (const Stage* st : {&lazadas(), &sierra()}) {
        CopilotBot bot = st->bot();
        NoteQueue queue;
        const double v = 150.0 / 3.6;
        const std::vector<Emitted> all = drive(*st, bot, queue, -120.0, v, st->axis.length());
        const std::vector<Emitted> cs = corners(all);
        REQUIRE(cs.size() == bot.plan().size());
        std::int64_t max_late = 0;
        const double lead = std::max(60.0, 5.0 * v);
        for (const Emitted& e : cs) {
            CHECK(e.order.s - e.car_s >= 60.0);
            const auto late =
                static_cast<std::int64_t>((lead - (e.order.s - e.car_s)) / (v * kStepS));
            max_late = std::max(max_late, late);
        }
        MESSAGE(st->axis.name(), ": mayor retraso de una nota a 150 km/h: ", max_late, " pasos");
        // Informe, sin umbral: órdenes del bot que salen «ya pasada» (marca o distancia sobre una
        // nota que el coche ya ha pasado).
        int passed = 0;
        for (const Emitted& e : all) {
            passed += e.applied.result == NoteResult::Passed ? 1 : 0;
        }
        MESSAGE(st->axis.name(), ": ordenes del bot en ya pasada a 150 km/h: ", passed, " de ",
                all.size());
    }
}

TEST_CASE("copilot bot: moving back or a one step jump forward repeats nothing") {
    const Stage& st = lazadas();
    for (const bool forward : {false, true}) {
        CopilotBot bot = st.bot();
        NoteQueue queue;
        queue.reset(st.axis.length());
        NoteOrder order;
        std::uint64_t step = 0;
        double s = -20.0;
        const double v = 20.0;
        int early = 0;
        bool jumped = false;
        while (s <= 1100.0) {
            double at = s;
            if (!forward && !jumped && s >= 300.0) {
                s = 0.0; // se recoloca por detrás
                at = s;
                jumped = true;
            }
            if (forward && !jumped && s >= 200.0) {
                at = 700.0; // un solo paso por delante
                jumped = true;
            }
            if (bot.update(step, at, v, order)) {
                if (forward && at == 700.0) {
                    ++early;
                }
                queue.apply(order, at);
            }
            s += v * kStepS;
            ++step;
        }
        const std::size_t expected = bot.plan().size();
        CHECK(static_cast<std::size_t>(queue.size()) == expected);
        for (int i = 0; i < queue.size(); ++i) {
            for (int j = i + 1; j < queue.size(); ++j) {
                CHECK(queue.at(i).s != queue.at(j).s);
            }
        }
        const std::string what = forward ? "salto adelante de un paso: " : "recolocar atrás: ";
        MESSAGE(what, early, " notas salen antes de tiempo; en la cola ", queue.size(), " de ",
                expected);
    }
}

TEST_CASE("copilot bot: deterministic, copy mid-pass and shifted step numbers") {
    const Stage& st = lazadas();
    CopilotBot a = st.bot();
    CopilotBot b = st.bot();
    CopilotBot c = st.bot();
    NoteQueue qa;
    NoteQueue qb;
    NoteQueue qc;
    const std::vector<Emitted> ra = drive(st, a, qa, -20.0, 20.0, 1100.0);
    const std::vector<Emitted> rb = drive(st, b, qb, -20.0, 20.0, 1100.0);
    const std::vector<Emitted> rc = drive(st, c, qc, -20.0, 20.0, 1100.0, 1000000);
    REQUIRE(ra.size() == rb.size());
    REQUIRE(ra.size() == rc.size());
    for (std::size_t i = 0; i < ra.size(); ++i) {
        CHECK(ra[i].step == rb[i].step);
        CHECK(ra[i].order == rb[i].order);
        CHECK(ra[i].step + 1000000 == rc[i].step);
        CHECK(ra[i].order == rc[i].order);
    }
    // Copia a media pasada.
    CopilotBot x = st.bot();
    NoteOrder ox;
    NoteOrder oy;
    std::uint64_t step = 0;
    double s = -20.0;
    for (; s < 380.0; s += 20.0 * kStepS, ++step) {
        x.update(step, s, 20.0, ox);
    }
    CopilotBot y = x;
    int emitted = 0;
    for (; s < 1100.0; s += 20.0 * kStepS, ++step) {
        const bool bx = x.update(step, s, 20.0, ox);
        const bool by = y.update(step, s, 20.0, oy);
        REQUIRE(bx == by);
        if (bx) {
            CHECK(ox == oy);
            ++emitted;
        }
    }
    CHECK(emitted > 0);
}

TEST_CASE("copilot bot: sierra marks, hairpins, crests and the jump") {
    const Stage& st = sierra();
    const CopilotBot bot = st.bot();
    int tighten = 0;
    int open = 0;
    int crest_marks = 0;
    int hazards = 0;
    int jump_hazards = 0;
    int hairpins = 0;
    int grade_count[8] = {};
    std::string table;
    for (const BotItem& it : bot.plan()) {
        if (!it.corner) {
            ++hazards;
            const NoteOrder& o = it.orders[0];
            CHECK(o.kind == NoteOrderKind::Hazard);
            CHECK(o.mark != NoteMark::Crest);
            if (o.mark == NoteMark::Jump) {
                ++jump_hazards;
                bool in_zone = false;
                for (const rally::sim::ReferenceJump& j : st.profile.jumps()) {
                    in_zone = in_zone || (o.s >= j.s_start - 1e-9 && o.s <= j.s_end &&
                                          j.s_start <= 2975.0 && 2975.0 <= j.s_end);
                }
                CHECK(in_zone);
            }
            table += "[peligro " + std::to_string(o.s) + "] ";
            continue;
        }
        const std::size_t ci = static_cast<std::size_t>(it.change);
        const DirectionChange& c = st.changes[ci];
        CHECK(it.orders[0].grade == expected_grade(st, ci));
        ++grade_count[static_cast<int>(it.orders[0].grade)];
        if (std::abs(c.angle) >= 135.0 * kPi / 180.0) {
            ++hairpins;
            CHECK(it.orders[0].grade == NoteGrade::Hairpin);
        }
        if (has_mark(it, NoteMark::Tightens)) {
            ++tighten;
            CHECK(((c.s_start >= 738 && c.s_start <= 1101) ||
                   (c.s_start >= 3035 && c.s_start <= 3737)));
        }
        if (has_mark(it, NoteMark::Opens)) {
            ++open;
            CHECK((c.s_start >= 1700 && c.s_start <= 1828));
        }
        crest_marks += has_mark(it, NoteMark::Crest) ? 1 : 0;
        table += plan_text(it) + " @" + std::to_string(it.anchor_s) + " | ";
    }
    CHECK(tighten == 2);
    CHECK(open == 1);
    CHECK(hairpins == 3);
    CHECK(crest_marks == 3);
    CHECK(jump_hazards == 1);
    for (const double pvi : {690.0, 1605.0, 2145.0}) {
        const std::size_t ci = first_change_after(st, pvi);
        REQUIRE(ci < st.changes.size());
        const BotItem* it = item_of_change(bot, ci);
        REQUIRE(it != nullptr);
        INFO("cresta de ", pvi);
        CHECK(has_mark(*it, NoteMark::Crest));
        double margin = 0.0;
        CopilotBot::crest_hides_curve(st.axis, st.changes[ci].s_start, margin);
        MESSAGE("cresta ", pvi, ": curva en ", st.changes[ci].s_start, ", margen ", margin, " m");
    }
    MESSAGE("sierra: ", table);
    MESSAGE("sierra: grados 1..6 y H: ", grade_count[1], " ", grade_count[2], " ", grade_count[3],
            " ", grade_count[4], " ", grade_count[5], " ", grade_count[6], " ", grade_count[7],
            "; peligros solos ", hazards);
    double max_unmarked = 0.0;
    double min_marked = 1e9;
    for (const Stage* s : {&lazadas(), &sierra()}) {
        const CopilotBot b = s->bot();
        for (std::size_t i = 0; i < s->changes.size(); ++i) {
            const BotItem* it = item_of_change(b, i);
            REQUIRE(it != nullptr);
            const double r = half_ratio(*s, s->changes[i]);
            const double w = std::max(r, 1.0 / r);
            if (has_mark(*it, NoteMark::Tightens) || has_mark(*it, NoteMark::Opens)) {
                min_marked = std::min(min_marked, w);
            } else {
                max_unmarked = std::max(max_unmarked, w);
            }
        }
    }
    MESSAGE("cociente de giros: mayor sin marca ", max_unmarked, ", menor con marca ", min_marked);
    CHECK(max_unmarked < kBotChangeRatio);
    CHECK(min_marked >= kBotChangeRatio);
}

TEST_CASE("copilot bot: lazadas has no tighten open crest or jump marks") {
    const CopilotBot bot = lazadas().bot();
    for (const BotItem& it : bot.plan()) {
        CHECK(it.corner);
        CHECK_FALSE(has_mark(it, NoteMark::Tightens));
        CHECK_FALSE(has_mark(it, NoteMark::Opens));
        CHECK_FALSE(has_mark(it, NoteMark::Crest));
        CHECK_FALSE(has_mark(it, NoteMark::Jump));
    }
    for (const std::size_t i : {std::size_t{1}, std::size_t{5}}) {
        double margin = 0.0;
        CopilotBot::crest_hides_curve(lazadas().axis, lazadas().changes[i].s_start, margin);
        MESSAGE("lazadas cambio ", i + 1, ": margen de la cresta ", margin, " m");
    }
}

TEST_CASE("copilot bot: side in world coordinates") {
    const Stage& st = lazadas();
    const CopilotBot bot = st.bot();
    for (std::size_t i = 0; i < 2; ++i) {
        const DirectionChange& c = st.changes[i];
        const rally::sim::StagePose p0 = st.axis.pose(c.s_start);
        const rally::sim::StagePose p1 = st.axis.pose(c.s_end);
        // Derecho del rumbo h: (cos h, sin h) en (x, z); rumbo 0 hacia -z (stage_axis.h).
        const double dot =
            (p1.x - p0.x) * rmath::cos(p0.heading) + (p1.z - p0.z) * rmath::sin(p0.heading);
        const NoteSide expected = dot > 0.0 ? NoteSide::Right : NoteSide::Left;
        CHECK(bot.plan()[i].orders[0].side == expected);
        CHECK(bot.plan()[i].orders[0].side == (i == 0 ? NoteSide::Right : NoteSide::Left));
    }
}

TEST_CASE("copilot bot: distance against real_distance_after and the rounding limits") {
    for (const Stage* st : {&lazadas(), &sierra()}) {
        const CopilotBot bot = st->bot();
        for (const BotItem& it : bot.plan()) {
            if (!it.corner) {
                continue;
            }
            double metres = -1.0;
            if (real_distance_after(st->changes, it.anchor_s, metres)) {
                CHECK(it.raw_distance_m == doctest::Approx(metres).epsilon(1e-12));
                REQUIRE(it.count >= 2);
                const NoteOrder& d = it.orders[static_cast<std::size_t>(it.count - 1)];
                CHECK(d.kind == NoteOrderKind::Distance);
                CHECK(d.distance.metres == bot_distance_metres(metres));
                CHECK(valid(d));
            } else {
                CHECK(it.raw_distance_m < 0.0);
            }
        }
    }
    CHECK(bot_distance_metres(19.999999999999) == 20);
    CHECK(bot_distance_metres(20.0) == 20);
    CHECK(bot_distance_metres(19.0) == 0);
    CHECK(bot_distance_metres(15.0) == 0);
    CHECK(bot_distance_metres(44.999999999999) == 50);
    CHECK(bot_distance_metres(45.0) == 50);
    CHECK(bot_distance_metres(994.9) == 990);
    CHECK(bot_distance_metres(995.0) == 990);
    CHECK(bot_distance_metres(5000.0) == 990);
}

TEST_CASE("copilot bot: at most one order every 0.4 s, like the dial gesture of a person") {
    // Lo que significa kBotOrderGapSteps, medido en segundos y no en la cifra: conduciendo sierra
    // entera paso a paso a 20 m/s (el bot canta curvas, marcas y distancias seguidas), ningún par
    // de órdenes seguidas está a menos de 0,4 s, y el límite llega a actuar: hay al menos un par
    // justo a ese hueco (sin esto, el test pasaría aunque el limitador no actuara nunca). Y el
    // hueco declarado son esos 0,4 s, ni uno más.
    const Stage& st = sierra();
    CopilotBot bot = st.bot();
    NoteQueue q;
    const std::vector<Emitted> all = drive(st, bot, q, 0.0, 20.0, st.axis.length());
    REQUIRE(all.size() > 20);
    const double gap_s = 0.4; // el gesto de un dial (copilot_bot.h)
    bool binds = false;
    for (std::size_t i = 1; i < all.size(); ++i) {
        const std::uint64_t steps = all[i].step - all[i - 1].step;
        CHECK(static_cast<double>(steps) / kStepsPerSecond >= gap_s);
        binds = binds || steps == kBotOrderGapSteps;
    }
    CHECK(binds);
    CHECK(kBotOrderGapSteps == static_cast<std::uint64_t>(ms_to_steps(400)));
}

TEST_CASE("copilot bot: regimes") {
    const Stage& st = lazadas();
    NoteOrder o;
    // Parado en la salida: manda el mínimo de 60 m; la nota 1 (ancla 100) sale en s = 40.
    for (const double v : {0.0, 10.0, 12.0, -50.0, std::numeric_limits<double>::quiet_NaN()}) {
        CopilotBot bot = st.bot();
        CHECK_FALSE(bot.update(0, 39.9, v, o));
        CHECK(bot.update(1, 40.0, v, o));
        CHECK(o.kind == NoteOrderKind::Corner);
    }
    {
        CopilotBot bot = st.bot(); // crucero a 20 m/s: 5 s = 100 m
        CHECK_FALSE(bot.update(0, -0.1, 20.0, o));
        CHECK(bot.update(1, 0.0, 20.0, o));
    }
    {
        CopilotBot bot = st.bot(); // NaN en la `s`
        CHECK_FALSE(bot.update(0, std::numeric_limits<double>::quiet_NaN(), 20.0, o));
    }
    {
        CopilotBot bot = st.bot(); // el mismo paso: una orden como mucho; la siguiente a los 96
        CHECK(bot.update(1000, 50.0, 0.0, o));
        CHECK_FALSE(bot.update(1000, 50.0, 0.0, o));
        CHECK_FALSE(bot.update(1000 + kBotOrderGapSteps - 1, 50.0, 0.0, o));
        CHECK(bot.update(1000 + kBotOrderGapSteps, 50.0, 0.0, o));
        CHECK(o.kind == NoteOrderKind::Distance);
    }
    {
        // Después de la meta: nada. Y con todo cantado, nada.
        CopilotBot bot = st.bot();
        CHECK_FALSE(bot.update(0, st.axis.length() + 1.0, 20.0, o));
        NoteQueue q;
        drive(st, bot, q, -20.0, 20.0, 1100.0);
        CHECK(bot.started() == bot.plan().size());
        CHECK_FALSE(bot.update(10000000, 1100.0, 20.0, o));
        // Mundo nuevo: reset() canta otra vez lo mismo.
        bot.reset();
        NoteQueue q2;
        const std::vector<Emitted> again = drive(st, bot, q2, -20.0, 20.0, 1100.0);
        CopilotBot fresh = st.bot();
        NoteQueue q3;
        const std::vector<Emitted> ref = drive(st, fresh, q3, -20.0, 20.0, 1100.0);
        REQUIRE(again.size() == ref.size());
        for (std::size_t i = 0; i < ref.size(); ++i) {
            CHECK(again[i].order == ref[i].order);
        }
    }
}

TEST_CASE("copilot bot: update allocates nothing") {
    const Stage& st = sierra();
    CopilotBot bot = st.bot();
    NoteQueue queue;
    queue.reset(st.axis.length());
    const std::uint64_t before = rally::tests::global_new_count();
    NoteOrder order;
    std::uint64_t step = 0;
    for (double s = -20.0; s < st.axis.length(); s += 20.0 * kStepS, ++step) {
        if (bot.update(step, s, 20.0, order)) {
            queue.apply(order, s);
        }
    }
    CHECK(rally::tests::global_new_count() == before);
    CHECK(queue.size() > 0);
}

TEST_CASE("copilot bot: build and call cost") {
    const std::string big = rally::tests::synthetic_stage_30km();
    const struct {
        const char* name;
        const std::string* text;
    } cases[] = {{"lazadas", &rally::tests::lazadas_stage_text()},
                 {"sierra", &rally::tests::sierra_stage_text()},
                 {"sintético 30 km", &big}};
    for (const auto& c : cases) {
        const Stage st(*c.text);
        const auto t0 = std::chrono::steady_clock::now(); // test: el reloj solo mide el coste
        CopilotBot bot = st.bot();
        const auto t1 = std::chrono::steady_clock::now();
        NoteOrder o;
        constexpr int kCalls = 1000000;
        int n = 0;
        const auto t2 = std::chrono::steady_clock::now();
        for (int i = 0; i < kCalls; ++i) {
            n += bot.update(static_cast<std::uint64_t>(i), -1000.0, 20.0, o) ? 1 : 0;
        }
        const auto t3 = std::chrono::steady_clock::now();
        CHECK(n == 0);
        MESSAGE(std::string(c.name), ": ", bot.plan().size(), " notas; construcción ",
                std::chrono::duration<double, std::milli>(t1 - t0).count(), " ms; llamada ",
                std::chrono::duration<double, std::nano>(t3 - t2).count() / kCalls, " ns");
    }
}
