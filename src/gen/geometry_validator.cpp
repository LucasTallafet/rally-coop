#include "gen/geometry_validator.h"

#include "sim/rmath.h"
#include "sim/stage_track.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace rally::gen {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;

// Muestras de la planta: cada intervalo entre dos breaks en partes iguales de ≤ 0,5 m, como las
// de StageTrack (kSampleSpacing de sim/stage_track.cpp).
constexpr double kSampleSpacing = 0.5;
// Un salto de pendiente mayor que esto en un break es un PIV sin curva.
constexpr double kGradeJump = 1.0e-9;
// Dos intervalos que se tocan (m): para unir los fallos de la pendiente.
constexpr double kTouch = 1.0e-9;
// Rachas de pares: vecinos en la rejilla de índices hasta esta distancia.
constexpr std::int64_t kAdjacent = 2;

// Las muestras de [−kStageEntryLength, L + kStageRunoffLength], en orden de s.
struct Samples {
    std::vector<double> s, x, z, heading, curvature, core_left, core_right, y, bank;

    void add(const sim::StagePose& p) {
        s.push_back(p.s);
        x.push_back(p.x);
        z.push_back(p.z);
        heading.push_back(p.heading);
        curvature.push_back(p.curvature);
        core_left.push_back(p.half_width_left + sim::kStageShoulderWidth);
        core_right.push_back(p.half_width_right + sim::kStageShoulderWidth);
        y.push_back(p.y);
        bank.push_back(p.bank);
    }
    std::size_t size() const { return s.size(); }
};

// Pose del esqueleto con las prolongaciones rectas de StageTrack::pose: el rumbo, la pendiente y
// el resto de valores del extremo.
sim::StagePose extended_pose(const sim::StageAxis& axis, double s) {
    const double length = axis.length();
    if (s >= 0.0 && s <= length) {
        return axis.pose(s);
    }
    const double end = s < 0.0 ? 0.0 : length;
    sim::StagePose p = axis.pose(end);
    const double ds = s - end;
    p.s = s;
    p.x += ds * rmath::sin(p.heading);
    p.z -= ds * rmath::cos(p.heading);
    p.y += ds * p.grade;
    p.curvature = 0.0;
    p.vertical_curvature = 0.0;
    return p;
}

// [a, b) en partes iguales de ≤ kSampleSpacing.
void sample_span(const sim::StageAxis& axis, double a, double b, Samples& out) {
    const double span = b - a;
    const auto count =
        static_cast<std::size_t>(rmath::max(1.0, rmath::ceil(span / kSampleSpacing)));
    for (std::size_t k = 0; k < count; ++k) {
        out.add(
            extended_pose(axis, a + span * static_cast<double>(k) / static_cast<double>(count)));
    }
}

Samples sample_plan(const sim::StageAxis& axis, const std::vector<double>& breaks) {
    Samples out;
    const double length = axis.length();
    sample_span(axis, -sim::kStageEntryLength, 0.0, out);
    for (std::size_t k = 0; k + 1 < breaks.size(); ++k) {
        sample_span(axis, breaks[k], breaks[k + 1], out);
    }
    sample_span(axis, length, length + sim::kStageRunoffLength, out);
    out.add(extended_pose(axis, length + sim::kStageRunoffLength));
    return out;
}

// Altura de la cabeza de la cuneta a un lado del núcleo (side −1 izquierda, +1 derecha): el plano
// del núcleo, con su peralte, prolongado kStageDitchWidth (como BandSection::rim en
// sim/stage_ground.cpp).
double rim_height(const Samples& sm, std::size_t g, int side) {
    const double core = side > 0 ? sm.core_right[g] : sm.core_left[g];
    return sm.y[g] + sm.bank[g] * static_cast<double>(side) * (core + sim::kStageDitchWidth);
}

std::int64_t cell_key(std::int32_t ix, std::int32_t iz) {
    return static_cast<std::int64_t>(static_cast<std::uint64_t>(static_cast<std::uint32_t>(iz))
                                     << 32) |
           static_cast<std::int64_t>(static_cast<std::uint32_t>(ix));
}

std::int32_t cell_coord(double v, double size) {
    return static_cast<std::int32_t>(rmath::floor(v / size));
}

