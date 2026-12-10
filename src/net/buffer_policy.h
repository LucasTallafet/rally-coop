#pragma once

// Política del búfer de interpolación del copiloto (lote 10, red-casas). Funciones puras y un
// limitador; sin ENet, sin reloj (el tiempo llega como argumento) y sin reservas.
//
// Por qué 4σ + un intervalo: la referencia del reloj (StateBuffer::host_step_estimate) es el
// paquete más rápido de los últimos 2 s, así que el búfer tiene que cubrir la distancia entre
// ese mínimo y los más tardíos (≈ 3-4σ) más el intervalo de envío. Con 2σ, la red simulada de
// 100 ± 20 ms daba 60 ms y extrapolaba ≈ 15 % de los fotogramas; con 4σ + 33,3 ms da 83 ms.

#include "net/state_buffer.h"

#include <optional>

namespace rally::net {

inline constexpr double kBufferMin = 0.060;                // s (docs/05: 60-150 ms)
inline constexpr double kBufferMax = 0.150;                // s
inline constexpr double kBufferLocal = 0.100;              // s: local sin red simulada
inline constexpr double kBufferSendInterval = 8.0 / 240.0; // s entre estados (30 Hz)
inline constexpr double kBufferSigmaFactor = 4.0;
// Velocidad máxima de cambio. 5 ms/s = ver el coche un 0,5 % más lento o más rápido, que no se
// nota; de 60 a 150 ms tarda 18 s (mientras tanto extrapola). Un salto de 50 ms a 30 m/s sería
// de 1,5 m.
inline constexpr double kBufferSlewPerSecond = 0.005;
inline constexpr double kBufferMaxDt = 0.5; // s: un fotograma largo no da un salto

enum class BufferMode {
    Fixed,   // el valor del jugador
    Local,   // copiloto local sin red simulada
    Auto,    // a partir de la medida
    Holding, // sin medida válida (pocos estados): se mantiene el valor
};

struct BufferInputs {
    bool local = true;           // el host está en bucle local
    bool impairment = false;     // hay red simulada (cualquier campo de Impairment distinto de 0)
    std::optional<double> fixed; // valor fijo del jugador (s)
};

struct BufferTarget {
    double delay_s = kBufferLocal;
    BufferMode mode = BufferMode::Local;
};

// Objetivo del búfer. `current_s`: el que hay ahora (es el objetivo si no hay medida válida).
BufferTarget buffer_target(const LinkQuality& quality, const BufferInputs& inputs,
                           double current_s);
// clamp(4σ + 1 intervalo; 60; 150) ms.
double auto_buffer_s(double sigma_s);

// Limitador: el valor en uso se acerca al objetivo a kBufferSlewPerSecond como mucho, también
// en los cambios de modo y del valor fijo. Solo `reset` salta (una conexión nueva).
class DelayController {
public:
    explicit DelayController(double initial_s = kBufferLocal) : current_(initial_s) {}
    void reset(double initial_s = kBufferLocal) {
        current_ = initial_s;
        have_time_ = false;
    }
    // Una vez por fotograma. Devuelve el valor en uso.
    double update(double now_s, double target_s);
    double current() const { return current_; }

private:
    double current_;
    double last_ = 0.0;
    bool have_time_ = false;
};

} // namespace rally::net
