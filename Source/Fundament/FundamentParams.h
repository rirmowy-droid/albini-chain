#pragma once
// Tabela parametrów Fundamentu: wspólna dla wtyczki, presetów i testów.

#include "FundamentEngine.h"
#include <cstring>

namespace fundament
{
struct ParamDef
{
    const char* id;
    const char* name;
    float min, max, def, step;
    const char* unit;
    Names choices;               // puste = suwak (UTF-8)
};

inline const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> defs = {
        { "in_gain",   "Wejście",        -18, 18, 0, 0.1f, "dB", {} },
        { "lowcut",    "Low cut",         20, 60, 30, 1, "Hz", {} },
        { "comp",      "Kompresja",        0, 1, 0.25f, 0.01f, "", {} },
        { "clank",     "Klekot",           0, 10, 0, 0.1f, "dB", {} },
        { "audible",   "Słyszalność",      0, 1, 0.35f, 0.01f, "", {} },
        { "wah_mode",  "Kaczka",           0, 2, 0, 1, "", { "wył.", "ręczna", "auto" } },
        { "wah_pos",   "Kaczka poz.",      0, 1, 0.5f, 0.01f, "", {} },
        { "fuzz",      "Fuzz",             0, 1, 0, 0.01f, "", {} },
        { "boost",     "Boost",            0, 18, 0, 0.1f, "dB", {} },
        { "split",     "Podział",         35, 400, 35, 1, "Hz", {} },
        { "di_lvl",    "DI poziom",      -60, 6, -60, 0.1f, "dB", {} },
        { "cl_lvl",    "Czysty poziom",  -60, 6, 0, 0.1f, "dB", {} },
        { "cl_amp",    "Czysty wzm.",      0, 3, 0, 1, "", cleanAmpNames() },
        { "cl_drive",  "Czysty drive",     0, 1, 0.25f, 0.01f, "", {} },
        { "cl_bass",   "Bas",            -12, 12, 0, 0.1f, "dB", {} },
        { "cl_mid",    "Środek",         -12, 12, 0, 0.1f, "dB", {} },
        { "cl_treble", "Góra",           -12, 12, 0, 0.1f, "dB", {} },
        { "cl_cab",    "Czysty kolumna",   0, 9, 1, 1, "", cabNames() },
        { "cl_lowonly","Czysty tylko dół", 0, 1, 0, 1, "", { "pełne pasmo", "tylko dół" } },
        { "dt_lvl",    "Brudny poziom",  -60, 6, -60, 0.1f, "dB", {} },
        { "dt_amp",    "Brudny wzm.",      0, 2, 0, 1, "", dirtyAmpNames() },
        { "dt_drive",  "Brudny drive",     0, 1, 0.5f, 0.01f, "", {} },
        { "grunt",     "Grunt",            0, 2, 1, 1, "", gruntNames() },
        { "attack",    "Attack",           0, 2, 1, 1, "", attackNames() },
        { "dt_tone",   "Barwa",           -1, 1, 0, 0.01f, "", {} },
        { "dt_cab",    "Brudny kolumna",   0, 9, 2, 1, "", cabNames() },
        { "eq_low",    "EQ bas 80",      -12, 12, 0, 0.1f, "dB", {} },
        { "eq_lomid",  "EQ 500",         -12, 12, 0, 0.1f, "dB", {} },
        { "eq_himid",  "EQ 2.5k",        -12, 12, 0, 0.1f, "dB", {} },
        { "eq_high",   "EQ góra 5k",     -12, 12, 0, 0.1f, "dB", {} },
        { "out_gain",  "Wyjście",        -24, 12, 0, 0.1f, "dB", {} },
    };
    return defs;
}

inline void setParam (Params& p, const char* id, float v)
{
    auto is = [id] (const char* s) { return std::strcmp (id, s) == 0; };
    const int iv = (int) std::lround (v);
    if (is ("in_gain")) p.inGain = v; else if (is ("lowcut")) p.lowCut = v; else if (is ("comp")) p.comp = v;
    else if (is ("clank")) p.clank = v; else if (is ("audible")) p.audible = v;
    else if (is ("wah_mode")) p.wahMode = iv; else if (is ("wah_pos")) p.wahPos = v;
    else if (is ("fuzz")) p.fuzz = v; else if (is ("boost")) p.boost = v;
    else if (is ("split")) p.split = v; else if (is ("di_lvl")) p.diLvl = v;
    else if (is ("cl_lvl")) p.clLvl = v; else if (is ("cl_amp")) p.clAmp = iv; else if (is ("cl_drive")) p.clDrive = v;
    else if (is ("cl_bass")) p.clBass = v; else if (is ("cl_mid")) p.clMid = v; else if (is ("cl_treble")) p.clTreble = v;
    else if (is ("cl_cab")) p.clCab = iv; else if (is ("cl_lowonly")) p.clLowOnly = iv != 0;
    else if (is ("dt_lvl")) p.dtLvl = v; else if (is ("dt_amp")) p.dtAmp = iv; else if (is ("dt_drive")) p.dtDrive = v;
    else if (is ("grunt")) p.grunt = iv; else if (is ("attack")) p.attack = iv; else if (is ("dt_tone")) p.dtTone = v;
    else if (is ("dt_cab")) p.dtCab = iv;
    else if (is ("eq_low")) p.eq[0] = v; else if (is ("eq_lomid")) p.eq[1] = v; else if (is ("eq_himid")) p.eq[2] = v; else if (is ("eq_high")) p.eq[3] = v;
    else if (is ("out_gain")) p.outGain = v;
    else jassertfalse;
}

inline Params defaultParams()
{
    Params p;
    for (auto& d : paramDefs()) setParam (p, d.id, d.def);
    return p;
}
} // namespace fundament