// Un par de muestras (i < j por s) que no cumple la separación.
struct BadPair {
    std::uint32_t i = 0;
    std::uint32_t j = 0;
    double gap = 0.0;
    double required = 0.0;
};

// Unión–búsqueda sobre los índices de la lista de pares.
std::uint32_t find_root(std::vector<std::uint32_t>& parent, std::uint32_t a) {
    while (parent[a] != a) {
        parent[a] = parent[parent[a]];
        a = parent[a];
    }
    return a;
}

void unite(std::vector<std::uint32_t>& parent, std::uint32_t a, std::uint32_t b) {
    a = find_root(parent, a);
    b = find_root(parent, b);
    if (a == b) {
        return;
    }
    // La raíz es el menor índice: el resultado no depende del orden de las uniones.
    if (b < a) {
        std::swap(a, b);
    }
    parent[b] = a;
}

// Autointersección y separación entre partes con |Δs| > pass_gap.
void check_pairs(const Samples& sm, const GeometryLimits& limits, GeometryReport& report) {
    const std::size_t n = sm.size();
    double core_max = 0.0;
    for (std::size_t g = 0; g < n; ++g) {
        core_max = rmath::max(core_max, rmath::max(sm.core_left[g], sm.core_right[g]));
    }
    // El alcance: hasta donde la banda hace muro (y min_gap si fuera mayor).
    const double reach = 2.0 * core_max + rmath::max(kWallGap, limits.min_gap);
    const double size = rmath::max(10.0, reach + 1.0);

    // Cubos ordenados (el patrón de la validación 2 de stage_track.cpp), con un directorio de
    // celdas: la búsqueda de la celda es sobre las claves (pocas) y, dentro de ella, por índice.
    std::vector<std::pair<std::int64_t, std::uint32_t>> buckets;
    buckets.reserve(n);
    for (std::size_t g = 0; g < n; ++g) {
        buckets.emplace_back(cell_key(cell_coord(sm.x[g], size), cell_coord(sm.z[g], size)),
                             static_cast<std::uint32_t>(g));
    }
    std::sort(buckets.begin(), buckets.end());
    std::vector<std::int64_t> cell_keys;
    std::vector<std::uint32_t> cell_first;
    std::vector<std::uint32_t> items(n);
    for (std::size_t k = 0; k < n; ++k) {
        if (k == 0 || buckets[k].first != buckets[k - 1].first) {
            cell_keys.push_back(buckets[k].first);
            cell_first.push_back(static_cast<std::uint32_t>(k));
        }
        items[k] = buckets[k].second;
    }
    cell_first.push_back(static_cast<std::uint32_t>(n));
    // La normal a la derecha de cada muestra: (cos rumbo, sin rumbo).
    std::vector<double> normal_x(n);
    std::vector<double> normal_z(n);
    for (std::size_t g = 0; g < n; ++g) {
        normal_x[g] = rmath::cos(sm.heading[g]);
        normal_z[g] = rmath::sin(sm.heading[g]);
    }

    GeometryStats& st = report.stats;
    std::vector<BadPair> bad;
    std::size_t first_far = 0;
    for (std::size_t i = 0; i < n; ++i) {
        while (first_far < n && !(sm.s[first_far] - sm.s[i] > limits.pass_gap)) {
            ++first_far;
        }
        if (first_far == n) {
            break;
        }
        const std::int32_t ix = cell_coord(sm.x[i], size);
        const std::int32_t iz = cell_coord(sm.z[i], size);
        const double nix = normal_x[i];
        const double niz = normal_z[i];
        for (std::int32_t dz = -1; dz <= 1; ++dz) {
            for (std::int32_t dx = -1; dx <= 1; ++dx) {
                const std::int64_t key = cell_key(ix + dx, iz + dz);
                const auto cell = std::lower_bound(cell_keys.begin(), cell_keys.end(), key);
                if (cell == cell_keys.end() || *cell != key) {
                    continue;
                }
                const auto c = static_cast<std::size_t>(cell - cell_keys.begin());
                const auto end = items.begin() + cell_first[c + 1];
                auto it = std::lower_bound(items.begin() + cell_first[c], end,
                                           static_cast<std::uint32_t>(first_far));
                for (; it != end; ++it) {
                    const std::size_t j = *it;
                    const double ddx = sm.x[j] - sm.x[i];
                    const double ddz = sm.z[j] - sm.z[i];
                    const double d2 = ddx * ddx + ddz * ddz;
                    if (d2 >= reach * reach) {
                        continue;
                    }
                    const double distance = rmath::sqrt(d2);
                    // El lado de cada núcleo que mira al otro (validación 2 de stage_track.cpp).
                    const int side_i = ddx * nix + ddz * niz >= 0.0 ? 1 : -1;
                    const double nj_x = normal_x[j];
                    const double nj_z = normal_z[j];
                    const int side_j = -ddx * nj_x - ddz * nj_z >= 0.0 ? 1 : -1;
                    const double ci = side_i > 0 ? sm.core_right[i] : sm.core_left[i];
                    const double cj = side_j > 0 ? sm.core_right[j] : sm.core_left[j];
                    const double gap = distance - ci - cj;
                    if (distance < st.min_axis_distance) {
                        st.min_axis_distance = distance;
                        st.min_axis_s = sm.s[i];
                        st.min_axis_other_s = sm.s[j];
                    }
                    if (gap < st.min_gap) {
                        st.min_gap = gap;
                        st.min_gap_s = sm.s[i];
                        st.min_gap_other_s = sm.s[j];
                        st.min_gap_axis_distance = distance;
                    }
                    // El muro de la banda, como mucho de 80°: cada tira sube la mitad del
                    // desnivel entre las cabezas en la mitad del hueco menos su cuneta. Solo
                    // donde la banda llega al eje medio (hueco ≤ kWallGap).
                    const double rise =
                        rmath::abs(rim_height(sm, i, side_i) - rim_height(sm, j, side_j));
                    double required = limits.min_gap;
                    if (gap <= kWallGap) {
                        required = rmath::max(required, 2.0 * sim::kStageDitchWidth +
                                                            rise / sim::kStageWallMaxSlope);
                    }
                    if (gap - required < st.min_slack) {
                        st.min_slack = gap - required;
                        st.min_slack_s = sm.s[i];
                        st.min_slack_other_s = sm.s[j];
                        st.min_slack_gap = gap;
                        st.min_slack_required = required;
                        st.min_slack_rise = rise;
                    }
                    if (gap < required) {
                        bad.push_back(BadPair{static_cast<std::uint32_t>(i),
                                              static_cast<std::uint32_t>(j), gap, required});
                    }
                }
            }
        }
    }
    if (bad.empty()) {
        return;
    }

    // Rachas: componentes conexas en la rejilla de índices, con |Δi| ≤ 2 y |Δj| ≤ 2 (dos piezas
    // partidas en trozos de largo distinto: j puede avanzar 2 por cada i).
    std::sort(bad.begin(), bad.end(), [](const BadPair& a, const BadPair& b) {
        return a.i != b.i ? a.i < b.i : a.j < b.j;
    });
    std::vector<std::uint32_t> parent(bad.size());
    for (std::size_t k = 0; k < bad.size(); ++k) {
        parent[k] = static_cast<std::uint32_t>(k);
    }
    const auto index_of = [&](std::uint32_t i, std::uint32_t j) -> std::ptrdiff_t {
        const auto it =
            std::lower_bound(bad.begin(), bad.end(), std::make_pair(i, j),
                             [](const BadPair& a, std::pair<std::uint32_t, std::uint32_t> k) {
                                 return a.i != k.first ? a.i < k.first : a.j < k.second;
                             });
        if (it != bad.end() && it->i == i && it->j == j) {
            return it - bad.begin();
        }
        return -1;
    };
    for (std::size_t k = 0; k < bad.size(); ++k) {
        const BadPair& p = bad[k];
        // Los vecinos que van antes en la lista ordenada: las filas i − 2 e i − 1 (de j − 2 a
        // j + 2) y, en la fila i, j − 2 y j − 1.
        for (std::int64_t di = -kAdjacent; di <= 0; ++di) {
            for (std::int64_t dj = -kAdjacent; dj <= (di < 0 ? kAdjacent : -1); ++dj) {
                const std::int64_t ni = static_cast<std::int64_t>(p.i) + di;
                const std::int64_t nj = static_cast<std::int64_t>(p.j) + dj;
                if (ni < 0 || nj < 0) {
                    continue;
                }
                const std::ptrdiff_t q =
                    index_of(static_cast<std::uint32_t>(ni), static_cast<std::uint32_t>(nj));
                if (q >= 0) {
                    unite(parent, static_cast<std::uint32_t>(k), static_cast<std::uint32_t>(q));
                }
            }
        }
    }
    // Un fallo por componente, en el orden de su primer par.
    std::vector<std::uint32_t> slot(bad.size(), UINT32_MAX);
    std::vector<GeometryFailure> found;
    std::vector<double> worst_deficit;
    for (std::size_t k = 0; k < bad.size(); ++k) {
        const BadPair& p = bad[k];
        const std::uint32_t root = find_root(parent, static_cast<std::uint32_t>(k));
        const double si = sm.s[p.i];
        const double sj = sm.s[p.j];
        if (slot[root] == UINT32_MAX) {
            slot[root] = static_cast<std::uint32_t>(found.size());
            GeometryFailure f;
            f.kind = GeometryFailureKind::Separation;
            f.paired = true;
            f.s_begin = f.s_end = f.s = si;
            f.other_begin = f.other_end = f.other_s = sj;
            f.value = p.gap;
            f.limit = p.required;
            found.push_back(f);
            worst_deficit.push_back(p.required - p.gap);
            continue;
        }
        GeometryFailure& f = found[slot[root]];
        f.s_begin = rmath::min(f.s_begin, si);
        f.s_end = rmath::max(f.s_end, si);
        f.other_begin = rmath::min(f.other_begin, sj);
        f.other_end = rmath::max(f.other_end, sj);
        double& deficit = worst_deficit[slot[root]];
        // El peor par: el más solapado si hay solape; si no, el que más hueco le falta.
        const bool overlap = p.gap < 0.0;
        const bool better = overlap ? p.gap < f.value || f.value >= 0.0
                                    : f.value >= 0.0 && p.required - p.gap > deficit;
        if (better) {
            f.s = si;
            f.other_s = sj;
            f.value = p.gap;
            f.limit = p.required;
            deficit = p.required - p.gap;
        }
    }
    for (GeometryFailure& f : found) {
        if (f.value < 0.0) {
            f.kind = GeometryFailureKind::SelfIntersection;
            f.limit = 0.0;
        }
        report.failures.push_back(f);
    }
}

