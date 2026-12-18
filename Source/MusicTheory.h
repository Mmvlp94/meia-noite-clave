#pragma once
// Nomes de notas e escalas (sem dependencia do JUCE, para poder testar isolado)
#include <array>
#include <cmath>
#include <string>

namespace mt
{
    // Nomes em portugues (UTF-8) e cifra
    inline const char* namePt (int pc)
    {
        static const char* n[12] = { "D\xc3\xb3", "D\xc3\xb3#", "R\xc3\xa9", "R\xc3\xa9#", "Mi", "F\xc3\xa1",
                                     "F\xc3\xa1#", "Sol", "Sol#", "L\xc3\xa1", "L\xc3\xa1#", "Si" };
        return n[((pc % 12) + 12) % 12];
    }

    inline const char* nameLetter (int pc)
    {
        static const char* n[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return n[((pc % 12) + 12) % 12];
    }

    inline int wrap12 (int v) { return ((v % 12) + 12) % 12; }

    // Grafia com bemol (Sib, Mib...)
    inline const char* namePtFlat (int pc)
    {
        static const char* n[12] = { "D\xc3\xb3", "R\xc3\xa9" "b", "R\xc3\xa9", "Mib", "Mi", "F\xc3\xa1",
                                     "Solb", "Sol", "L\xc3\xa1" "b", "L\xc3\xa1", "Sib", "Si" };
        return n[((pc % 12) + 12) % 12];
    }

    inline const char* nameLetterFlat (int pc)
    {
        static const char* n[12] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
        return n[((pc % 12) + 12) % 12];
    }

    // Tons escritos com bemois: F Bb Eb Ab Db maior; Dm Gm Cm Fm Bbm Ebm
    inline bool keyUsesFlats (int tonic, bool minor)
    {
        const int t = ((tonic % 12) + 12) % 12;
        return minor ? (t == 2 || t == 7 || t == 0 || t == 5 || t == 10 || t == 3)
                     : (t == 5 || t == 10 || t == 3 || t == 8 || t == 1);
    }

    inline const char* namePtK (int pc, bool flats)    { return flats ? namePtFlat (pc) : namePt (pc); }
    inline const char* nameLetterK (int pc, bool flats) { return flats ? nameLetterFlat (pc) : nameLetter (pc); }

    // nota MIDI (fracionaria) a partir da frequencia, com La4 = 440 Hz
    inline double midiFromHz (double hz) { return 69.0 + 12.0 * std::log2 (hz / 440.0); }
    inline double hzFromMidi (double m)  { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); }

    // Escala como mascara de 12 bits (bit 0 = tonica)
    struct Scale { const char* name; std::array<int, 12> on; };

    inline const Scale& majorScale() { static const Scale s { "Maior", { 1,0,1,0,1,1,0,1,0,1,0,1 } }; return s; }
    inline const Scale& minorScale() { static const Scale s { "Menor", { 1,0,1,1,0,1,0,1,1,0,1,0 } }; return s; }

    inline bool inScale (const Scale& s, int tonic, int pc) { return s.on[(size_t) wrap12 (pc - tonic)] != 0; }

    // Nome do grau (intervalo a partir da tonica) para mostrar ao produtor
    inline const char* degreeName (int interval)
    {
        switch (wrap12 (interval))
        {
            case 0:  return "T\xc3\x94NICA";
            case 1:  return "2\xc2\xaa MENOR";
            case 2:  return "2\xc2\xaa";
            case 3:  return "3\xc2\xaa MENOR";
            case 4:  return "3\xc2\xaa MAIOR";
            case 5:  return "4\xc2\xaa";
            case 6:  return "TR\xc3\x8dTONO";
            case 7:  return "5\xc2\xaa";
            case 8:  return "6\xc2\xaa MENOR";
            case 9:  return "6\xc2\xaa MAIOR";
            case 10: return "7\xc2\xaa MENOR";
            default: return "7\xc2\xaa MAIOR";
        }
    }
}
