#pragma once
#include <cmath>
#include <algorithm>

// Curvas originales: x = posición en el ciclo (0..1), devuelve ganancia (0..1).
namespace curves
{
constexpr int count = 16;

inline float smooth (float x, float a, float b)   // S entre a y b
{
    const float t = std::clamp ((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline float gain (int c, float x)
{
    x = std::clamp (x, 0.0f, 1.0f);
    switch (c)
    {
        case 0:  return smooth (x, 0.05f, 0.60f);                    // Clásica
        case 1:  return smooth (x, 0.02f, 0.45f);                    // Rápida
        case 2:  return smooth (x, 0.00f, 0.28f);                    // Corta
        case 3:  return smooth (x, 0.15f, 0.85f);                    // Larga
        case 4:  return x;                                           // Lineal
        case 5:  return std::sqrt (x);                               // Suave
        case 6:  return x * x;                                       // Bombeo
        case 7:  return x * x * x * x;                               // Profunda
        case 8:  return smooth (x, 0.25f, 0.60f);                    // Retrasada
        case 9:  return smooth (x, 0.40f, 0.75f);                    // Muy retrasada
        case 10: return std::pow (smooth (x, 0.0f, 0.7f), 0.5f);     // Redonda
        case 11: return std::pow (smooth (x, 0.0f, 0.9f), 2.0f);     // Lenta
        case 12: return 0.5f * smooth (x, 0.05f, 0.2f) + 0.5f * smooth (x, 0.5f, 0.65f); // Doble paso
        case 13: return smooth (x, 0.10f, 0.22f);                    // Puerta
        case 14: return 0.6f * smooth (x, 0.0f, 0.25f) + 0.4f * smooth (x, 0.55f, 1.0f); // Dos tiempos
        default: return 1.0f - std::pow (1.0f - x, 3.0f);            // Pegada
    }
}
}