// Lazo: una racha de primitivas con curvatura del mismo signo (una recta la corta; una clotoide
// de inflexión se parte en su cero) que gira 2π o más.
void check_loops(const sim::StageAxis& axis, GeometryReport& report) {
    const std::vector<sim::StagePrimitive>& prims = axis.primitives();
    int run_sign = 0;
    double run_turn = 0.0;
    double run_begin = 0.0;
    double run_end = 0.0;
    const auto close = [&] {
        if (run_sign != 0) {
            if (run_turn > report.stats.max_turn) {
                report.stats.max_turn = run_turn;
                report.stats.max_turn_s = run_begin;
            }
            if (run_turn >= kTwoPi - 1.0e-9) {
                GeometryFailure f;
                f.kind = GeometryFailureKind::Loop;
                f.s_begin = run_begin;
                f.s_end = run_end;
                f.other_begin = run_begin;
                f.other_end = run_end;
                f.s = f.other_s = run_begin;
                f.value = run_turn;
                f.limit = kTwoPi;
                report.failures.push_back(f);
            }
        }
        run_sign = 0;
        run_turn = 0.0;
    };
    // Un trozo de curvatura lineal de k0 a k1 sin cambio de signo, de s0 a s1.
    const auto part = [&](double s0, double s1, double k0, double k1) {
        const int sign = k0 + k1 > 0.0 ? 1 : (k0 + k1 < 0.0 ? -1 : 0);
        if (sign == 0 || sign != run_sign) {
            close();
        }
        if (sign == 0) {
            return;
        }
        if (run_sign == 0) {
            run_sign = sign;
            run_begin = s0;
        }
        run_turn += 0.5 * rmath::abs(k0 + k1) * (s1 - s0);
        run_end = s1;
    };
    for (std::size_t i = 0; i < prims.size(); ++i) {
        const sim::StagePrimitive& p = prims[i];
        const double s1 = i + 1 < prims.size() ? prims[i + 1].s0 : axis.length();
        const double k0 = p.curvature0;
        const double k1 = p.curvature1;
        if (k0 * k1 < 0.0) {
            const double s_zero = p.s0 + (s1 - p.s0) * (-k0 / (k1 - k0));
            part(p.s0, s_zero, k0, 0.0);
            part(s_zero, s1, 0.0, k1);
        } else {
            part(p.s0, s1, k0, k1);
        }
    }
    close();
}

