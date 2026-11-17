#include "sim/reference_speed.h"

#include "sim/check.h"
#include "sim/fnv1a.h"
#include "sim/rmath.h"
#include "sim/stage_track.h"

namespace rally::sim {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kHairpinMinAngle = 135.0 * kPi / 180.0;

// Lo que pide la geometría en una s: v_lim² = g / demand (si demand > 0) y el uso de la
// adherencia a v, u = v²·demand / g. demand = |κ|/f + κ_v (con f = (μ + tan θ)/(1 − μ·tan θ)).
struct LocalDemand {
    double lateral = 0.0; // |κ| / f (1/m): 0 en recta o con un peralte que lo sostiene todo
    double crest = 0.0;   // κ_v = max(0, −y'') (1/m)
    bool blocked = false; // μ + tan θ ≤ 0 con curva: no se puede girar (v_lim = min_speed)
};

LocalDemand local_demand(const StageAxis& axis, double s, const ReferenceCar& car) {
    LocalDemand d;
    if (s < 0.0 || s > axis.length()) {
        return d; // prolongaciones: rectas y llanas
    }
    const StagePose p = axis.pose(s);
    const double k = rmath::abs(p.curvature);
    d.crest = rmath::max(0.0, -p.vertical_curvature);
    if (k > 0.0) {
        const double sign = p.curvature > 0.0 ? 1.0 : -1.0;
        const double tan_theta = -p.bank * sign; // > 0: peralte a favor
        const double num = car.mu + tan_theta;
        const double den = 1.0 - car.mu * tan_theta;
        if (den <= 0.0) {
            d.lateral = 0.0; // el peralte sostiene cualquier velocidad
        } else if (num <= 0.0) {
            d.blocked = true;
        } else {
            d.lateral = k * den / num; // |κ| / f
        }
    }
    return d;
}

double demand_of(const LocalDemand& d, bool with_crest) {
    return d.lateral + (with_crest ? d.crest : 0.0);
}

// v_lim de una demanda, acotada a [min_speed, top_speed].
double limit_of(const LocalDemand& d, bool with_crest, const ReferenceCar& car) {
    if (d.blocked) {
        return car.min_speed;
    }
    const double demand = demand_of(d, with_crest);
    if (!(demand > 0.0)) {
        return car.top_speed;
    }
    const double v = rmath::sqrt(car.gravity / demand);
    return rmath::clamp(v, car.min_speed, car.top_speed);
}

// √(1 − u²): lo que deja la elipse de adherencia para acelerar o frenar a v.
double ellipse_factor(const LocalDemand& d, bool with_crest, double v, const ReferenceCar& car) {
    if (d.blocked) {
        return 0.0;
    }
    const double u = rmath::min(1.0, v * v * demand_of(d, with_crest) / car.gravity);
    return rmath::sqrt(rmath::max(0.0, 1.0 - u * u));
}

// Las dos pasadas sobre la rejilla: v = min(delante, atrás). `forward`/`backward` salen para
// clasificar el límite.
void run_passes(const std::vector<LocalDemand>& demand, const std::vector<double>& local,
                bool with_crest, double s_begin, double step, const ReferenceCar& car,
                std::vector<double>& forward, std::vector<double>& backward,
                std::vector<double>& out) {
    const std::size_t n = local.size();
    forward.assign(n, 0.0);
    backward.assign(n, 0.0);
    out.assign(n, 0.0);
    for (std::size_t i = 0; i + 1 < n; ++i) {
        const double s_next = s_begin + step * static_cast<double>(i + 1);
        if (s_next <= car.start_s) {
            continue; // parado hasta la salida
        }
        const double s_here = s_begin + step * static_cast<double>(i);
        const double v = s_here <= car.start_s ? 0.0 : forward[i];
        const double a = car.accel_at(v) * ellipse_factor(demand[i], with_crest, v, car);
        // Si la salida cae entre dos muestras, se acelera solo desde ella.
        const double ds = s_here < car.start_s ? s_next - car.start_s : step;
        forward[i + 1] = rmath::min(local[i + 1], rmath::sqrt(v * v + 2.0 * a * ds));
    }
    backward[n - 1] = 0.0; // parado al final de la frenada tras la meta
    for (std::size_t i = n - 1; i > 0; --i) {
        const double v = backward[i];
        const double b = car.brake * ellipse_factor(demand[i], with_crest, v, car);
        backward[i - 1] = rmath::min(local[i - 1], rmath::sqrt(v * v + 2.0 * b * step));
    }
    for (std::size_t i = 0; i < n; ++i) {
        out[i] = rmath::min(forward[i], backward[i]);
    }
}

} // namespace

