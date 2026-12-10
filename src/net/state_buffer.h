#pragma once

// Búfer de estados del copiloto (interpolación por número de paso) y red simulada. Sin ENet,
// sin reloj: el tiempo llega como argumento. push, sample y stats no reservan memoria.

#include "net/car_state.h"
#include "sim/pcg32.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace rally::net {

struct Pose {
    double x = 0, y = 0, z = 0;
    double qx = 0, qy = 0, qz = 0, qw = 1;
};

// Lo demás del estado a la hora del objetivo (salpicadero y volante del copiloto): la dirección
// interpolada, el resto del estado más cercano. Con un recolocado en medio, todo del estado que
// se está mostrando (no se mezcla ni se adelanta).
struct SampledState {
    float steer = 0;
    float boost_bar = 0;
    std::int8_t gear = 0;
    float rpm = 0;
    std::array<std::int8_t, 4> surface{{-1, -1, -1, -1}};
    std::array<float, 4> compression{};
    // Del host (StageRun), no del copiloto: s y t se interpolan por paso como la posición y se
    // extrapolan con la pendiente de dos estados del mismo recolocado (hasta 100 ms; después,
    // quietos); `on_road`, del estado más cercano. Sin tramo, 0, 0 y false.
    double s = 0, t = 0;
    bool on_road = false;
};

// Calidad de la llegada de los estados en una ventana (por defecto 5 s), medida sobre el mismo
// anillo. v = llegada·240 − paso: la diferencia entre el reloj del copiloto y los pasos del host
// más el retardo de cada paquete. Sin un reloj compartido, la latencia de ida no se puede medir:
// `arrival_mean_s` es el retraso medio sobre el paquete más rápido de la ventana, no la latencia.
struct LinkQuality {
    bool valid = false;           // 30 estados o más en la ventana (≈ 1 s)
    int samples = 0;              // estados con llegada en la ventana
    double arrival_mean_s = 0.0;  // media de v menos el mínimo de v (s)
    double arrival_sigma_s = 0.0; // desviación típica de v (s): lo que sufre la interpolación
    // Pasos de cadencia que faltan entre el primero y el último de la ventana, sobre los que
    // tocaban. Un fotograma largo del host cuenta como pérdida.
    double loss = 0.0;
};

struct BufferStats {
    std::uint64_t received = 0; // estados aceptados
    std::uint64_t missing = 0;  // pasos de cadencia (paso / 8) que el host no mandó o se perdieron
    std::uint64_t late = 0;     // llegados con un paso menor que el máximo visto
    // Edad del último estado respecto al paso estimado del host (s). Sano: < 0,1 s.
    double delay_s = 0.0;
    bool extrapolating = false;  // el objetivo está más allá del último estado
    std::uint32_t host_step = 0; // paso estimado del host ahora
};

// Anillo de tamaño fijo, ordenado por paso. Sin reset(generación) descarta todo: 0 es una
// generación real tras la vuelta de 255.
class StateBuffer {
public:
    static constexpr int kCapacity = 256; // 8,5 s a 30 Hz: cabe la ventana de medida de 5 s
    static constexpr double kDefaultDelay = 0.100; // s; local sin red simulada
    static constexpr double kQualityWindow = 5.0;  // s
    static constexpr int kQualityMinSamples = 30;  // estados para dar la medida por válida

    // Mundo nuevo: vacía el búfer y solo acepta estados de esa generación.
    void reset(std::uint8_t generation);
    // Descarta duplicados, de otra generación y anteriores al más viejo con el anillo lleno.
    void push(const CarState& state, double arrival_s);
    // false si aún no hay ningún estado.
    bool sample(double now_s, Pose& out) const;
    bool sample(double now_s, Pose& out, SampledState& extra) const;
    BufferStats stats(double now_s) const;
    // Paso del estado más nuevo (0 si no hay).
    std::uint32_t newest_step() const;
    int size() const { return count_; }

    // Retardo de interpolación en uso (s). Lo fija quien manda (net/buffer_policy.h); por defecto
    // 100 ms. Cambiarlo en marcha mueve el objetivo: el limitador de la política lo hace poco a
    // poco. El umbral con el que se detecta que el host se paró no depende de él.
    void set_delay(double delay_s) { delay_s_ = delay_s; }
    double delay_s() const { return delay_s_; }
    int delay_steps() const;
    // Llegada de los estados de los últimos `window_s` (sin reservas).
    LinkQuality quality(double now_s, double window_s = kQualityWindow) const;

    // Paso objetivo (con decimales) para `now_s`; solo para tests y diagnóstico.
    double target_step(double now_s) const;

private:
    struct Entry {
        CarState state;
        double arrival = 0.0;
    };
    double host_step_estimate(double now_s) const;
    // s y t del estado `i` seguidos `dt_steps` pasos con la pendiente del estado más nuevo del
    // mismo contador que esté a 8 pasos o más; sin él, quietos.
    void extrapolate_stage(int i, double dt_steps, SampledState& out) const;

    std::array<Entry, kCapacity> ring_{};
    int count_ = 0;
    bool active_ = false;
    std::uint8_t generation_ = 0;
    std::uint64_t received_ = 0;
    std::uint64_t missing_ = 0;
    std::uint64_t late_ = 0;
    std::int64_t max_index_ = -1;
    std::uint32_t max_step_ = 0;
    double delay_s_ = kDefaultDelay;
};

// Red simulada (tecla Z del copiloto): retiene cada estado hasta llegada + delay ± jitter y
// descarta una fracción `loss`. Solo afecta al canal no fiable.
struct Impairment {
    double delay_s = 0, jitter_s = 0, loss = 0;
};

class LinkSimulator {
public:
    static constexpr int kCapacity = 256;

    void set(const Impairment& impairment, std::uint64_t seed);
    void clear();
    // Recibe un estado en `now_s`: lo descarta (pérdida o anillo lleno) o lo retiene.
    void submit(const CarState& state, double now_s);
    // Saca el retenido con menor hora de salida si ya ha llegado; false si no hay ninguno.
    bool pop_ready(double now_s, CarState& out, double& release_s);
    std::uint64_t dropped() const { return dropped_; }

private:
    struct Slot {
        bool used = false;
        double release = 0.0;
        CarState state;
    };
    std::array<Slot, kCapacity> slots_{};
    Impairment impairment_{};
    sim::Pcg32 rng_{1, 1};
    std::uint64_t dropped_ = 0;
};

} // namespace rally::net
