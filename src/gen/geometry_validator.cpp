#include "gen/geometry_validator.h"

#include "sim/rmath.h"
#include "sim/stage_track.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <tuple>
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
constexpr std::size_t kAdjacent = 2;

// Se guardan también las normales a la derecha (cos rumbo, sin rumbo) para medir el
// hueco con los lados enfrentados. Un punto proyectado usa exactamente los mismos datos.
struct Sample {
    explicit Sample(const sim::StagePose& p)
        : s(p.s), x(p.x), z(p.z), nx(rmath::cos(p.heading)), nz(rmath::sin(p.heading)),
          curvature(p.curvature), core_left(p.half_width_left + sim::kStageShoulderWidth),
          core_right(p.half_width_right + sim::kStageShoulderWidth), y(p.y), bank(p.bank) {}

    double s, x, z, nx, nz, curvature, core_left, core_right, y, bank;

    double core(int side) const { return side > 0 ? core_right : core_left; }
    double rim(int side) const {
        return y + bank * static_cast<double>(side) * (core(side) + sim::kStageDitchWidth);
    }
    // Componente hacia delante de la cuerda hasta p. Se anula al pie de la perpendicular.
    double along(const Sample& p) const { return (p.x - x) * nz - (p.z - z) * nx; }
};

using Samples = std::vector<Sample>;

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
        out.emplace_back(
            extended_pose(axis, a + span * static_cast<double>(k) / static_cast<double>(count)));
    }
}

Samples sample_plan(const sim::StageAxis& axis, const std::vector<double>& breaks) {
    Samples out;
    const double length = axis.length();
    // Redondear el número de pasos hacia arriba añade como mucho uno por intervalo.
    const double span = sim::kStageEntryLength + length + sim::kStageRunoffLength;
    out.reserve(static_cast<std::size_t>(rmath::ceil(span / kSampleSpacing)) + breaks.size() + 2);
    sample_span(axis, -sim::kStageEntryLength, 0.0, out);
    for (std::size_t k = 0; k + 1 < breaks.size(); ++k) {
        sample_span(axis, breaks[k], breaks[k + 1], out);
    }
    sample_span(axis, length, length + sim::kStageRunoffLength, out);
    out.emplace_back(extended_pose(axis, length + sim::kStageRunoffLength));
    return out;
}

std::int64_t cell_key(std::int32_t ix, std::int32_t iz) {
    return static_cast<std::int64_t>(static_cast<std::uint64_t>(static_cast<std::uint32_t>(iz))
                                     << 32) |
           static_cast<std::int64_t>(static_cast<std::uint32_t>(ix));
}

std::int32_t cell_coord(double v, double size) {
    return static_cast<std::int32_t>(rmath::floor(v / size));
}

// Unión–búsqueda sobre las rachas que siguen abiertas.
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

// Al unir rachas prevalece un solape sobre cualquier falta de separación. En empate
// se elige el primer par de estaciones, independientemente del orden de las celdas.
void combine(GeometryFailure& a, const GeometryFailure& b) {
    const double da = a.value < 0.0 ? -a.value : a.limit - a.value;
    const double db = b.value < 0.0 ? -b.value : b.limit - b.value;
    const bool earlier =
        std::tie(b.s, b.other_s, b.value, b.limit) < std::tie(a.s, a.other_s, a.value, a.limit);
    const bool better =
        (b.value < 0.0) != (a.value < 0.0) ? b.value < 0.0 : db > da || (db == da && earlier);
    if (better) {
        a.kind = b.kind;
        a.s = b.s;
        a.other_s = b.other_s;
        a.value = b.value;
        a.limit = b.limit;
    }
    a.s_begin = rmath::min(a.s_begin, b.s_begin);
    a.s_end = rmath::max(a.s_end, b.s_end);
    a.other_begin = rmath::min(a.other_begin, b.other_begin);
    a.other_end = rmath::max(a.other_end, b.other_end);
}

// Barrido de las componentes de (i,j). Una fila solo puede unirse a las dos anteriores.
// Dentro de la fila basta un intervalo de j por racha. Si dos fallos distan dos columnas,
// el hueco de una columna no afecta a las uniones con las otras filas.
class PairRuns {
public:
    explicit PairRuns(GeometryReport& report) : report_(report) {}

