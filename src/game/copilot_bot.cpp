#include "game/copilot_bot.h"

#include "sim/rmath.h"

#include <algorithm>
#include <cstddef>

namespace rally::game {

namespace {

// La traducción de la escala de sim a la del juego es la identidad: que no se descuadre.
static_assert(static_cast<int>(sim::ReferenceGrade::G1) == static_cast<int>(NoteGrade::G1));
static_assert(static_cast<int>(sim::ReferenceGrade::G2) == static_cast<int>(NoteGrade::G2));
static_assert(static_cast<int>(sim::ReferenceGrade::G3) == static_cast<int>(NoteGrade::G3));
static_assert(static_cast<int>(sim::ReferenceGrade::G4) == static_cast<int>(NoteGrade::G4));
static_assert(static_cast<int>(sim::ReferenceGrade::G5) == static_cast<int>(NoteGrade::G5));
static_assert(static_cast<int>(sim::ReferenceGrade::G6) == static_cast<int>(NoteGrade::G6));
static_assert(static_cast<int>(sim::ReferenceGrade::Hairpin) ==
              static_cast<int>(NoteGrade::Hairpin));

struct Zone {
    double s_start = 0.0;
    double s_end = 0.0;
    NoteMark mark = NoteMark::Jump;
};

// ¿Tapa el alzado la curva que empieza en `anchor`? Visual recta del ojo (a la altura de ojo
// sobre el eje) al punto mirado, desde cada distancia de la ventana; tapa si desde TODAS el
// alzado queda por encima en algún punto (revisión del plan: con «alguna» salían crestas de más).
// Las distancias que caen antes de s = 0 no cuentan; hace falta al menos una válida. `margin`:
// el menor margen (m) con que tapa (+) o se ve (−) entre las distancias, para el informe.
bool crest_hides(const sim::StageAxis& axis, double anchor, double* margin) {
    const double y_target = axis.pose(anchor).y + kBotTargetHeight;
    const int views = static_cast<int>((kBotViewTo - kBotViewFrom) / kBotViewStep + 0.5);
    int valid_views = 0;
    bool all_hide = true;
    double smallest = 1e9;
    for (int k = 0; k <= views; ++k) {
        const double d = kBotViewFrom + kBotViewStep * static_cast<double>(k);
        const double from = anchor - d;
        if (from < 0.0) {
            continue;
        }
        ++valid_views;
        const double y_eye = axis.pose(from).y + kBotEyeHeight;
        double worst = -1e9; // lo más por encima de la visual que queda el alzado
        const int points = static_cast<int>(d / kBotProfileStep);
        for (int j = 1; j < points; ++j) {
            const double s = from + kBotProfileStep * static_cast<double>(j);
            const double line = y_eye + (y_target - y_eye) * ((s - from) / d);
            worst = rmath::max(worst, axis.pose(s).y - line);
        }
        smallest = rmath::min(smallest, worst);
        if (!(worst > 0.0)) {
            all_hide = false;
        }
    }
    if (margin != nullptr) {
        *margin = valid_views > 0 ? smallest : -1e9;
    }
    return valid_views > 0 && all_hide;
}

void add_order(BotItem& item, const NoteOrder& order) {
    if (item.count < kBotMaxOrders) {
        item.orders[static_cast<std::size_t>(item.count)] = order;
        ++item.count;
    }
}

} // namespace

bool CopilotBot::crest_hides_curve(const sim::StageAxis& axis, double anchor, double& margin) {
    return crest_hides(axis, anchor, &margin);
}

int bot_distance_metres(double metres) {
    // s_start y s_end son sumas de longitudes: la resta puede quedar un ulp por debajo del valor
    // exacto, así que los límites llevan tolerancia (revisión del plan).
    constexpr double kEps = 1e-6;
    if (metres < kBotLinkBelowMetres - kEps) {
        return 0;
    }
    // rmath no tiene round: floor(x/10 + 0,5). Primero se redondea y luego se acota a 990.
    const int rounded = static_cast<int>(rmath::floor(metres / 10.0 + 0.5 + kEps)) * 10;
    return rounded > kMaxNoteDistanceM ? kMaxNoteDistanceM : rounded;
}

CopilotBot::CopilotBot(const sim::StageAxis& axis, const std::vector<DirectionChange>& changes,
                       const sim::ReferenceSpeedProfile& profile)
    : length_(axis.length()) {
    // Zonas de peligro del perfil: los saltos y, fuera de ellos, las rachas de muestras donde el
    // tope de cresta es lo que limita (el salto gana: nunca se cantan los dos en el mismo sitio).
    std::vector<Zone> zones;
    const std::vector<sim::ReferenceJump>& jumps = profile.jumps();
    for (const sim::ReferenceJump& j : jumps) {
        zones.push_back({j.s_start, j.s_end, NoteMark::Jump});
    }
    // Una muestra de cresta a un paso de rejilla o menos de un salto es del salto (el despegue
    // compara en estricto en reference_speed.cpp).
    auto in_jump = [&jumps, &profile](double s) {
        for (const sim::ReferenceJump& j : jumps) {
            if (s >= j.s_start - profile.step() && s <= j.s_end + profile.step()) {
                return true;
            }
        }
        return false;
    };
    bool run = false;
    double run_start = 0.0;
    double run_last = 0.0;
    for (std::size_t i = 0; i < profile.sample_count(); ++i) {
        const double s = profile.sample_s(i);
        const bool crest =
            profile.sample_active_limit(i) == sim::ReferenceLimit::Crest && !in_jump(s);
        if (crest && !run) {
            run = true;
            run_start = s;
        }
        if (crest) {
            run_last = s;
        }
        if (!crest && run) {
            zones.push_back({run_start, run_last + profile.step(), NoteMark::Crest});
            run = false;
        }
    }
    if (run) {
        zones.push_back({run_start, run_last + profile.step(), NoteMark::Crest});
    }

    plan_.reserve(changes.size() + zones.size());
    std::vector<bool> zone_used(zones.size(), false);
    for (std::size_t i = 0; i < changes.size(); ++i) {
        const DirectionChange& c = changes[i];
        BotItem item;
        item.anchor_s = c.s_start;
        item.change = static_cast<int>(i);
        const NoteGrade grade = static_cast<NoteGrade>(
            sim::reference_grade(profile.corner_speed(c.s_start, c.s_end).local_min, c.angle));
        add_order(item,
                  corner_order(c.s_start, grade, c.angle > 0.0 ? NoteSide::Right : NoteSide::Left));

        // Se cierra / se abre: el cociente de los giros de las dos mitades (misma longitud, así
        // que es el de la curvatura media). El rumbo es la integral continua de la curvatura.
        const double mid = 0.5 * (c.s_start + c.s_end);
        const double h0 = axis.pose(c.s_start).heading;
        const double turn_first = rmath::abs(axis.pose(mid).heading - h0);
        const double turn_second = rmath::abs(axis.pose(c.s_end).heading - axis.pose(mid).heading);
        if (turn_second >= kBotChangeRatio * turn_first) {
            add_order(item, mark_order(NoteMark::Tightens));
        } else if (turn_first >= kBotChangeRatio * turn_second) {
            add_order(item, mark_order(NoteMark::Opens));
        }

        // Peligros: la cresta que tapa la curva y las zonas del perfil que caen en ella.
        std::uint16_t marks = 0;
        if (crest_hides(axis, c.s_start, nullptr)) {
            add_order(item, mark_order(NoteMark::Crest));
            marks |= mark_bit(NoteMark::Crest);
        }
        for (std::size_t z = 0; z < zones.size(); ++z) {
            if (zone_used[z] || zones[z].s_end < c.s_start - kBotSlackBefore ||
                zones[z].s_start > c.s_end) {
                continue;
            }
            zone_used[z] = true;
            if ((marks & mark_bit(zones[z].mark)) == 0) {
                marks |= mark_bit(zones[z].mark);
                add_order(item, mark_order(zones[z].mark));
            }
        }

        if (i + 1 < changes.size()) {
            item.raw_distance_m = changes[i + 1].s_start - c.s_end;
            add_order(item,
                      distance_order(counter_distance(bot_distance_metres(item.raw_distance_m))));
        }
        plan_.push_back(item);
    }
    // Las zonas que no son de ninguna curva: peligro solo, al principio de la zona, sin distancia.
    for (std::size_t z = 0; z < zones.size(); ++z) {
        if (!zone_used[z]) {
            BotItem item;
            item.anchor_s = zones[z].s_start;
            item.corner = false;
            add_order(item, hazard_order(zones[z].s_start, zones[z].mark));
            plan_.push_back(item);
        }
    }
    std::stable_sort(plan_.begin(), plan_.end(),
                     [](const BotItem& a, const BotItem& b) { return a.anchor_s < b.anchor_s; });
}

void CopilotBot::reset() {
    item_ = 0;
    order_ = 0;
    has_last_ = false;
    last_step_ = 0;
}

bool CopilotBot::update(std::uint64_t step, double car_s, double speed, NoteOrder& out) {
    if (item_ >= plan_.size() || !(car_s <= length_)) {
        return false; // plan cantado, o después de la meta (o `s` no válida)
    }
    if (has_last_ && step >= last_step_ && step - last_step_ < kBotOrderGapSteps) {
        return false; // una persona no podría: la misma orden o la siguiente, demasiado pronto
    }
    const BotItem& item = plan_[item_];
    if (order_ == 0) {
        const double v = speed > 0.0 && (speed - speed) == 0.0 ? speed : 0.0;
        const double lead = rmath::max(kBotLeadMinMetres, kBotLeadSeconds * v);
        if (!(item.anchor_s - car_s <= lead)) {
            return false;
        }
    }
    out = item.orders[static_cast<std::size_t>(order_)];
    has_last_ = true;
    last_step_ = step;
    if (++order_ >= item.count) {
        ++item_;
        order_ = 0;
    }
    return true;
}

} // namespace rally::game
