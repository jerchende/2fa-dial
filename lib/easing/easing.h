#pragma once

// Ease-Out-Cubic fuer UI-Animationen: startet schnell, laeuft weich aus.
// Eingaben ausserhalb [0, 1] werden geklemmt. Pure Funktion, nativ testbar.
inline float easeOutCubic(float t) {
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    float inv = 1.0f - t;
    return 1.0f - inv * inv * inv;
}
