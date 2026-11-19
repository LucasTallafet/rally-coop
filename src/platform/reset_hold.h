#pragma once

#include "platform/fixed_step_clock.h"

namespace rally::platform {

// Recolocar mantenido (lote 8, controles; `05`, 2026-11-16): R o el botón de arriba de la cara
// derecha, mantenido 0,4 s. Soltar antes no hace nada. Se cuenta en pasos de física, no en dt de
// coma flotante (24 × 1/60 puede quedarse en 0,39999…): 0,4 s × 240 = 96 pasos exactos. Vive en la
// plataforma: la simulación sigue viendo el mismo bit (kButtonReset), en un solo fotograma.
inline constexpr double kResetHoldS = 0.4;
inline constexpr int kResetHoldSteps = 96;
static_assert(kResetHoldSteps == static_cast<int>(kResetHoldS * kStepsPerSecond + 0.5),
              "0,4 s en pasos");

class ResetHold {
public:
    // Una vez por fotograma. `down`: R o el botón del mando, mantenidos (el OR de los dos: una sola
    // cuenta); `steps`: pasos de este fotograma; `paused`: el reloj sigue dando pasos en pausa pero
    // la simulación los descarta, así que no cuentan. Devuelve el bit de recolocar de este
    // fotograma: un pulso, solo en el fotograma que cruza el umbral (que siempre tiene pasos). Tras
    // disparar da 0 hasta soltar: ni una segunda recolocación con R aún mantenida, ni un flanco
    // nuevo en un mundo reconstruido (la simulación lo detecta contra los botones del paso
    // anterior, que valen 0 en un mundo nuevo).
    bool update(bool down, int steps, bool paused);

    int count() const { return count_; }
    // El anillo: se ve mientras se cuenta y se oculta al disparar.
    bool active() const { return !fired_ && count_ > 0; }
    float fraction() const {
        return static_cast<float>(count_) / static_cast<float>(kResetHoldSteps);
    }

private:
    int count_ = 0;
    bool fired_ = false;
};

} // namespace rally::platform
