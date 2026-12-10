// El aviso de red de la tablet (lote 10). Se alimenta con la medida de verdad (StateBuffer::quality
// con la red simulada de LinkSimulator y pausas del host), no con series de σ escritas a mano.

#include "net/protocol.h"
#include "net/state_buffer.h"
#include "platform/link_notice.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

using namespace rally::platform;
using namespace rally::net;

namespace {

constexpr double kSendDelay = 0.005;
constexpr double kFrame = 1.0 / 59.94; // sin ser múltiplo de los 30 Hz del envío

CarState line_state(std::uint32_t step) {
    CarState s;
    s.step = step;
    s.x = 20.0 * step / 240.0;
    s.vx = 20.0f;
    return s;
}

struct Outcome {
    double first_show = -1.0; // primera hora con aviso
    double shown_s = 0.0;     // tiempo con aviso
    bool by_variation = false;
    bool by_loss = false;
    double worst_sigma = 0.0;
    double worst_loss = 0.0;
};

// `pauses`: pares (paso del host en que empieza, duración) con los pasos congelados.
Outcome run(const Impairment& impairment, double seconds,
            const std::vector<std::pair<double, double>>& pauses = {}) {
    StateBuffer buffer;
    buffer.reset(0);
    LinkSimulator link;
    link.set(impairment, 20261210);
    LinkNotice notice;
    Outcome out;
    std::uint32_t next_step = 0;
    // El host cruza el paso `s` a la hora s / 240 más las pausas anteriores a ese paso.
    const auto host_time = [&pauses](std::uint32_t step) {
        double t = step / 240.0;
        for (const auto& p : pauses) {
            if (step / 240.0 >= p.first) {
                t += p.second;
            }
        }
        return t;
    };
    double prev = 0.0;
    for (int frame = 1; frame * kFrame <= seconds; ++frame) {
        const double now = frame * kFrame;
        while (host_time(next_step) + kSendDelay <= now) {
            link.submit(line_state(next_step), now); // llega en el fotograma, como Copilot::service
            next_step += 8;
        }
        CarState s;
        double release = 0.0;
        while (link.pop_ready(now, s, release)) {
            buffer.push(s, release);
        }
        const LinkQuality q = buffer.quality(now);
        const LinkNoticeState state = notice.update(now, q.valid, q.arrival_sigma_s, q.loss);
        if (state.show) {
            if (out.first_show < 0.0) {
                out.first_show = now;
            }
            out.shown_s += now - prev;
            out.by_variation = out.by_variation || state.variation;
            out.by_loss = out.by_loss || state.loss;
        }
        out.worst_sigma = std::max(out.worst_sigma, q.valid ? q.arrival_sigma_s : 0.0);
        out.worst_loss = std::max(out.worst_loss, q.valid ? q.loss : 0.0);
        prev = now;
    }
    return out;
}

} // namespace

TEST_CASE("link notice: no warning for a host pause of 0.3, 1 or 3 s") {
    for (const double pause : {0.3, 1.0, 3.0}) {
        const Outcome out = run(Impairment{}, 40.0, {{10.0, pause}});
        std::printf("link_notice: pausa %.1f s: sigma maxima %.0f ms, perdida maxima %.1f %%, "
                    "aviso %.1f s\n",
                    pause, out.worst_sigma * 1000.0, out.worst_loss * 100.0, out.shown_s);
        // La pausa sí hace subir σ por encima de 30 ms (si no, el test no mide nada)...
        CHECK(out.worst_sigma > kLinkSigmaLimitS);
        // ...pero no dura más que la ventana de medida, y el aviso no sale.
        CHECK(out.first_show < 0.0);
    }
}

TEST_CASE("link notice: no warning with 100 +- 20 ms and 1 % loss") {
    const Outcome out = run(Impairment{0.100, 0.020, 0.01}, 120.0);
    std::printf("link_notice: 100/20/1: sigma maxima %.1f ms, perdida maxima %.1f %%\n",
                out.worst_sigma * 1000.0, out.worst_loss * 100.0);
    CHECK(out.first_show < 0.0);
    CHECK(out.worst_sigma < kLinkSigmaLimitS);
}

