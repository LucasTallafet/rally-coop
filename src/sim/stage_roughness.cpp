#include "sim/stage_roughness.h"

#include "sim/check.h"
#include "sim/fnv1a.h"
#include "sim/pcg32.h"
#include "sim/rmath.h"
#include "sim/stage_ground.h"
#include "sim/stage_track.h"

#include <algorithm>

namespace rally::sim {

namespace {

constexpr double kTwoPi = 6.283185307179586;

// Uniforme en [0, 1) con los 32 bits de Pcg32 (como stage_irregularity.cpp).
double unit(Pcg32& rng) { return static_cast<double>(rng.next_u32()) / 4294967296.0; }

// (1 − x²)² en |x| < 1, 0 fuera: la forma de los baches y las roderas (C¹, sin senos).
double hump(double x) {
    const double u = 1.0 - x * x;
    return u > 0.0 ? u * u : 0.0;
}

// Paso suave 3u² − 2u³ con sus dos derivadas respecto a u.
StageJet smooth(double u) {
    return StageJet{u * u * (3.0 - 2.0 * u), 6.0 * u * (1.0 - u), 6.0 - 12.0 * u};
}

// `count` ondas con λ log-uniforme por partes iguales de [λmin, λmax] y φ uniforme. Con
// `proportional`, a ∝ λ (como la capa del lote 7); si no, iguales. Σ a = amplitud.
std::vector<StageWave> make_waves(const StageIrregularityComponent& c, std::uint64_t seed,
                                  std::uint64_t stream, int count, bool proportional) {
    std::vector<StageWave> waves;
    if (!(c.wavelength_min > 0.0)) {
        return waves;
    }
    Pcg32 rng(seed, stream);
    const double lo = rmath::log(c.wavelength_min);
    const double span = rmath::log(c.wavelength_max) - lo;
    double sum = 0.0;
    std::vector<double> weight;
    for (int i = 0; i < count; ++i) {
        const double lambda = rmath::exp(lo + span * (static_cast<double>(i) + unit(rng)) / count);
        StageWave w;
        w.k = kTwoPi / lambda;
        w.phase = kTwoPi * unit(rng);
        waves.push_back(w);
        weight.push_back(proportional ? lambda : 1.0);
        sum += weight.back();
    }
    for (std::size_t i = 0; i < waves.size(); ++i) {
        waves[i].amplitude = c.amplitude * weight[i] / sum;
    }
    return waves;
}

// Las roderas y la tabla de lavar no están en asfalto (prompt §6); la tabla de lavar, solo en grava
// y tierra (prompt §3).
double rut_surface(Surface s) { return s == Surface::Asphalt ? 0.0 : 1.0; }
double washboard_surface(Surface s) {
    return s == Surface::Gravel || s == Surface::Dirt ? 1.0 : 0.0;
}

// El factor de superficie en s, en rampa lineal de ±kStageSurfaceRamp en el cambio más cercano.
template <typename F>
double surface_factor(const StageAxis& axis, double s, F&& factor) {
    double at = 0.0;
    Surface before = Surface::Gravel;
    Surface after = Surface::Gravel;
    axis.surface_change_near(rmath::clamp(s, 0.0, axis.length()), at, before, after);
    const double d = s - at;
    if (rmath::abs(d) < kStageSurfaceRamp) {
        const double u = (d + kStageSurfaceRamp) / (2.0 * kStageSurfaceRamp);
        return (1.0 - u) * factor(before) + u * factor(after);
    }
    return factor(d < 0.0 ? before : after);
}

} // namespace

StageRoughness StageRoughness::build(const StageTrack& track) {
    StageRoughness out;
    const StageAxis& axis = track.axis();
    const StageIrregularitySpec& spec = axis.irregularity();
    if (!spec.present || !spec.part_b()) {
        return out;
    }
    const StageIrregularity& irr = track.irregularity();
    out.active_ = true;
    out.reference_ = ReferenceSpeedProfile::build(axis);
    const ReferenceSpeedProfile& ref = out.reference_;
    out.s_begin_ = ref.s_begin();
    out.step_ = ref.step();
    const std::size_t n = ref.sample_count();

    // --- Banda media y su ganancia -------------------------------------------------------------
    if (spec.band_present) {
        out.band_ =
            make_waves(spec.band, spec.seed, kStageBandStream, kStageIrregularityWaves, true);
        out.band_lambda_min_ = spec.band.wavelength_min;
    }
    {
        // Lo que puede dar la banda en cada muestra (cada λmin/16, ≤ 0,25 m): con la ondulación
        // z_o'' y la banda sin ganancia b = (σ·W)'', |z_o'' + g·b| ≤ L = share·a_eff/v_ref² pide
        // g ≤ (L − z_o''·signo(b))/|b|. a_eff es el límite o, en una cresta, lo que deja el
        // esqueleto hasta kStageCrestShare·g: κ_v·v_ref² + |z''|·v_ref² ≤ 0,95 g.
        const double probe = out.probe_step(irr);
        const double s0 = track.s_begin();
        const double s1 = track.s_end();
        const auto count = static_cast<std::size_t>(rmath::ceil((s1 - s0) / probe)) + 1;
        std::vector<double> allowed(count, 1.0);
        constexpr double kGravity = 9.81;
        for (std::size_t i = 0; i < count && !out.band_.empty(); ++i) {
            const double s = rmath::min(s0 + probe * static_cast<double>(i), s1);
            StageJet w;
            for (const StageWave& wave : out.band_) {
                const double x = wave.k * s + wave.phase;
                const double sn = rmath::sin(x);
                const double cs = rmath::cos(x);
                w.v += wave.amplitude * sn;
                w.d1 += wave.amplitude * wave.k * cs;
                w.d2 -= wave.amplitude * wave.k * wave.k * sn;
            }
            const StageJet sigma = irr.scale_jet(s);
            const double b = sigma.d2 * w.v + 2.0 * sigma.d1 * w.d1 + sigma.v * w.d2;
            const double z = irr.jet(StageChannel::Height, s).d2;
            const double v = rmath::max(ref.speed(s), 1.0);
            const double crest = rmath::max(0.0, -track.pose(s).vertical_curvature);
            const double a_eff =
                rmath::min(kStageVerticalAccelLimit,
                           rmath::max(0.0, kStageCrestShare * kGravity - crest * v * v));
            const double limit = kStageBandGainShare * a_eff / (v * v);
            const double sign = b >= 0.0 ? 1.0 : -1.0;
            const double magnitude = rmath::abs(b);
            if (magnitude > 0.0) {
                allowed[i] = rmath::clamp(
                    (limit - kStageIrregularityProbeMargin * z * sign) / magnitude, 0.0, 1.0);
            }
        }
        out.gain_s0_ = s0;
        const auto points =
            static_cast<std::size_t>(rmath::ceil((s1 - s0) / kStageBandGainStep)) + 1;
        out.gain_.assign(points, 1.0);
        for (std::size_t p = 0; p < points; ++p) {
            // El menor de la ventana: entre dos puntos, g es un paso suave entre los dos.
            const double c = s0 + kStageBandGainStep * static_cast<double>(p);
            const double a = c - kStageBandGainWindow;
            const double e = c + kStageBandGainWindow;
            const auto i0 =
                static_cast<std::size_t>(rmath::max(0.0, rmath::floor((a - s0) / probe)));
            for (std::size_t i = i0; i < count && s0 + probe * static_cast<double>(i) <= e; ++i) {
                out.gain_[p] = rmath::min(out.gain_[p], allowed[i]);
            }
        }
        // Pendiente acotada (hacia delante y hacia atrás) y, como g' y g'' también entran en z''
        // de la banda, una comprobación de la suma con sus derivadas: donde pasa de
        // kStageBandGainCheck del límite, se bajan los dos puntos de la rejilla de alrededor y se
        // repite (como mucho kStageBandGainPasses veces; si no basta, la validación de la carga
        // lo dice).
        const double dg = kStageBandGainSlope * kStageBandGainStep;
        for (int pass = 0; pass <= kStageBandGainPasses && !out.band_.empty(); ++pass) {
            for (std::size_t p = 1; p < points; ++p) {
                out.gain_[p] = rmath::min(out.gain_[p], out.gain_[p - 1] + dg);
            }
            for (std::size_t p = points - 1; p > 0; --p) {
                out.gain_[p - 1] = rmath::min(out.gain_[p - 1], out.gain_[p] + dg);
            }
            if (pass == kStageBandGainPasses) {
                break;
            }
            bool lowered = false;
            for (std::size_t i = 0; i < count; ++i) {
                const double s = rmath::min(s0 + probe * static_cast<double>(i), s1);
                const double z2 = irr.jet(StageChannel::Height, s).d2 + out.band_jet(irr, s).d2;
                const double v = ref.speed(s);
                const double accel = rmath::abs(z2) * v * v * kStageIrregularityProbeMargin;
                if (accel <= kStageBandGainCheck * kStageVerticalAccelLimit) {
                    continue;
                }
                const auto p = static_cast<std::size_t>(
                    rmath::clamp(rmath::floor((s - s0) / kStageBandGainStep), 0.0,
                                 static_cast<double>(points - 1)));
                out.gain_[p] *= kStageBandGainLower;
                if (p + 1 < points) {
                    out.gain_[p + 1] *= kStageBandGainLower;
                }
                lowered = true;
            }
            if (!lowered) {
                break;
            }
        }
    }

    // --- Roderas: el hondo por muestra -------------------------------------------------------
    out.rut_.assign(n, 0.0f);
    if (spec.ruts.present) {
        const StageIrregularityComponent slow{1.0, kStageRutWaveMin, kStageRutWaveMax};
        const std::vector<StageWave> waves = make_waves(slow, spec.seed, kStageRutStream, 2, false);
        for (std::size_t i = 0; i < n; ++i) {
            const double s = ref.sample_s(i);
            double q = 0.0;
            for (const StageWave& w : waves) {
                q += w.amplitude * rmath::sin(w.k * s + w.phase);
            }
            q = 0.5 + 0.5 * q; // en [0, 1]
            const double depth = spec.ruts.min + (spec.ruts.max - spec.ruts.min) * q;
            const double gate = irr.gate_jet(s).v * irr.scale_jet(s).v;
            out.rut_[i] = static_cast<float>(depth * gate * surface_factor(axis, s, rut_surface));
        }
    }

    // --- Tabla de lavar: la envolvente de frenada por muestra ---------------------------------
    out.wash_.assign(n, std::array<float, 2>{0.0f, 0.0f});
    if (spec.washboard_present) {
        out.washboard_ = make_waves(spec.washboard, spec.seed, kStageWashboardStream, 2, false);
        std::vector<double> braking(n, 0.0);
        for (std::size_t i = 0; i < n; ++i) {
            braking[i] = ref.sample_active_limit(i) == ReferenceLimit::Braking ? 1.0 : 0.0;
        }
        const auto half = static_cast<std::ptrdiff_t>(kStageWashboardRamp / out.step_);
        for (std::size_t i = 0; i < n; ++i) {
            double sum = 0.0;
            for (std::ptrdiff_t k = -half; k <= half; ++k) {
                const std::ptrdiff_t j = static_cast<std::ptrdiff_t>(i) + k;
                if (j >= 0 && j < static_cast<std::ptrdiff_t>(n)) {
                    sum += braking[static_cast<std::size_t>(j)];
                }
            }
            const double s = ref.sample_s(i);
            const double envelope = sum / static_cast<double>(2 * half + 1) * irr.scale_jet(s).v *
                                    surface_factor(axis, s, washboard_surface);
            const double v = ref.sample_speed(i);
            for (std::size_t w = 0; w < out.washboard_.size() && w < 2; ++w) {
                const double hz = v * out.washboard_[w].k / kTwoPi;
                const double fade = rmath::clamp((kStageWashboardOffHz - hz) /
                                                     (kStageWashboardOffHz - kStageWashboardFullHz),
                                                 0.0, 1.0);
                out.wash_[i][w] = static_cast<float>(envelope * fade * out.washboard_[w].amplitude);
            }
        }
    }

    // --- Baches sueltos -----------------------------------------------------------------------
    if (spec.bumps.present && spec.bumps.count > 0.0 && spec.bumps.max > 0.0) {
        double sigma_max = 0.0;
        for (const StageIrregularitySpec::ScalePoint& p : spec.scale) {
            sigma_max = rmath::max(sigma_max, p.value);
        }
        if (spec.scale.empty()) {
            sigma_max = 1.0;
        }
        const double rate = spec.bumps.count * sigma_max / 100.0; // por m
        Pcg32 rng(spec.seed, kStageBumpStream);
        double s = 0.0;
        while (rate > 0.0) {
            // Ocho números por candidato, siempre los mismos: el flujo no depende de si se acepta.
            s += -rmath::log(1.0 - unit(rng)) / rate;
            const double accept = unit(rng);
            const double length =
                kStageBumpLengthMin + (kStageBumpLengthMax - kStageBumpLengthMin) * unit(rng);
            const double width =
                kStageBumpWidthMin + (kStageBumpWidthMax - kStageBumpWidthMin) * unit(rng);
            const double depth_u = unit(rng);
            const double sign_u = unit(rng);
            const double place_u = unit(rng);
            const double lateral_u = unit(rng);
            if (s > axis.length()) {
                break;
            }
            const double sigma = irr.scale_jet(s).v;
            if (!(accept * sigma_max < sigma)) {
                continue;
            }
            bool landing = false;
            for (const ReferenceJump& j : ref.jumps()) {
                landing = landing || (s >= j.s_start - kStageBumpJumpBefore &&
                                      s <= j.s_end + kStageBumpJumpAfter);
            }
            if (landing) {
                continue;
            }
            // El tope por la transferencia de la referencia en el sitio.
            std::size_t i = 0;
            double frac = 0.0;
            out.locate(s, i, frac);
            const std::size_t i0 = i > 0 ? i - 1 : i;
            const std::size_t i1 = i + 1 < n ? i + 1 : i;
            const double v0 = ref.sample_speed(i0);
            const double v1 = ref.sample_speed(i1);
            const double span = out.step_ * static_cast<double>(i1 > i0 ? i1 - i0 : 1);
            const double along = (v1 * v1 - v0 * v0) / (2.0 * span);
            const double v = ref.speed(s);
            const double lateral = v * v * rmath::abs(track.pose(s).curvature);
            const double transfer = rmath::sqrt(along * along + lateral * lateral);
            // Y lo que sube a la vez debajo y la carrocería no sigue a v_ref (revisión del plan,
            // cambio 3): la amplitud local de la banda (σ·g·A) y de la tabla de lavar.
            const std::array<double, 2> wash = out.washboard_gain(s);
            const double under =
                sigma * out.band_gain(s).v * spec.band.amplitude * (spec.band_present ? 1.0 : 0.0) +
                wash[0] + wash[1];
            const double cap = rmath::max(0.0, kStageBumpTravelBudget -
                                                   kStageBumpTransferPerAccel * transfer - under);
            const double depth = rmath::min(
                (spec.bumps.min + (spec.bumps.max - spec.bumps.min) * depth_u) * sigma, cap);
            if (!(depth > 0.0)) {
                continue;
            }
            const StageRoadEdges e = track.road_edges(track.pose(s));
            const double left = e.center - e.half_left + 0.5 * width;
            const double right = e.center + e.half_right - 0.5 * width;
            double t = 0.0;
            if (place_u < kStageBumpTrackShare) {
                const double side = place_u < 0.5 * kStageBumpTrackShare ? -1.0 : 1.0;
                t = e.center + side * kStageRutOffset +
                    (2.0 * lateral_u - 1.0) * kStageBumpTrackSpread;
            } else {
                t = left + (right - left) * lateral_u;
            }
            if (right < left) {
                continue; // no cabe en la calzada
            }
            StageBump b;
            b.s = s;
            b.t = rmath::clamp(t, left, right);
            b.length = length;
            b.width = width;
            b.depth = sign_u < kStageBumpHoleShare ? -depth : depth;
            out.bumps_.push_back(b);
        }
    }
    // Cubos de 1 m: el primer bache con s ≥ inicio del cubo − kStageBumpLengthMax/2.
    const std::size_t buckets = n + 4;
    out.bump_bucket_.assign(buckets, 0);
    std::size_t k = 0;
    for (std::size_t b = 0; b < buckets; ++b) {
        const double start =
            out.s_begin_ + out.step_ * static_cast<double>(b) - 0.5 * kStageBumpLengthMax;
        while (k < out.bumps_.size() && out.bumps_[k].s < start) {
            ++k;
        }
        out.bump_bucket_[b] = static_cast<std::uint32_t>(k);
    }
    return out;
}

void StageRoughness::locate(double s, std::size_t& i, double& frac) const {
    const std::size_t last = rut_.empty() ? 0 : rut_.size() - 1;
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

StageJet StageRoughness::band_gain(double s) const {
    if (gain_.empty()) {
        return StageJet{1.0, 0.0, 0.0};
    }
    const double x = (s - gain_s0_) / kStageBandGainStep;
    if (!(x > 0.0)) {
        return StageJet{gain_.front(), 0.0, 0.0};
    }
    if (x >= static_cast<double>(gain_.size() - 1)) {
        return StageJet{gain_.back(), 0.0, 0.0};
    }
    const double cell = rmath::floor(x);
    const auto i = static_cast<std::size_t>(cell);
    const double delta = gain_[i + 1] - gain_[i];
    const StageJet u = smooth(x - cell);
    constexpr double kL = kStageBandGainStep;
    return StageJet{gain_[i] + delta * u.v, delta * u.d1 / kL, delta * u.d2 / (kL * kL)};
}

StageJet StageRoughness::band_jet(const StageIrregularity& irr, double s) const {
    if (band_.empty()) {
        return StageJet{};
    }
    StageJet w;
    for (const StageWave& wave : band_) {
        const double x = wave.k * s + wave.phase;
        const double sn = rmath::sin(x);
        const double cs = rmath::cos(x);
        w.v += wave.amplitude * sn;
        w.d1 += wave.amplitude * wave.k * cs;
        w.d2 -= wave.amplitude * wave.k * wave.k * sn;
    }
    const StageJet a = irr.scale_jet(s);
    const StageJet b = band_gain(s);
    const StageJet f{a.v * b.v, a.d1 * b.v + a.v * b.d1,
                     a.d2 * b.v + 2.0 * a.d1 * b.d1 + a.v * b.d2};
    return StageJet{f.v * w.v, f.d1 * w.v + f.v * w.d1,
                    f.d2 * w.v + 2.0 * f.d1 * w.d1 + f.v * w.d2};
}

double StageRoughness::band_value(const StageIrregularity& irr, double s) const {
    if (band_.empty()) {
        return 0.0;
    }
    double w = 0.0;
    for (const StageWave& wave : band_) {
        w += wave.amplitude * rmath::sin(wave.k * s + wave.phase);
    }
    return irr.scale_jet(s).v * band_gain(s).v * w;
}

double StageRoughness::rut_depth(double s) const {
    std::size_t i = 0;
    double frac = 0.0;
    locate(s, i, frac);
    if (frac == 0.0) {
        return rut_[i];
    }
    return rut_[i] + (static_cast<double>(rut_[i + 1]) - rut_[i]) * frac;
}

std::array<double, 2> StageRoughness::washboard_gain(double s) const {
    std::size_t i = 0;
    double frac = 0.0;
    locate(s, i, frac);
    std::array<double, 2> out{wash_[i][0], wash_[i][1]};
    if (frac != 0.0) {
        for (std::size_t w = 0; w < 2; ++w) {
            out[w] += (static_cast<double>(wash_[i + 1][w]) - wash_[i][w]) * frac;
        }
    }
    return out;
}

void StageRoughness::bump_range(double s0, double s1, std::uint32_t& first,
                                std::uint32_t& end) const {
    first = 0;
    end = 0;
    if (bumps_.empty()) {
        return;
    }
    const auto bucket = [&](double s) {
        const double x = rmath::floor((s - s_begin_) / step_);
        const double last = static_cast<double>(bump_bucket_.size() - 1);
        return static_cast<std::size_t>(rmath::clamp(x, 0.0, last));
    };
    first = bump_bucket_[bucket(s0)];
    // El cubo cuyo inicio − kStageBumpLengthMax/2 queda más allá de s1 + kStageBumpLengthMax/2.
    const std::size_t past = rmath::min(bucket(s1) + 3, bump_bucket_.size() - 1);
    end = past == bump_bucket_.size() - 1 ? static_cast<std::uint32_t>(bumps_.size())
                                          : bump_bucket_[past];
}

double StageRoughness::probe_step(const StageIrregularity& irr) const {
    double lambda = irr.wavelength_min(StageChannel::Height);
    if (band_lambda_min_ > 0.0) {
        lambda = lambda > 0.0 ? rmath::min(lambda, band_lambda_min_) : band_lambda_min_;
    }
    return lambda > 0.0 ? rmath::min(0.25, lambda / 16.0) : 0.25;
}

std::uint64_t StageRoughness::hash() const {
    Fnv1a64 h;
    h.add_byte(active_ ? 1 : 0);
    for (const std::vector<StageWave>* waves : {&band_, &washboard_}) {
        h.add_u64(waves->size());
        for (const StageWave& w : *waves) {
            h.add_f64(w.amplitude);
            h.add_f64(w.k);
            h.add_f64(w.phase);
        }
    }
    h.add_u64(gain_.size());
    for (const double g : gain_) {
        h.add_f64(g);
    }
    h.add_u64(rut_.size());
    for (std::size_t i = 0; i < rut_.size(); ++i) {
        h.add_f64(rut_[i]);
        h.add_f64(wash_[i][0]);
        h.add_f64(wash_[i][1]);
    }
    h.add_u64(bumps_.size());
    for (const StageBump& b : bumps_) {
        h.add_f64(b.s);
        h.add_f64(b.t);
        h.add_f64(b.length);
        h.add_f64(b.width);
        h.add_f64(b.depth);
    }
    return h.value();
}

StageRoughFrame stage_rough_frame(const StageTrack& track, const StageReliefFrame& f) {
    StageRoughFrame r;
    const StageRoughness& rough = track.roughness();
    if (!rough.active()) {
        return r;
    }
    r.active = true;
    r.center = f.center;
    r.half_left = f.half_left;
    r.half_right = f.half_right;
    r.outer_left = f.half_left + f.shoulder_left;
    r.outer_right = f.half_right + f.shoulder_right;
    r.band = rough.band_value(track.irregularity(), f.s);
    r.rut_depth = rough.rut_depth(f.s);
    r.washboard = rough.washboard_gain(f.s);
    rough.bump_range(f.s - kStageBumpSearch, f.s + kStageBumpSearch, r.bump_first, r.bump_end);
    return r;
}

StageRoughSample stage_rough_parts(const StageTrack& track, const StageRoughFrame& f, double s,
                                   double t) {
    StageRoughSample out;
    if (!f.active) {
        return out;
    }
    constexpr double kHalf = 0.5 * kStageReliefBlend;
    const double w = t - f.center;
    const double a = rmath::abs(w);
    const bool right = w >= 0.0;
    const double road = right ? f.half_right : f.half_left;
    const double outer = right ? f.outer_right : f.outer_left;
    // En la calzada (1) y en todo el núcleo (la banda), apagándose en la franja de mezcla del
    // borde.
    const double on_road = rmath::clamp((road + kHalf - a) / kStageReliefBlend, 0.0, 1.0);
    const double on_core = rmath::clamp((outer + kHalf - a) / kStageReliefBlend, 0.0, 1.0);
    out.band = f.band * on_core;
    const StageRoughness& rough = track.roughness();
    if (on_road > 0.0) {
        const std::vector<StageWave>& wash = rough.washboard_waves();
        double board = 0.0;
        for (std::size_t k = 0; k < wash.size() && k < 2; ++k) {
            if (f.washboard[k] != 0.0) {
                board += f.washboard[k] * rmath::sin(wash[k].k * s + wash[k].phase);
            }
        }
        out.washboard = on_road * board;
        if (f.rut_depth != 0.0) {
            out.ridge = on_road * f.rut_depth * kStageRidgeShare * hump(w / kStageRidgeHalfWidth);
            out.rut = -on_road * f.rut_depth * hump((a - kStageRutOffset) / kStageRutHalfWidth);
        }
    }
    const std::vector<StageBump>& bumps = rough.bumps();
    for (std::uint32_t i = f.bump_first; i < f.bump_end; ++i) {
        const StageBump& b = bumps[i];
        const double u = (s - b.s) / (0.5 * b.length);
        if (rmath::abs(u) >= 1.0) {
            continue;
        }
        const double v = (t - b.t) / (0.5 * b.width);
        if (rmath::abs(v) >= 1.0) {
            continue;
        }
        out.bump += b.depth * hump(u) * hump(v);
    }
    out.sum = out.band + out.washboard + out.ridge + out.rut + out.bump;
    return out;
}

double stage_rough_height(const StageTrack& track, const StageRoughFrame& f, double s, double t) {
    return stage_rough_parts(track, f, s, t).sum;
}

} // namespace rally::sim
