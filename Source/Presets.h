#pragma once
#include <vector>
#include <string>

// escala: 0 Cromatica, 1 Maior, 2 Menor, 3 Pent Maior, 4 Pent Menor, 5 Blues, 6 Nota unica
// harmTipo: 0 Off, 1 Terca, 2 Quinta, 3 Oitava acima, 4 Oitava abaixo, 5 Acorde
struct VPreset { const char* name; float vel, inten, tom, vib, mix, harm; int harmTipo, escala; };

inline const std::vector<VPreset>& getPresets()
{
    static const std::vector<VPreset> p = {
        { "Natural - Suave",       25,  70,   0,  0, 100,  0, 0, 0 },
        { "Natural - Medio",      50,  90,   0,  0, 100,  0, 0, 0 },
        { "Pop moderno",          75, 100,   0,  5, 100,  0, 0, 1 },
        { "Trap / T-Pain",       100, 100,   0, 10, 100,  0, 0, 2 },
        { "Robo",                100, 100,   0,  0, 100,  0, 0, 6 },
        { "Robo grave",          100, 100, -12,  0, 100,  0, 0, 6 },
        { "Robo agudo",          100, 100,  12,  0, 100,  0, 0, 6 },
        { "Ciborgue",            100, 100,   0,  0, 100, 40, 2, 4 },
        { "Voz grossa",           40,  60,  -5,  0, 100,  0, 0, 0 },
        { "Voz fina",             40,  60,   5,  0, 100,  0, 0, 0 },
        { "Dueto (terca)",        50,  90,   0,  5, 100, 60, 1, 1 },
        { "Coro (acorde)",        45,  90,   0, 10, 100, 70, 5, 1 },
        { "Oitava acima",         50,  90,   0,  0, 100, 60, 3, 0 },
        { "Oitava abaixo",        50,  90,   0,  0, 100, 60, 4, 0 },
        { "Sertanejo",            60,  90,   0, 20, 100, 50, 1, 1 },
        { "Gospel",               45,  85,   0, 30, 100, 55, 5, 1 },
        { "Lo-fi",                20,  50,   0, 40,  80,  0, 0, 0 }
    };
    return p;
}