// Pliegue: del borde interior del núcleo al centro de curvatura, focal = R − núcleo, ≥ lo que pide
// la banda de StageTrack::build en el interior de la curva (sim/stage_ground.cpp): la cuneta y un
// talud mínimo (fold_margin) y, de la cabeza de la cuneta (a r = focal − kStageDitchWidth del
// centro) al centro, caras de ≤ 80°. La línea de las cabezas avanza r/R por metro de s: su
// pendiente a lo largo es cabeza'·R/r; en el abanico de un arco (focal ≤ kStageBandMeet), la cara
// sube además (cabeza − centro)/r, con el centro a la media de las cabezas en los extremos del
// arco. Muestras seguidas que fallan, un fallo.
void check_folds(const sim::StageAxis& axis, const Samples& sm, const GeometryLimits& limits,
                 GeometryReport& report) {
    const std::vector<sim::StagePrimitive>& prims = axis.primitives();
    const double length = axis.length();
    const auto prim_end = [&](std::size_t k) {
        return k + 1 < prims.size() ? prims[k + 1].s0 : length;
    };
    // La cabeza de la cuneta del lado `side` en s, desde la pose del esqueleto.
    const auto rim_at = [&](double s, int side) {
        const sim::StagePose p = extended_pose(axis, s);
        const double core =
            (side > 0 ? p.half_width_right : p.half_width_left) + sim::kStageShoulderWidth;
        return p.y + p.bank * static_cast<double>(side) * (core + sim::kStageDitchWidth);
    };
    GeometryStats& st = report.stats;
    bool open = false;
    double worst = 0.0;
    GeometryFailure f;
    f.kind = GeometryFailureKind::Fold;
    const auto flush = [&] {
        if (open) {
            f.other_begin = f.s_begin;
            f.other_end = f.s_end;
            f.other_s = f.s;
            report.failures.push_back(f);
        }
        open = false;
    };
    std::size_t prim = 0;
    const std::size_t n = sm.size();
    for (std::size_t g = 0; g < n; ++g) {
        const double k = sm.curvature[g];
        if (k == 0.0) {
            flush();
            continue;
        }
        const int side = k > 0.0 ? 1 : -1;
        const double radius = 1.0 / rmath::abs(k);
        const double focal = radius - (side > 0 ? sm.core_right[g] : sm.core_left[g]);
        // La pendiente de la línea de las cabezas, centrada en g.
        const std::size_t ga = g > 0 ? g - 1 : g;
        const std::size_t gb = g + 1 < n ? g + 1 : g;
        const double rim_slope =
            (rim_height(sm, gb, side) - rim_height(sm, ga, side)) / (sm.s[gb] - sm.s[ga]);
        // El abanico: g en un arco cuyo centro queda a ≤ kStageBandMeet del borde.
        while (prim + 1 < prims.size() && prims[prim + 1].s0 <= sm.s[g]) {
            ++prim;
        }
        double fan_rise = 0.0;
        const sim::StagePrimitive& here = prims[prim];
        if (here.curvature0 == here.curvature1 && here.curvature0 == k &&
            focal <= sim::kStageBandMeet) {
            const double apex = 0.5 * (rim_at(here.s0, side) + rim_at(prim_end(prim), side));
            fan_rise = rim_height(sm, g, side) - apex;
        }
        const double along = rim_slope * radius;
        const double wall = rmath::sqrt(along * along + fan_rise * fan_rise);
        const double required =
            rmath::max(limits.fold_margin, sim::kStageDitchWidth + wall / sim::kStageWallMaxSlope);
        if (focal - required < st.min_fold_slack) {
            st.min_fold_slack = focal - required;
            st.min_fold_slack_s = sm.s[g];
            st.min_fold_slack_required = required;
        }
        if (!(focal < required)) {
            flush();
            continue;
        }
        if (!open) {
            open = true;
            worst = 0.0;
            f.s_begin = sm.s[g];
        }
        f.s_end = sm.s[g];
        if (required - focal > worst) {
            worst = required - focal;
            f.s = sm.s[g];
            f.value = focal;
            f.limit = required;
        }
    }
    flush();
}

