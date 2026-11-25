#pragma once

namespace rally::platform {

// Rejilla cercana alrededor del ojo (la de ZoneDraw): la parte que se puede
// probar sin ventana. Cada celda del mundo lleva su altura, el microrrelieve h y la superficie;
// la malla de la GPU interpola la altura entre vértices de la rejilla (kNearSpacing) y apaga h
// entre kNearFadeStart y kNearRadius.

// Una celda de la textura de la rejilla. `valid` 0 marca un hueco (sin suelo): el triángulo
// que lo tiene como vértice de arranque no se dibuja.
struct NearTexel {
    float height = 0.0f;  // altura del suelo, en el mundo
    float micro = 0.0f;   // h: microrrelieve
    float surface = 0.0f; // índice de sim::Surface
    float valid = 1.0f;
};

} // namespace rally::platform