    void add(std::size_t j, double s, double other_s, double gap, double required) {
        GeometryFailure f;
        f.kind =
            gap < 0.0 ? GeometryFailureKind::SelfIntersection : GeometryFailureKind::Separation;
        f.paired = true;
        f.s_begin = f.s_end = f.s = s;
        f.other_begin = f.other_end = f.other_s = other_s;
        f.value = gap;
        f.limit = gap < 0.0 ? 0.0 : required;

        // En cada celda espacial los índices j ya vienen en orden. Acumular sus rachas
        // al llegar evita guardar y ordenar miles de pares por fila en un lazo cerrado.
        if (fragments_.empty() || j < fragments_.back().last ||
            j > fragments_.back().last + kAdjacent) {
            fragments_.push_back({j, j, f});
        } else {
            fragments_.back().last = j;
            combine(fragments_.back().failure, f);
        }
    }

    void finish_row() {
        if (fragments_.empty() && groups_.empty()) {
            return;
        }
        // Una racha puede cruzar una frontera de celda. Recomponerla en orden de j.
        std::sort(fragments_.begin(), fragments_.end(),
                  [](const Fragment& a, const Fragment& b) { return a.first < b.first; });
        for (const Fragment& p : fragments_) {
            if (row_.empty() || p.first > row_.back().last + kAdjacent) {
                row_.push_back({p.first, p.last, static_cast<std::uint32_t>(groups_.size())});
                groups_.push_back(p.failure);
            } else {
                row_.back().last = rmath::max(row_.back().last, p.last);
                combine(groups_.back(), p.failure);
            }
        }
        fragments_.clear();
        parent_.resize(groups_.size());
        for (std::size_t k = 0; k < parent_.size(); ++k) {
            parent_[k] = static_cast<std::uint32_t>(k);
        }
        connect(older_);
        connect(previous_);
        for (std::size_t k = 0; k < parent_.size(); ++k) {
            const auto root = find_root(parent_, static_cast<std::uint32_t>(k));
            if (root != k) {
                combine(groups_[root], groups_[k]);
            }
        }

        // Compactar al terminar cada fila. Ni siquiera una racha que cruce todo el tramo
        // conserva los pares individuales ni los nodos de unión de las filas ya cerradas.
        index_.assign(groups_.size(), UINT32_MAX);
        keep(previous_);
        keep(row_);
        std::size_t overlap = SIZE_MAX;
        std::size_t separation = SIZE_MAX;
        for (std::size_t k = 0; k < groups_.size(); ++k) {
            if (parent_[k] != k || index_[k] != UINT32_MAX) {
                continue;
            }
            const GeometryFailure& f = groups_[k];
            // También se acota la salida. Si hay más componentes que muestras, en adelante
            // se juntan las del mismo tipo que se cierren en esta fila, conservando el peor par.
            auto& slot = f.kind == GeometryFailureKind::SelfIntersection ? overlap : separation;
            if (slot != SIZE_MAX) {
                combine(report_.failures[slot], f);
                ++report_.stats.coalesced_pair_runs;
            } else {
                if (report_.failures.size() >= report_.stats.samples) {
                    slot = report_.failures.size();
                }
                report_.failures.push_back(f);
            }
        }
        groups_.swap(live_);
        live_.clear();
        older_.swap(previous_);
        previous_.swap(row_);
        row_.clear();
    }

private:
    struct Fragment {
        std::size_t first, last;
        GeometryFailure failure;
    };
    struct Run {
        std::size_t first, last;
        std::uint32_t id;
    };

    void connect(const std::vector<Run>& previous) {
        std::size_t start = 0;
        for (const Run& r : row_) {
            while (start < previous.size() && previous[start].last + kAdjacent < r.first) {
                ++start;
            }
            for (std::size_t k = start;
                 k < previous.size() && previous[k].first <= r.last + kAdjacent; ++k) {
                unite(parent_, r.id, previous[k].id);
            }
        }
    }

    void keep(std::vector<Run>& row) {
        for (Run& r : row) {
            const auto root = find_root(parent_, r.id);
            if (index_[root] == UINT32_MAX) {
                index_[root] = static_cast<std::uint32_t>(live_.size());
                live_.push_back(groups_[root]);
            }
            r.id = index_[root];
        }
    }