double ReferenceCar::accel_at(double v) const {
    return accel * rmath::max(0.0, 1.0 - v / top_speed);
}

ReferenceSpeedProfile ReferenceSpeedProfile::build(const StageAxis& axis, const ReferenceCar& car) {
    constexpr double step = kReferenceStep;
    RALLY_CHECK(car.start_s < 0.0 && car.start_s >= -kStageEntryLength,
                "ReferenceSpeedProfile::build: la salida tiene que quedar en la entrada (s < 0)");
    ReferenceSpeedProfile p;
    p.step_ = step;
    p.s_begin_ = -kStageEntryLength;
    p.length_ = axis.length();
    const double s_end = axis.length() + kStageRunoffLength;
    const std::size_t intervals =
        static_cast<std::size_t>(rmath::ceil((s_end - p.s_begin_) / step));
    const std::size_t n = intervals + 1;

    std::vector<LocalDemand> demand(n);
    std::vector<double> local_free(n);
    p.local_.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
        const double s = p.sample_s(i);
        demand[i] = local_demand(axis, s, car);
        p.local_[i] = limit_of(demand[i], true, car);
        local_free[i] = limit_of(demand[i], false, car);
    }

    std::vector<double> forward;
    std::vector<double> backward;
    std::vector<double> free_speed;
    run_passes(demand, local_free, false, p.s_begin_, step, car, forward, backward, free_speed);
    run_passes(demand, p.local_, true, p.s_begin_, step, car, forward, backward, p.speed_);

    p.limit_.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
        ReferenceLimit kind;
        if (p.sample_s(i) <= car.start_s) {
            kind = ReferenceLimit::Start;
        } else if (p.speed_[i] == p.local_[i] && p.local_[i] < car.top_speed) {
            if (!demand[i].blocked && demand[i].crest >= demand[i].lateral) {
                kind = ReferenceLimit::Crest;
            } else {
                kind = ReferenceLimit::Lateral;
            }
        } else if (forward[i] <= backward[i]) {
            kind = ReferenceLimit::Accelerating;
        } else {
            kind = ReferenceLimit::Braking;
        }
        p.limit_[i] = kind;
    }

    // Los límites en los cambios de fórmula del eje (el pico de una curva de solo clotoides puede
    // caer entre dos muestras).
    for (const double s : axis.breaks()) {
        p.breaks_.push_back(BreakLimit{s, limit_of(local_demand(axis, s, car), true, car)});
    }

    // Saltos: donde, sin el término de cresta, el perfil despegaría.
    for (std::size_t i = 0; i < n; ++i) {
        const double kv = demand[i].crest;
        const bool lifts = kv > 0.0 && free_speed[i] * free_speed[i] * kv > car.gravity;
        if (!lifts) {
            continue;
        }
        const double s = p.sample_s(i);
        const bool extends =
            !p.jumps_.empty() && i > 0 && p.jumps_.back().s_end == p.sample_s(i - 1);
        if (!extends) {
            p.jumps_.push_back(ReferenceJump{s, s, kv, p.speed_[i], free_speed[i]});
            continue;
        }
        ReferenceJump& j = p.jumps_.back();
        j.s_end = s;
        j.vertical_curvature = rmath::max(j.vertical_curvature, kv);
        j.speed = rmath::min(j.speed, p.speed_[i]);
        j.speed_free = rmath::max(j.speed_free, free_speed[i]);
    }

    // Tiempo de referencia de 0 a L: en cada intervalo (recortado a [0, L]), ds / v media.
    double time = 0.0;
    for (std::size_t i = 0; i + 1 < n; ++i) {
        const double a = rmath::max(p.sample_s(i), 0.0);
        const double b = rmath::min(p.sample_s(i + 1), p.length_);
        if (!(b > a)) {
            continue;
        }
        const double sum = p.speed(a) + p.speed(b);
        RALLY_CHECK(sum > 0.0, "ReferenceSpeedProfile::build: v_ref = 0 dentro del tramo");
        time += 2.0 * (b - a) / sum;
    }
    p.time_ = time;
    return p;
}

