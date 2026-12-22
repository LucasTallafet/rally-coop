// Medida de la capa 1 del validador (tarea validador-geometria, lote 12, criterio 4): el coste de
// gen::validate_geometry en el tramo sintético de 30 km (sin el parse, que se da aparte) y los
// informes de lazadas, sierra y los 30 km. No va en ctest: se lanza a mano en Release
// (build/windows-release/tests/sim/Release/rally_gen_measure.exe).

#include "gen/geometry_validator.h"
#include "sim/stage_axis.h"
#include "stage_driver.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
constexpr double kPi = 3.14159265358979323846;

double ms_since(Clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

void print_report(const char* name, const rally::gen::GeometryReport& r) {
    const rally::gen::GeometryStats& st = r.stats;
    std::printf("\n== %s: %zu muestras, %zu fallos\n", name, st.samples, r.failures.size());
    std::size_t shown = 0;
    for (const rally::gen::GeometryFailure& f : r.failures) {
        if (++shown > 12) {
            std::printf("  ... (%zu más)\n", r.failures.size() - 12);
            break;
        }
        std::printf("  %-18s s %.2f-%.2f", rally::gen::geometry_failure_name(f.kind), f.s_begin,
                    f.s_end);
        if (f.paired) {
            std::printf(" con %.2f-%.2f (peor %.2f / %.2f)", f.other_begin, f.other_end, f.s,
                        f.other_s);
        } else {
            std::printf(" (peor %.2f)", f.s);
        }
        std::printf(": %.4f frente a %.4f\n", f.value, f.limit);
    }
    if (st.min_gap < rally::gen::GeometryStats::kNone) {
        std::printf("  hueco mínimo entre arcenes %.3f m en s %.2f / %.2f (eje a eje %.3f m)\n",
                    st.min_gap, st.min_gap_s, st.min_gap_other_s, st.min_gap_axis_distance);
        std::printf("  eje a eje mínimo %.3f m en s %.2f / %.2f\n", st.min_axis_distance,
                    st.min_axis_s, st.min_axis_other_s);
        const double half_run = 0.5 * st.min_slack_gap - rally::sim::kStageDitchWidth;
        std::printf("  holgura mínima %.3f m en s %.2f / %.2f: hueco %.3f, exigido %.3f, desnivel "
                    "%.2f m (muro equivalente %.2f grados)\n",
                    st.min_slack, st.min_slack_s, st.min_slack_other_s, st.min_slack_gap,
                    st.min_slack_required, st.min_slack_rise,
                    std::atan(0.5 * st.min_slack_rise / half_run) * 180.0 / kPi);
    } else {
        std::printf("  ninguna otra parte a menos de %.0f m entre arcenes\n", rally::gen::kWallGap);
    }
    std::printf("  pliegue: holgura mínima %.3f m en s %.2f (exigido %.3f m)\n", st.min_fold_slack,
                st.min_fold_slack_s, st.min_fold_slack_required);
    std::printf("  pendiente máxima %.2f %% en s %.2f\n", st.max_grade * 100.0, st.max_grade_s);
    std::printf("  R_v convexo mínimo %.1f m en s %.2f; cóncavo %.1f m en s %.2f\n",
                st.min_crest_radius, st.min_crest_s, st.min_sag_radius, st.min_sag_s);
    std::printf("  cambio de ritmo del peralte máximo %.3f %%/m en s %.2f\n",
                st.max_bank_rate_change * 100.0, st.max_bank_rate_change_s);
    std::printf("  mayor giro de una racha %.1f grados en s %.2f\n", st.max_turn * 180.0 / kPi,
                st.max_turn_s);
}

} // namespace

int main() {
    const std::string text = rally::tests::synthetic_stage_30km();
    rally::sim::StageAxis axis;
    const Clock::time_point t_parse = Clock::now();
    const rally::sim::StageParseResult parsed = rally::sim::StageAxis::parse(text, axis);
    const double parse_ms = ms_since(t_parse);
    if (!parsed.ok) {
        std::printf("el sintético no se lee: %s\n", parsed.error.c_str());
        return 1;
    }
    constexpr int kRuns = 20;
    std::vector<double> ms;
    rally::gen::GeometryReport report;
    for (int k = 0; k < kRuns; ++k) {
        const Clock::time_point t0 = Clock::now();
        report = rally::gen::validate_geometry(axis);
        ms.push_back(ms_since(t0));
    }
    std::sort(ms.begin(), ms.end());
    std::printf("30 km (%.1f m): parse %.2f ms; validate_geometry en %d llamadas: mínimo %.2f, "
                "mediana %.2f, máximo %.2f ms\n",
                axis.length(), parse_ms, kRuns, ms.front(), ms[ms.size() / 2], ms.back());
    print_report("30 km", report);

    for (const auto& [name, stage] : {std::pair<const char*, const std::string*>{
                                          "lazadas", &rally::tests::lazadas_stage_text()},
                                      std::pair<const char*, const std::string*>{
                                          "sierra", &rally::tests::sierra_stage_text()}}) {
        rally::sim::StageAxis a;
        if (!rally::sim::StageAxis::parse(*stage, a).ok) {
            std::printf("%s no se lee\n", name);
            return 1;
        }
        print_report(name, rally::gen::validate_geometry(a));
    }
    return 0;
}