    GeometryReport& report_;
    std::vector<Fragment> fragments_;
    std::vector<Run> row_, previous_, older_;
    std::vector<std::uint32_t> parent_, index_;
    std::vector<GeometryFailure> groups_, live_;
};

// Autointersección y separación entre partes con |Δs| > pass_gap.
void check_pairs(const sim::StageAxis& axis, const Samples& sm, const GeometryLimits& limits,
                 GeometryReport& report) {
    const std::size_t n = sm.size();
    double core_max = 0.0;
    for (const Sample& p : sm) {
        core_max = rmath::max(core_max, rmath::max(p.core_left, p.core_right));
    }
    const double reach = 2.0 * core_max + rmath::max(kWallGap, limits.min_gap);
    // El pie puede acercarse hasta un paso de muestra respecto al extremo de la cuerda.
    const double search = reach + kSampleSpacing;
    const double size = rmath::max(10.0, search + 1.0);

    // Cubos ordenados (el patrón de la validación 2 de stage_track.cpp), con un directorio de
    // celdas: la búsqueda de la celda es sobre las claves (pocas) y, dentro de ella, por índice.
    std::vector<std::pair<std::int64_t, std::uint32_t>> buckets;
    buckets.reserve(n);
    for (std::size_t g = 0; g < n; ++g) {
        buckets.emplace_back(cell_key(cell_coord(sm[g].x, size), cell_coord(sm[g].z, size)),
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

    GeometryStats& st = report.stats;
    PairRuns runs(report);
    const auto measure = [&](const Sample& a, const Sample& b, std::size_t j) {
        if (!(b.s - a.s > limits.pass_gap)) {
            return;
        }
        const double dx = b.x - a.x;
        const double dz = b.z - a.z;
        const double d2 = dx * dx + dz * dz;
        if (d2 >= reach * reach) {
            return;
        }
        const double distance = rmath::sqrt(d2);
        // El lado de cada núcleo que mira al otro (validación 2 de stage_track.cpp).
        const int sa = dx * a.nx + dz * a.nz >= 0.0 ? 1 : -1;
        const int sb = -dx * b.nx - dz * b.nz >= 0.0 ? 1 : -1;
        const double gap = distance - a.core(sa) - b.core(sb);
        if (distance < st.min_axis_distance) {
            st.min_axis_distance = distance;
            st.min_axis_s = a.s;
            st.min_axis_other_s = b.s;
        }
        if (gap < st.min_gap) {
            st.min_gap = gap;
            st.min_gap_s = a.s;
            st.min_gap_other_s = b.s;
            st.min_gap_axis_distance = distance;
        }
        // El muro de 80° se exige donde la banda llega al eje medio.
        const double rise = rmath::abs(a.rim(sa) - b.rim(sb));
        double required = limits.min_gap;
        if (gap <= kWallGap) {
            required =
                rmath::max(required, 2.0 * sim::kStageDitchWidth + rise / sim::kStageWallMaxSlope);
        }
        if (gap - required < st.min_slack) {
            st.min_slack = gap - required;
            st.min_slack_s = a.s;
            st.min_slack_other_s = b.s;
            st.min_slack_gap = gap;
            st.min_slack_required = required;
            st.min_slack_rise = rise;
        }
        if (gap < required) {
            runs.add(j, a.s, b.s, gap, required);
        }
    };

    // Dos brazos paralelos pueden quedar muestreados con distinto desfase longitudinal.
    // Para medir el hueco se busca además el pie de cada muestra sobre
    // el otro brazo. La secante da la estación exacta en recta y una aproximación en curva.
    // Siempre se vuelve al eje para medir: ni la cuerda ni la interpolación de alturas
    // sustituyen la planta, el ancho, el alzado o el peralte en la estación candidata.
    const auto project = [&](const Sample& point, const Sample& left, const Sample& right,
                             bool on_first, std::size_t j) {
        const double u = left.along(point);
        if (u <= 0.0) {
            return;
        }
        const double v = right.along(point);
        if (v >= 0.0) {
            return;
        }
        const double s = left.s + (right.s - left.s) * (u / (u - v));
        if (!(s > left.s && s < right.s)) {
            return;
        }
        const Sample foot(extended_pose(axis, s));
        if (on_first) {
            measure(foot, point, j);
        } else {
            measure(point, foot, j);
        }
    };

    std::size_t first_far = 0;
    for (std::size_t i = 0; i + 1 < n; ++i) {
        const Sample& a = sm[i];
        first_far = rmath::max(first_far, i + 1);
        while (first_far < n && !(sm[first_far].s - a.s > limits.pass_gap)) {
            ++first_far;
        }
        if (first_far == n) {
            break;
        }
        const std::int32_t ix = cell_coord(a.x, size);
        const std::int32_t iz = cell_coord(a.z, size);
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
                    const Sample& b = sm[j];
                    const double ddx = b.x - a.x;
                    const double ddz = b.z - a.z;
                    if (ddx * ddx + ddz * ddz >= search * search) {
                        continue;
                    }
                    measure(a, b, j);
                    // (i,j) es la esquina de mayor Δs de la celda. La condición estricta
                    // se comprueba de nuevo en el pie, también para las prolongaciones.
                    project(b, a, sm[i + 1], true, j);
                    project(a, sm[j - 1], b, false, j);
                }
            }
        }
        runs.finish_row();
    }
    // Las dos filas vacías cierran las últimas componentes pendientes.
    runs.finish_row();
    runs.finish_row();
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
    // Un mismo punto de junta pertenece a las dos primitivas. pose(s) elige la que empieza,
    // pero también hay que probar la curvatura de llegada, con su lado y su propio abanico.
    std::size_t first = 0;
    while (first < sm.size() && sm[first].s < 0.0) {
        ++first;
    }
    for (std::size_t prim = 0; prim < prims.size(); ++prim) {
        const sim::StagePrimitive& here = prims[prim];
        const double end = prim_end(prim);
        std::size_t last = first;
        while (last + 1 < sm.size() && sm[last].s < end) {
            ++last;
        }
        const bool arc = here.curvature0 == here.curvature1 && here.curvature0 != 0.0;
        const int inner = here.curvature0 > 0.0 ? 1 : -1;
        const double apex = arc ? 0.5 * (sm[first].rim(inner) + sm[last].rim(inner)) : 0.0;
        for (std::size_t g = first; g <= last; ++g) {
            const double k = g == last ? here.curvature1 : sm[g].curvature;
            if (k == 0.0) {
                flush();
                continue;
            }
            const int side = k > 0.0 ? 1 : -1;
            const double radius = 1.0 / rmath::abs(k);
            const double focal = radius - sm[g].core(side);
            // Pendiente centrada dentro de la pieza y unilateral en sus extremos.
            const std::size_t ga = g > first ? g - 1 : g;
            const std::size_t gb = g < last ? g + 1 : g;
            const double ds = sm[gb].s - sm[ga].s;
            const double rim_slope = ds > 0.0 ? (sm[gb].rim(side) - sm[ga].rim(side)) / ds : 0.0;
            const double fan_rise =
                arc && focal <= sim::kStageBandMeet ? sm[g].rim(side) - apex : 0.0;
            const double along = rim_slope * radius;
            const double wall = rmath::sqrt(along * along + fan_rise * fan_rise);
            const double required = rmath::max(
                limits.fold_margin, sim::kStageDitchWidth + wall / sim::kStageWallMaxSlope);
            if (focal - required < st.min_fold_slack) {
                st.min_fold_slack = focal - required;
                st.min_fold_slack_s = sm[g].s;
                st.min_fold_slack_required = required;
            }
            if (!(focal < required)) {
                flush();
                continue;
            }
            if (!open) {
                open = true;
                worst = 0.0;
                f.s_begin = sm[g].s;
            }
            f.s_end = sm[g].s;
            if (required - focal > worst) {
                worst = required - focal;
                f.s = sm[g].s;
                f.value = focal;
                f.limit = required;
            }
        }
        first = last;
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
    check_pairs(axis, sm, limits, report);
    check_loops(axis, report);
    check_folds(axis, sm, limits, report);
    check_profile(axis, breaks, limits, report);
    std::sort(report.failures.begin(), report.failures.end(),
              [](const GeometryFailure& a, const GeometryFailure& b) {
                  return std::tie(a.s_begin, a.other_begin, a.kind, a.s_end, a.other_end, a.s,
                                  a.other_s, a.value, a.limit, a.paired) <
                         std::tie(b.s_begin, b.other_begin, b.kind, b.s_end, b.other_end, b.s,
                                  b.other_s, b.value, b.limit, b.paired);
              });
    return report;
}

} // namespace rally::gen