// Alzado (pendiente y radios verticales) y peralte, por intervalos entre breaks: en cada uno, y''
// es constante y la pendiente y el peralte, lineales.
void check_profile(const sim::StageAxis& axis, const std::vector<double>& breaks,
                   const GeometryLimits& limits, GeometryReport& report) {
    GeometryStats& st = report.stats;
    // Curva vertical abierta (intervalos seguidos con la misma y'' ≠ 0).
    bool curve_open = false;
    double curve_vc = 0.0;
    double curve_begin = 0.0;
    double curve_end = 0.0;
    const auto radius_failure = [&](bool convex, double s0, double s1, double radius) {
        if (convex) {
            if (radius < st.min_crest_radius) {
                st.min_crest_radius = radius;
                st.min_crest_s = 0.5 * (s0 + s1);
            }
        } else if (radius < st.min_sag_radius) {
            st.min_sag_radius = radius;
            st.min_sag_s = 0.5 * (s0 + s1);
        }
        const double minimum = convex ? limits.min_crest_radius : limits.min_sag_radius;
        if (radius < minimum) {
            GeometryFailure f;
            f.kind = convex ? GeometryFailureKind::CrestRadius : GeometryFailureKind::SagRadius;
            f.s_begin = f.other_begin = s0;
            f.s_end = f.other_end = s1;
            f.s = f.other_s = 0.5 * (s0 + s1);
            f.value = radius;
            f.limit = minimum;
            report.failures.push_back(f);
        }
    };
    const auto close_curve = [&] {
        if (curve_open) {
            radius_failure(curve_vc < 0.0, curve_begin, curve_end, 1.0 / rmath::abs(curve_vc));
        }
        curve_open = false;
    };
    // Pendiente: tramo abierto que pasa del límite, con su signo.
    bool grade_open = false;
    int grade_sign = 0;
    GeometryFailure gf;
    gf.kind = GeometryFailureKind::Grade;
    gf.limit = limits.max_grade;
    const auto close_grade = [&] {
        if (grade_open) {
            gf.other_begin = gf.s_begin;
            gf.other_end = gf.s_end;
            gf.other_s = gf.s;
            report.failures.push_back(gf);
        }
        grade_open = false;
    };
    // Trozo [a, b] con |g| > max_grade de signo `sign`, con su peor punto.
    const auto grade_piece = [&](double a, double b, int sign, double worst, double worst_s) {
        if (grade_open && (sign != grade_sign || a - gf.s_end > kTouch)) {
            close_grade();
        }
        if (!grade_open) {
            grade_open = true;
            grade_sign = sign;
            gf.s_begin = a;
            gf.value = 0.0;
        }
        gf.s_end = b;
        if (worst > gf.value) {
            gf.value = worst;
            gf.s = worst_s;
        }
    };
    const auto bank_change = [&](double s, double change) {
        const double c = rmath::abs(change);
        if (c > st.max_bank_rate_change) {
            st.max_bank_rate_change = c;
            st.max_bank_rate_change_s = s;
        }
        if (c > limits.max_bank_rate_change) {
            GeometryFailure f;
            f.kind = GeometryFailureKind::BankRateChange;
            f.s_begin = f.s_end = f.other_begin = f.other_end = f.s = f.other_s = s;
            f.value = c;
            f.limit = limits.max_bank_rate_change;
            report.failures.push_back(f);
        }
    };

    double prev_g1 = 0.0;
    double prev_rate = 0.0; // la prolongación de entrada no cambia el peralte
    for (std::size_t k = 0; k + 1 < breaks.size(); ++k) {
        const double b0 = breaks[k];
        const double b1 = breaks[k + 1];
        const double mid = 0.5 * (b0 + b1);
        const sim::StagePose p = axis.pose(mid);
        const double vc = p.vertical_curvature;
        const double g0 = p.grade - vc * (mid - b0);
        const double g1 = p.grade + vc * (b1 - mid);

        // PIV sin curva: un salto de pendiente en b0.
        if (k > 0 && rmath::abs(g0 - prev_g1) > kGradeJump) {
            close_curve();
            radius_failure(g0 < prev_g1, b0, b0, 0.0);
        }
        // Curvas verticales.
        if (vc == 0.0) {
            close_curve();
        } else if (curve_open && vc == curve_vc) {
            curve_end = b1;
        } else {
            close_curve();
            curve_open = true;
            curve_vc = vc;
            curve_begin = b0;
            curve_end = b1;
        }
        // Pendiente: lineal de g0 a g1.
        const double a0 = rmath::abs(g0);
        const double a1 = rmath::abs(g1);
        if (rmath::max(a0, a1) > st.max_grade) {
            st.max_grade = rmath::max(a0, a1);
            st.max_grade_s = a0 >= a1 ? b0 : b1;
        }
        for (int sign = 1; sign >= -1; sign -= 2) {
            const double h0 = static_cast<double>(sign) * g0 - limits.max_grade;
            const double h1 = static_cast<double>(sign) * g1 - limits.max_grade;
            if (!(h0 > 0.0) && !(h1 > 0.0)) {
                continue;
            }
            double a = b0;
            double b = b1;
            if (!(h0 > 0.0)) {
                a = b0 + (b1 - b0) * (h0 / (h0 - h1));
            } else if (!(h1 > 0.0)) {
                b = b0 + (b1 - b0) * (h0 / (h0 - h1));
            }
            const bool start_worse = h0 >= h1;
            grade_piece(a, b, sign, static_cast<double>(sign) * (start_worse ? g0 : g1),
                        start_worse ? b0 : b1);
        }
        if (!(rmath::abs(g1) > limits.max_grade) && grade_open) {
            close_grade();
        }
        prev_g1 = g1;

        // Peralte: ritmo del intervalo y su cambio en b0.
        const double bank0 = axis.pose(b0).bank;
        const double bank1 = axis.pose(b1).bank;
        const double rate = (bank1 - bank0) / (b1 - b0);
        bank_change(b0, rate - prev_rate);
        prev_rate = rate;
    }
    close_curve();
    close_grade();
    if (!breaks.empty()) {
        bank_change(breaks.back(), -prev_rate); // la prolongación de frenada no lo cambia
    }
}

} // namespace

