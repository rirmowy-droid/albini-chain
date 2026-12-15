#pragma once
// Presety Fundamentu. Każdy preset zaczyna od wartości domyślnych i nadpisuje tylko podane parametry.
// Wartości w jednostkach parametrów (dB, Hz, 0..1, indeks wyboru).

#include <vector>
#include <utility>

namespace fundament
{
struct Preset
{
    const char* name;
    const char* group;
    const char* hint;
    std::vector<std::pair<const char*, float>> values;
};

// indeksy: kolumny 0 brak,1 8x10,2 4x10,3 1x15,4 4x15 z rogiem,5 4x12,6 1x15+4x12,7 4x15+4x12,8 IR A,9 IR B
// czyste wzm.: 0 klasyczna,1 Bassman,2 tranzystor jasny,3 Mesa; brudne: 0 CMOS,1 Plexi,2 stack gitarowy
// kaczka: 0 wył.,1 ręczna,2 auto; grunt 0 cienki,1 surowy,2 gruby; attack 0 ciemny,1 płaski,2 ostry
inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list = {
        { "Czysty start", "Start", "Lampa klasyczna na 8x10, bez przesteru. Punkt wyjścia.",
          { { "out_gain", -2.0f } } },

        // ---- Death / Opeth
        { "Human 1991", "Death / Opeth",
          "Rickenbacker przez lampę i 8x10, lekki nalot, środek do przodu. Brzmienie z Morrisound.",
          { { "comp", 0.35f }, { "clank", 2.0f }, { "cl_drive", 0.35f }, { "cl_mid", 3.0f }, { "cl_treble", 1.5f },
            { "dt_lvl", -14.0f }, { "dt_amp", 0 }, { "dt_drive", 0.35f }, { "split", 220.0f },
            { "eq_lomid", 1.5f }, { "eq_himid", 1.0f }, { "out_gain", -6.0f } } },
        { "Individual Thought Patterns", "Death / Opeth",
          "Czytelny, mięsisty bas pod progresywne partie (też fretless). Wyraźny warkot w średnicy.",
          { { "comp", 0.45f }, { "clank", 1.0f }, { "cl_drive", 0.3f }, { "cl_bass", 1.5f }, { "cl_mid", 4.5f }, { "cl_treble", 0.0f },
            { "dt_lvl", -12.0f }, { "dt_amp", 0 }, { "dt_drive", 0.3f }, { "grunt", 0 }, { "attack", 1 }, { "split", 250.0f },
            { "eq_lomid", 2.0f }, { "eq_himid", 1.5f }, { "out_gain", -6.5f } } },
        { "Blackwater Park", "Death / Opeth",
          "Jazz Bass przy mostku przez lampę: ziemisty, organiczny, prawie bez przesteru.",
          { { "comp", 0.3f }, { "cl_amp", 1 }, { "cl_cab", 1 }, { "cl_drive", 0.25f }, { "cl_bass", 2.0f }, { "cl_mid", 2.5f }, { "cl_treble", -1.0f },
            { "eq_low", 1.0f }, { "eq_high", -1.5f }, { "out_gain", -4.5f } } },
        { "Sorceress", "Death / Opeth",
          "Lampa w stylu Super Bassmana na 8x10, ciepło, lekko podgrzane.",
          { { "comp", 0.25f }, { "cl_amp", 1 }, { "cl_cab", 1 }, { "cl_drive", 0.45f }, { "cl_bass", 2.5f }, { "cl_mid", 3.0f }, { "cl_treble", -2.0f },
            { "eq_lomid", 1.0f }, { "eq_high", -2.0f }, { "out_gain", -5.5f } } },
        { "Nowoczesny split", "Death / Opeth",
          "Czysty dół z DI + kostka CMOS na górze od 250 Hz. Do szybkich, technicznych riffów.",
          { { "comp", 0.5f }, { "di_lvl", 0.0f }, { "split", 250.0f }, { "cl_lvl", -60.0f },
            { "dt_lvl", -2.0f }, { "dt_amp", 0 }, { "dt_drive", 0.6f }, { "grunt", 0 }, { "attack", 2 }, { "dt_cab", 1 },
            { "eq_lomid", -2.0f }, { "eq_himid", 2.0f }, { "out_gain", -9.0f } } },

        // ---- Iron Maiden
        { "Galop", "Iron Maiden",
          "P-bas na płaskich strunach, nisko ustawione struny: dużo góry, klekot, mocny kompresor. Tranzystor, czysto.",
          { { "comp", 0.65f }, { "clank", 8.0f }, { "cl_amp", 2 }, { "cl_cab", 4 }, { "cl_drive", 0.15f },
            { "cl_bass", -2.0f }, { "cl_mid", 3.0f }, { "cl_treble", 7.0f }, { "di_lvl", -12.0f }, { "split", 35.0f },
            { "eq_low", -1.0f }, { "eq_himid", 2.0f }, { "eq_high", 2.0f }, { "out_gain", 0.0f } } },

        // ---- Metallica
        { "Kill 'Em All", "Metallica",
          "Rickenbacker w fuzz i kaczkę (ręczna, w połowie), lampa Mesa na 1x15 + 4x12.",
          { { "comp", 0.3f }, { "wah_mode", 1 }, { "wah_pos", 0.45f }, { "fuzz", 0.45f },
            { "cl_amp", 3 }, { "cl_cab", 6 }, { "cl_drive", 0.45f }, { "cl_mid", 2.0f }, { "cl_treble", 2.0f },
            { "eq_lomid", 1.0f }, { "out_gain", -5.0f } } },
        { "Ride the Lightning", "Metallica",
          "Bez fuzzu: boost przesterowuje wejście lampy Mesa, kolumny 1x15 + 4x12, kompresor jak CS-1.",
          { { "comp", 0.45f }, { "boost", 9.0f }, { "cl_amp", 3 }, { "cl_cab", 6 }, { "cl_drive", 0.55f },
            { "cl_bass", 1.0f }, { "cl_mid", 3.0f }, { "cl_treble", 2.5f }, { "eq_himid", 1.5f }, { "out_gain", -5.5f } } },
        { "Pulling Teeth (solo)", "Metallica",
          "Solówka: mocny fuzz i kaczka sterowana dynamiką gry.",
          { { "comp", 0.5f }, { "wah_mode", 2 }, { "wah_pos", 0.5f }, { "fuzz", 0.6f }, { "boost", 4.0f },
            { "cl_amp", 3 }, { "cl_cab", 6 }, { "cl_drive", 0.5f }, { "cl_mid", 3.0f }, { "cl_treble", 3.0f }, { "out_gain", -6.0f } } },
        { "Black Album", "Metallica",
          "Aktywny P/J przez lampę na 8x10: dużo dołu, czysty, równy, lekko nasycony.",
          { { "comp", 0.55f }, { "clank", 2.0f }, { "cl_drive", 0.3f }, { "cl_bass", 4.0f }, { "cl_mid", 1.0f }, { "cl_treble", 2.0f },
            { "di_lvl", -10.0f }, { "split", 120.0f }, { "eq_low", 2.0f }, { "eq_lomid", -1.5f }, { "out_gain", -4.0f } } },
        { "Trujillo", "Metallica",
          "Lampa na 8x10 + równoległy gitarowy przester na 4x12 od 200 Hz + DI na dole.",
          { { "comp", 0.45f }, { "clank", 2.0f }, { "di_lvl", -8.0f }, { "split", 200.0f },
            { "cl_drive", 0.4f }, { "cl_bass", 2.0f }, { "cl_mid", 2.0f },
            { "dt_lvl", -8.0f }, { "dt_amp", 2 }, { "dt_drive", 0.4f }, { "dt_cab", 5 }, { "grunt", 1 }, { "out_gain", -6.5f } } },
        { "St. Anger (trzy ślady)", "Metallica",
          "Trzy ślady naraz: DI, lampa na 8x10 i Plexi na 4x10 do przesteru.",
          { { "comp", 0.5f }, { "di_lvl", -6.0f }, { "split", 35.0f }, { "cl_drive", 0.4f }, { "cl_lvl", -3.0f },
            { "dt_lvl", -6.0f }, { "dt_amp", 1 }, { "dt_drive", 0.65f }, { "dt_cab", 2 }, { "grunt", 1 },
            { "eq_himid", 1.5f }, { "out_gain", -8.0f } } },

        // ---- Rock
        { "Motor (Lemmy)", "Rock",
          "Rickenbacker przez Marshall Super Bass: bas na zero, prezencja i środek w górę, pełne pasmo w przester. Kolumny 4x15 + 4x12.",
          { { "comp", 0.2f }, { "di_lvl", -60.0f }, { "cl_lvl", -60.0f }, { "split", 35.0f },
            { "dt_lvl", 0.0f }, { "dt_amp", 1 }, { "dt_drive", 0.7f }, { "dt_cab", 7 }, { "grunt", 2 }, { "attack", 2 }, { "dt_tone", 0.4f },
            { "eq_low", -2.0f }, { "eq_lomid", 2.0f }, { "out_gain", -9.0f } } },
        { "Sabbath (Geezer)", "Rock",
          "Bas przez gitarowy wzmacniacz i 4x12: gęsty, ciemny, przybrudzony, góra przycięta.",
          { { "comp", 0.3f }, { "di_lvl", -6.0f }, { "cl_lvl", -60.0f }, { "split", 90.0f },
            { "dt_lvl", 0.0f }, { "dt_amp", 2 }, { "dt_drive", 0.22f }, { "dt_cab", 5 }, { "grunt", 2 }, { "attack", 0 }, { "dt_tone", -0.5f },
            { "eq_high", -3.0f }, { "out_gain", -5.0f } } },
        { "Rick-O-Sound (Squire)", "Rock",
          "Sygnał rozdzielony: dół do basowej lampy na 8x10, góra do gitarowego crunchu na 4x12. Kłujący klekot.",
          { { "comp", 0.45f }, { "clank", 5.0f }, { "split", 300.0f }, { "cl_lowonly", 1 }, { "cl_drive", 0.3f },
            { "dt_lvl", -3.0f }, { "dt_amp", 1 }, { "dt_drive", 0.4f }, { "dt_cab", 5 }, { "attack", 2 }, { "dt_tone", 0.3f },
            { "eq_high", 1.5f }, { "out_gain", -11.0f } } },
        { "Klasyczny rock P-bas", "Rock",
          "P-bas przez lampę na 8x10, środek do przodu, lekko podgrzany. Rock w stylu lat 70. i 80.",
          { { "comp", 0.4f }, { "cl_drive", 0.4f }, { "cl_bass", 1.0f }, { "cl_mid", 4.0f }, { "cl_treble", -1.0f },
            { "eq_lomid", 1.5f }, { "eq_high", -1.0f }, { "out_gain", -5.0f } } },
        { "Hysteria", "Def Leppard / hard rock 80.",
          "Bas grany kostką, prawie wprost do stołu: mocna kompresja jak z małego Rockboxa, czysto, jasno, gładko.",
          { { "comp", 0.75f }, { "clank", 3.0f }, { "di_lvl", -4.0f }, { "split", 35.0f },
            { "cl_amp", 2 }, { "cl_cab", 0 }, { "cl_lvl", -4.0f }, { "cl_drive", 0.15f }, { "cl_bass", 1.0f }, { "cl_mid", 1.0f }, { "cl_treble", 3.0f },
            { "eq_low", 1.5f }, { "eq_lomid", -2.0f }, { "eq_himid", 2.0f }, { "eq_high", 1.5f }, { "out_gain", -1.0f } } },
        { "Pyromania", "Def Leppard / hard rock 80.",
          "Wcześniejszy, bardziej wzmacniaczowy Def Leppard: kostka, lampa na 8x10 z lekkim przesterem, kompresja.",
          { { "comp", 0.6f }, { "clank", 3.0f }, { "cl_drive", 0.45f }, { "cl_mid", 2.5f }, { "cl_treble", 2.0f },
            { "dt_lvl", -16.0f }, { "dt_amp", 1 }, { "dt_drive", 0.4f }, { "dt_cab", 2 }, { "split", 200.0f },
            { "eq_himid", 1.5f }, { "out_gain", -6.0f } } },
        { "Hair metal (kostka)", "Def Leppard / hard rock 80.",
          "Hard rock z lat 80. (Bon Jovi, Whitesnake, Mötley Crüe): P/J z kostką, lampa z nalotem, ostra góra, równy poziom.",
          { { "comp", 0.6f }, { "clank", 4.0f }, { "cl_drive", 0.5f }, { "cl_bass", 1.0f }, { "cl_mid", 2.0f }, { "cl_treble", 3.0f },
            { "dt_lvl", -12.0f }, { "dt_amp", 0 }, { "dt_drive", 0.45f }, { "attack", 2 }, { "split", 180.0f },
            { "eq_lomid", -1.0f }, { "eq_himid", 2.0f }, { "out_gain", -7.5f } } },
        { "Hard rock AC/DC", "Def Leppard / hard rock 80.",
          "Prosty, czysty P-bas grany kostką na ósemkach: lampa na 8x10, bez ozdobników, środek w przód.",
          { { "comp", 0.5f }, { "clank", 2.0f }, { "cl_drive", 0.3f }, { "cl_bass", 1.0f }, { "cl_mid", 3.5f }, { "cl_treble", 0.5f },
            { "eq_lomid", 1.5f }, { "out_gain", -4.0f } } },
        { "Garażowy fuzz", "Rock",
          "Brudny, gruby fuzz z domieszką czystego dołu, kolumna 4x10.",
          { { "comp", 0.3f }, { "fuzz", 0.6f }, { "cl_amp", 0 }, { "cl_cab", 2 }, { "cl_drive", 0.4f }, { "cl_mid", 2.0f }, { "out_gain", -6.0f } } },
    };
    return list;
}
} // namespace fundament