void ReferenceSpeedProfile::locate(double s, std::size_t& i, double& frac) const {
    const std::size_t last = speed_.size() - 1;
    if (!(s > s_begin_)) {
        i = 0;
        frac = 0.0;
        return;
    }
    const double x = (s - s_begin_) / step_;
    if (x >= static_cast<double>(last)) {
        i = last;
        frac = 0.0;
        return;
    }
    const double cell = rmath::floor(x);
    i = static_cast<std::size_t>(cell);
    frac = x - cell;
}

double ReferenceSpeedProfile::speed(double s) const {
    std::size_t i = 0;
    double frac = 0.0;
    locate(s, i, frac);
    if (frac == 0.0) {
        return speed_[i];
    }
    return speed_[i] + (speed_[i + 1] - speed_[i]) * frac;
}

double ReferenceSpeedProfile::local_limit(double s) const {
    std::size_t i = 0;
    double frac = 0.0;
    locate(s, i, frac);
    if (frac == 0.0) {
        return local_[i];
    }
    return local_[i] + (local_[i + 1] - local_[i]) * frac;
}

ReferenceLimit ReferenceSpeedProfile::active_limit(double s) const {
    std::size_t i = 0;
    double frac = 0.0;
    locate(s, i, frac);
    return limit_[i];
}

ReferenceCornerSpeed ReferenceSpeedProfile::corner_speed(double s_start, double s_end) const {
    ReferenceCornerSpeed out;
    // Los extremos, interpolados (un cambio más corto que el paso no queda sin muestras).
    out.local_min = local_limit(s_start);
    out.local_min_s = s_start;
    out.profile_min = speed(s_start);
    out.profile_min_s = s_start;
    const auto take = [](double v, double s, double& best, double& best_s) {
        if (v < best || (v == best && s < best_s)) {
            best = v;
            best_s = s;
        }
    };
    take(local_limit(s_end), s_end, out.local_min, out.local_min_s);
    take(speed(s_end), s_end, out.profile_min, out.profile_min_s);
    std::size_t first = 0;
    double frac = 0.0;
    locate(s_start, first, frac);
    for (std::size_t i = first; i < speed_.size(); ++i) {
        const double s = sample_s(i);
        if (s < s_start) {
            continue;
        }
        if (s > s_end) {
            break;
        }
        take(local_[i], s, out.local_min, out.local_min_s);
        take(speed_[i], s, out.profile_min, out.profile_min_s);
    }
    for (const BreakLimit& b : breaks_) {
        if (b.s >= s_start && b.s <= s_end) {
            take(b.local, b.s, out.local_min, out.local_min_s);
        }
    }
    return out;
}

std::uint64_t ReferenceSpeedProfile::hash() const {
    Fnv1a64 h;
    h.add_u64(speed_.size());
    h.add_f64(s_begin_);
    h.add_f64(step_);
    h.add_f64(length_);
    for (std::size_t i = 0; i < speed_.size(); ++i) {
        h.add_f64(speed_[i]);
        h.add_f64(local_[i]);
        h.add_byte(static_cast<std::uint8_t>(limit_[i]));
    }
    h.add_u64(breaks_.size());
    for (const BreakLimit& b : breaks_) {
        h.add_f64(b.s);
        h.add_f64(b.local);
    }
    h.add_f64(time_);
    h.add_u64(jumps_.size());
    for (const ReferenceJump& j : jumps_) {
        h.add_f64(j.s_start);
        h.add_f64(j.s_end);
        h.add_f64(j.vertical_curvature);
        h.add_f64(j.speed);
        h.add_f64(j.speed_free);
    }
    return h.value();
}

ReferenceGrade reference_grade(double speed, double angle) {
    if (rmath::abs(angle) >= kHairpinMinAngle && speed < 45.0 / 3.6) {
        return ReferenceGrade::Hairpin;
    }
    if (speed >= 130.0 / 3.6) {
        return ReferenceGrade::G6;
    }
    if (speed >= 105.0 / 3.6) {
        return ReferenceGrade::G5;
    }
    if (speed >= 85.0 / 3.6) {
        return ReferenceGrade::G4;
    }
    if (speed >= 65.0 / 3.6) {
        return ReferenceGrade::G3;
    }
    if (speed >= 45.0 / 3.6) {
        return ReferenceGrade::G2;
    }
    return ReferenceGrade::G1;
}

} // namespace rally::sim
