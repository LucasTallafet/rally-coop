#pragma once

#include <string>

namespace rally::platform {

// El aviso de red de la ventana del copiloto (lote 10): «la variación pasa de 30 ms o la pérdida
// del 2 %». Puro, sin reloj propio: el tiempo llega como argumento. Nunca se dibuja en el
// salpicadero ni en el panel del conductor.
//
// Usa σ de la llegada y la pérdida de la ventana de 5 s de StateBuffer::quality (las del
// copiloto), nunca LinkStats::rtt_variance_s. Una pausa del host, arrastrar su ventana o un
// fotograma largo dan σ alta durante unos 5 − P s tras reanudar, sin que la red tenga nada; y con
// una pérdida real del 1 %, el 6,5 % de las ventanas de 5 s pasa del 2 %. Por eso el aviso solo
// sale si la condición se cumple sin cortes más tiempo que la ventana de medida (6 s), y una vez
// salido se quita tras 3 s sin condición, para que no parpadee.
inline constexpr double kLinkSigmaLimitS = 0.030;
inline constexpr double kLinkLossLimit = 0.02;
inline constexpr double kLinkHoldS = 6.0;  // ventana de 5 s más 1 s de margen
inline constexpr double kLinkClearS = 3.0; // sin condición para quitarlo

struct LinkNoticeState {
    bool show = false;
    bool variation = false; // σ > 30 ms en este fotograma
    bool loss = false;      // pérdida > 2 % en este fotograma
};

class LinkNotice {
public:
    // Una vez por fotograma. `valid`: LinkQuality::valid (sin medida válida no hay aviso ni se
    // cuenta tiempo).
    LinkNoticeState update(double now_s, bool valid, double sigma_s, double loss);
    void reset() { *this = LinkNotice{}; }

private:
    bool bad_ = false;
    bool shown_ = false;
    double bad_since_ = 0.0;
    double good_since_ = 0.0;
};

// «red inestable» (en la tablet, que tiene poco sitio).
std::string link_notice_short();
// «red inestable: variación 46 ms, pérdida 5 %» (en la capa Indicator, con la tablet guardada).
std::string link_notice_text(double sigma_s, double loss);

} // namespace rally::platform