TEST_CASE("link notice: the medium network warns by loss and the bad one by variation") {
    // La «media» de Z (100 ± 30 ms, 5 %): σ = 17 ms, la pérdida del 5 % pasa del 2 %.
    const Outcome medium = run(Impairment{0.100, 0.030, 0.05}, 60.0);
    CHECK(medium.first_show > 0.0);
    CHECK(medium.by_loss);
    CHECK_FALSE(medium.by_variation);
    // Sale tras la condición sostenida (6 s) y la medida válida (~1 s): ni antes ni mucho después.
    CHECK(medium.first_show >= kLinkHoldS);
    CHECK(medium.first_show < 20.0);
    // 250 ± 80 ms sin pérdida: σ = 46 ms, solo por variación.
    const Outcome jitter = run(Impairment{0.250, 0.080, 0.0}, 60.0);
    CHECK(jitter.first_show > 0.0);
    CHECK(jitter.by_variation);
    // (Con tanto jitter, estados que llegan fuera de la ventana de 5 s cuentan como perdidos en la
    // medida de red-casas: la pérdida sale distinta de 0 aunque la red no descarte nada.)
    // Y la «mala» de Z (con 20 % de pérdida), por las dos.
    const Outcome bad = run(Impairment{0.250, 0.080, 0.20}, 60.0);
    CHECK(bad.first_show > 0.0);
    CHECK(bad.by_variation);
    CHECK(bad.by_loss);
    // Solo pérdida (sin jitter) también avisa.
    const Outcome loss_only = run(Impairment{0.100, 0.0, 0.10}, 60.0);
    CHECK(loss_only.by_loss);
    CHECK_FALSE(loss_only.by_variation);
}

TEST_CASE("link notice: two pauses of 0.3 s three seconds apart are measured and reported") {
    // La ventana mezcla tres niveles de v: σ > 30 ms unos 8 s, más que los 6 s: el aviso puede
    // salir. Es un caso de dos pausas seguidas, no de una: se mide y se informa, no se prohíbe.
    const Outcome out = run(Impairment{}, 40.0, {{10.0, 0.3}, {13.3, 0.3}});
    std::printf("link_notice: dos pausas de 0,3 s separadas 3 s: aviso %.1f s desde %.1f s\n",
                out.shown_s, out.first_show);
    CHECK(out.worst_sigma > kLinkSigmaLimitS);
}

TEST_CASE("link notice: it needs a valid measurement, holds 6 s and clears after 3 s") {
    LinkNotice n;
    // Sin medida válida no hay aviso por mucho que valgan σ y la pérdida.
    for (double t = 0.0; t < 20.0; t += 0.1) {
        CHECK_FALSE(n.update(t, false, 1.0, 1.0).show);
    }
    n.reset();
    // Condición sostenida: sale a los 6 s exactos y no antes.
    CHECK_FALSE(n.update(0.0, true, 0.05, 0.0).show);
    CHECK_FALSE(n.update(5.9, true, 0.05, 0.0).show);
    CHECK(n.update(6.0, true, 0.05, 0.0).show);
    // Un corte corto no lo quita; 3 s sin condición sí.
    CHECK(n.update(7.0, true, 0.01, 0.0).show);
    CHECK(n.update(9.9, true, 0.01, 0.0).show);
    CHECK_FALSE(n.update(10.0, true, 0.01, 0.0).show);
    // Con corte, la cuenta de los 6 s empieza de nuevo.
    CHECK_FALSE(n.update(11.0, true, 0.05, 0.0).show);
    CHECK_FALSE(n.update(12.0, true, 0.01, 0.0).show);
    CHECK_FALSE(n.update(13.0, true, 0.05, 0.0).show);
    CHECK_FALSE(n.update(18.9, true, 0.05, 0.0).show);
    CHECK(n.update(19.0, true, 0.05, 0.0).show);
    // Los límites son estrictos (30 ms y 2 %).
    n.reset();
    CHECK_FALSE(n.update(0.0, true, kLinkSigmaLimitS, kLinkLossLimit).show);
    CHECK_FALSE(n.update(10.0, true, kLinkSigmaLimitS, kLinkLossLimit).show);
}

TEST_CASE("link notice: the texts") {
    CHECK(link_notice_short() == "red inestable");
    CHECK(link_notice_text(0.046, 0.05) == "red inestable: variación 46 ms, pérdida 5 %");
}