const char* geometry_failure_name(GeometryFailureKind kind) {
    switch (kind) {
    case GeometryFailureKind::SelfIntersection:
        return "autointersección";
    case GeometryFailureKind::Loop:
        return "lazo";
    case GeometryFailureKind::Fold:
        return "pliegue";
    case GeometryFailureKind::Separation:
        return "separación";
    case GeometryFailureKind::Grade:
        return "pendiente";
    case GeometryFailureKind::CrestRadius:
        return "radio convexo";
    case GeometryFailureKind::SagRadius:
        return "radio cóncavo";
    case GeometryFailureKind::BankRateChange:
        return "ritmo del peralte";
    }
    return "?";
}

GeometryReport validate_geometry(const sim::StageAxis& axis, const GeometryLimits& limits) {
    GeometryReport report;
    const std::vector<double> breaks = axis.breaks();
    const Samples sm = sample_plan(axis, breaks);
    report.stats.samples = sm.size();
    check_pairs(sm, limits, report);
    check_loops(axis, report);
    check_folds(axis, sm, limits, report);
    check_profile(axis, breaks, limits, report);
    std::sort(report.failures.begin(), report.failures.end(),
              [](const GeometryFailure& a, const GeometryFailure& b) {
                  if (a.s_begin != b.s_begin) {
                      return a.s_begin < b.s_begin;
                  }
                  if (a.other_begin != b.other_begin) {
                      return a.other_begin < b.other_begin;
                  }
                  return a.kind < b.kind;
              });
    return report;
}

} // namespace rally::gen
