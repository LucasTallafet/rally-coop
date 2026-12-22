#include "gen/geometry_validator.h"
#include "sim/rmath.h"
#include "sim/stage_axis.h"
#include "sim/stage_track.h"
#include "stage_driver.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <string>

#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#endif

// Regresiones de los tres bloqueos de la revisión R de Codex al validador (e83549c; C10, arreglo 2
// del lote 12). Las dos primeras contrastan el informe de la capa 1 con la construcción real. La
// última mide reservas de la CRT de Debug sin lanzar el caso de 30 GB: la cota de los 30 km es
// calculada, no medida.
namespace {

using rally::gen::GeometryFailureKind;
using rally::gen::GeometryReport;
using rally::gen::validate_geometry;
using rally::sim::StageAxis;
using rally::sim::StageTrack;
using rally::tests::stage_number;

std::string flat_stage(const std::string& plan, double length,
                       const std::string& widths = "width 0 3 3\n",
                       const std::string& bank = "bank 0 0\n") {
    return "format = 1\nname = B (validador)\nstart_x = 0\nstart_z = 0\n"
           "start_heading_deg = 0\nstart_height = 0\n[plan]\n" +
           plan + "[profile]\npvi 0 0 0\npvi " + stage_number(length) + " 0 0\n[bank]\n" + bank +
           "[width]\n" + widths + "[surface]\nsurface 0 gravel\n";
}

StageAxis read_axis(const std::string& text) {
    StageAxis axis;
    const auto parsed = StageAxis::parse(text, axis);
    REQUIRE_MESSAGE(parsed.ok, parsed.error);
    return axis;
}

bool has_failure(const GeometryReport& report, GeometryFailureKind kind) {
    for (const auto& failure : report.failures) {
        if (failure.kind == kind) {
            return true;
        }
    }
    return false;
}

TEST_CASE("geometry_validator: B1 a widening at the last point of the arc folds the core") {
    const std::string plan = "straight 50\narc 6.4 6\nstraight 50\n";
    const std::string plain = flat_stage(plan, 106.4);
    StageTrack control;
    REQUIRE(StageTrack::build(plain, control).ok);
    REQUIRE(validate_geometry(read_axis(plain)).ok());

    // En la junta, el núcleo interior más el margen de build mide 4,6 + 1 + 0,5 = 6,1 m.
    const std::string wide =
        flat_stage(plan, 106.4, "width 0 3 3\nwidth 56 3 3\nwidth 56.4 3 4.6\n");
    const auto report = validate_geometry(read_axis(wide));
    StageTrack track;
    const auto built = StageTrack::build(wide, track);
    MESSAGE("B1 build=" << built.ok << " " << built.error << " capa1=" << report.ok()
                        << " holgura mínima=" << report.stats.min_fold_slack << " m");
    REQUIRE_FALSE(built.ok);
    REQUIRE(built.error.find("la curva de R") != std::string::npos);
    CHECK_MESSAGE(has_failure(report, GeometryFailureKind::Fold),
                  "La capa 1 debe detectar el pliegue al salir del arco en s=56.4.");
}

// Misma horquilla y S que closing_hairpin de test_geometry_validator.cpp. El quiebro opcional
// de peralte 0 alinea una muestra con el inicio de la recta del otro brazo sin alterar la planta.
std::string hairpin(double gap, bool align) {
    const double theta = rmath::acos(1.0 - (20.0 - (8.0 + gap)) / 100.0);
    const double turn = 10.0 * 3.14159265358979323846;
    const double s = 50.0 * theta;
    const double opposite = 100.0 - 100.0 * rmath::sin(theta);
    const std::string bank =
        align ? "bank 0 0\nbank " + stage_number(opposite) + " 0\n" : "bank 0 0\n";
    const std::string plan = "straight 100\narc " + stage_number(turn) + " 10\narc " +
                             stage_number(s) + " 50\narc " + stage_number(s) +
                             " -50\nstraight 80\n";
    return flat_stage(plan, 100.0 + turn + 2.0 * s + 80.0, "width 0 3 3\n", bank);
}

TEST_CASE("geometry_validator: B2 parallel arms need the same clearance for both sample offsets") {
    const std::string safe = hairpin(3.2, false);
    StageTrack control;
    REQUIRE(StageTrack::build(safe, control).ok);
    REQUIRE(validate_geometry(read_axis(safe)).ok());

    for (const bool align : {true, false}) {
        const std::string text = hairpin(3.099, align);
        const auto report = validate_geometry(read_axis(text));
        StageTrack track;
        const auto built = StageTrack::build(text, track);
        MESSAGE("B2 alineado=" << align << " build=" << built.ok << " " << built.error
                               << " capa1=" << report.ok() << " muestras=" << report.stats.samples
                               << " hueco=" << stage_number(report.stats.min_gap) << " s="
                               << report.stats.min_gap_s << " / " << report.stats.min_gap_other_s);
        REQUIRE_FALSE(built.ok);
        REQUIRE(built.error.find("talud") != std::string::npos);
        CHECK_MESSAGE(has_failure(report, GeometryFailureKind::Separation),
                      "La separación real de 3.099 m deja solo 0.0495 m para cada talud.");
        // Con la proyección del pie, el hueco medido es el verdadero con las dos alineaciones
        // (sin ella, 3,101656 m en una; verificación 2, punto 1).
        CHECK(report.stats.min_gap == doctest::Approx(3.099).epsilon(1.0e-5));
    }
}

#if defined(_MSC_VER) && defined(_DEBUG)

// La CRT de Debug permite observar el tamaño de las reservas sin rechazarlas ni modificar el
// asignador global del ejecutable. El observador se retira antes de usar las macros de doctest.
thread_local std::size_t largest_request = 0;
_CRT_ALLOC_HOOK previous_hook = nullptr;

int __cdecl observe_request(int type, void* data, std::size_t bytes, int block, long request,
                            const unsigned char* file, int line) {
    if (type == _HOOK_ALLOC && block == _NORMAL_BLOCK && bytes > largest_request) {
        largest_request = bytes;
    }
    return previous_hook ? previous_hook(type, data, bytes, block, request, file, line) : 1;
}

struct AllocationProbe {
    AllocationProbe() {
        largest_request = 0;
        previous_hook = _CrtSetAllocHook(observe_request);
    }
    ~AllocationProbe() { _CrtSetAllocHook(previous_hook); }
};

// Geometría exacta de un arco de R 6 con paso de 0,5 m. No incluye las prolongaciones.
// Para desfase d hay n-d parejas, con cuerda 12 |sen(d/24)|. Se cuentan en O(n) y sin vector.
std::uint64_t bad_pairs(std::uint64_t samples) {
    const rally::gen::GeometryLimits limits;
    std::uint64_t count = 0;
    for (std::uint64_t d = 1; d < samples; ++d) {
        const double offset = static_cast<double>(d);
        if (0.5 * offset > limits.pass_gap &&
            12.0 * rmath::abs(rmath::sin(offset / 24.0)) < 8.0 + limits.min_gap) {
            count += samples - d;
        }
    }
    return count;
}

// Los dos índices y los dos doubles de BadPair en e83549c, sin sobrecapacidad ni otros vectores.
constexpr std::uint64_t kPairBytes = 2 * sizeof(std::uint32_t) + 2 * sizeof(double);

std::string loop_text(int metres) {
    return flat_stage("arc " + std::to_string(metres) + " 6\n", metres);
}

std::size_t peak_request(const StageAxis& axis, bool include_pairs) {
    // Mismo eje y muestreo en el control. Solo cambia qué pares llegan a estudiarse.
    rally::gen::GeometryLimits limits;
    if (include_pairs) {
        REQUIRE(axis.length() <= 400.0);
    } else {
        limits.pass_gap =
            axis.length() + rally::sim::kStageEntryLength + rally::sim::kStageRunoffLength + 1.0;
    }
    GeometryReport report;
    {
        const AllocationProbe probe;
        report = validate_geometry(axis, limits);
    }
    const std::size_t peak = largest_request;
    REQUIRE(peak > 0);
    REQUIRE(has_failure(report, GeometryFailureKind::Loop));
    if (!include_pairs) {
        REQUIRE(report.stats.min_gap == rally::gen::GeometryStats::kNone);
    }
    MESSAGE("B3 longitud=" << axis.length() << " m, con pares=" << include_pairs
                           << ", mayor reserva=" << peak
                           << " B, muestras=" << report.stats.samples);
    return peak;
}

bool allocates_pair_list(int metres) {
    const StageAxis axis = read_axis(loop_text(metres));
    const auto control = peak_request(axis, false);
    const auto peak = peak_request(axis, true);
    const auto pairs = bad_pairs(2ULL * metres);
    MESSAGE("B3 prefijo=" << metres << " m, pares del arco=" << pairs
                          << ", carga mínima=" << pairs * kPairBytes << " B");
    return control < pairs * kPairBytes && peak >= pairs * kPairBytes;
}

TEST_CASE("geometry_validator: B3 a 30 km loop keeps its pair list in budget, calculated bound") {
    const std::string text = loop_text(30000);
    const StageAxis axis = read_axis(text);
    REQUIRE(axis.length() == 30000.0);
    StageTrack track;
    const auto built = StageTrack::build(text, track);
    REQUIRE_FALSE(built.ok);
    REQUIRE(built.error.find("una vuelta") != std::string::npos);

    // Medir la misma planta con y sin los pares en dos prefijos seguros. En los 30 km,
    // solo el control sin pares se ejecuta de verdad en la capa 1. La cuenta es analítica.
    const bool small = allocates_pair_list(200);
    const bool large = allocates_pair_list(400);
    const bool stores_pairs = small && large;
    const auto without_pairs = peak_request(axis, false);
    const auto count = bad_pairs(static_cast<std::uint64_t>(axis.length() * 2.0));
    const auto required = count * kPairBytes;
    constexpr std::uint64_t kGameBudget = 3'000'000'000ULL; // docs/03, memoria de todo el juego
    MESSAGE("B3 build=" << built.error << " pares=" << count << " bytes por par=" << kPairBytes
                        << " cota si se materializan=" << required
                        << " B, presupuesto=" << kGameBudget << " B");
    const auto pair_list_bytes = stores_pairs ? required : without_pairs;
    CHECK_MESSAGE(pair_list_bytes <= kGameBudget,
                  "La lista de pares del arco por sí sola supera el presupuesto del juego.");
}
#endif

} // namespace
