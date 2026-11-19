// controles (lote 8): recolocar mantenido 0,4 s, contado en pasos. Sin ventana ni mando.
#include "platform/reset_hold.h"

#include <doctest/doctest.h>

using namespace rally::platform;

namespace {

// Mantiene `frames` fotogramas de `steps` pasos; devuelve cuántos pulsos (flancos del bit).
struct Run {
    ResetHold hold;
    int pulses = 0;
    bool previous = false;
    void frame(bool down, int steps, bool paused = false) {
        const bool bit = hold.update(down, steps, paused);
        pulses += (bit && !previous) ? 1 : 0;
        previous = bit;
    }
};

} // namespace

TEST_CASE("reset hold: 0.4 s are exactly 96 steps") {
    CHECK(kResetHoldSteps == 96);
    CHECK(kResetHoldS * 240.0 == doctest::Approx(96.0));
}

TEST_CASE("reset hold: 93 steps give no bit") {
    Run r;
    for (int i = 0; i < 93; ++i) {
        r.frame(true, 1);
    }
    CHECK(r.pulses == 0);
    CHECK(r.hold.count() == 93);
}

TEST_CASE("reset hold: 96 steps give one pulse") {
    Run r;
    for (int i = 0; i < 96; ++i) {
        r.frame(true, 1);
    }
    CHECK(r.pulses == 1);
}

TEST_CASE("reset hold: 0.39 s at 60 fps does not fire and 0.40 s does") {
    Run r;
    for (int i = 0; i < 23; ++i) {
        r.frame(true, 4); // 92 pasos
    }
    CHECK(r.pulses == 0);
    r.frame(true, 4); // 96
    CHECK(r.pulses == 1);
    // A 30 fps: 12 fotogramas de 8 pasos.
    Run slow;
    for (int i = 0; i < 11; ++i) {
        slow.frame(true, 8);
    }
    CHECK(slow.pulses == 0);
    slow.frame(true, 8);
    CHECK(slow.pulses == 1);
}

TEST_CASE("reset hold: held for 2 s gives a single pulse, a single frame of bit") {
    ResetHold hold;
    int high = 0;
    for (int i = 0; i < 120; ++i) { // 480 pasos = 2 s
        high += hold.update(true, 4, false) ? 1 : 0;
    }
    CHECK(high == 1);
}

TEST_CASE("reset hold: releasing at step 95 and pressing again starts from zero") {
    Run r;
    for (int i = 0; i < 95; ++i) {
        r.frame(true, 1);
    }
    r.frame(false, 1);
    CHECK(r.hold.count() == 0);
    r.frame(true, 1);
    CHECK(r.hold.count() == 1);
    CHECK(r.pulses == 0);
}

TEST_CASE("reset hold: frames without steps do not add and the pulse frame has steps") {
    Run r;
    for (int i = 0; i < 1000; ++i) {
        r.frame(true, 0);
    }
    CHECK(r.hold.count() == 0);
    CHECK(r.pulses == 0);
    for (int i = 0; i < 95; ++i) {
        r.frame(true, 1);
        r.frame(true, 0);
    }
    CHECK(r.pulses == 0);
    r.frame(true, 1);
    CHECK(r.pulses == 1);
}

TEST_CASE("reset hold: the pause does not count and sends the count back to zero") {
    Run r;
    for (int i = 0; i < 50; ++i) {
        r.frame(true, 1);
    }
    r.frame(true, 4, true);
    CHECK(r.hold.count() == 0);
    for (int i = 0; i < 200; ++i) {
        r.frame(true, 4, true);
    }
    CHECK(r.pulses == 0);
    CHECK_FALSE(r.hold.active());
}

TEST_CASE("reset hold: keyboard and pad at once are a single count") {
    // La demo pasa el OR de los dos: 48 pasos con cada uno no suman 96.
    ResetHold hold;
    bool bit = false;
    for (int i = 0; i < 48; ++i) {
        bit = hold.update(true, 1, false) || bit; // teclado y mando a la vez: una cuenta
    }
    CHECK_FALSE(bit);
    CHECK(hold.count() == 48);
}

TEST_CASE("reset hold: a pad that disconnects counts as released") {
    Run r;
    for (int i = 0; i < 60; ++i) {
        r.frame(true, 1);
    }
    r.frame(false, 1); // sin mando, su botón vale falso
    CHECK(r.hold.count() == 0);
}

TEST_CASE("reset hold: still held after the reset there is no second one, even in a new world") {
    Run r;
    for (int i = 0; i < 96; ++i) {
        r.frame(true, 1);
    }
    CHECK(r.pulses == 1);
    // Mundo reconstruido (1, F2 o K) con R mantenida, también tras una pausa: ni bit ni anillo.
    for (int i = 0; i < 400; ++i) {
        r.frame(true, 1, i % 100 == 0);
    }
    CHECK(r.pulses == 1);
    CHECK_FALSE(r.hold.active());
    // Soltar y volver a mantener sí da otra.
    r.frame(false, 1);
    for (int i = 0; i < 96; ++i) {
        r.frame(true, 1);
    }
    CHECK(r.pulses == 2);
}
