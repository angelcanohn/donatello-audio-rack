// Catálogo de módulos del rack: nombre, subtítulo, color y parámetros
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace rack {

enum class Type { Input = 0, Preamp, PitchFix, Sweet, Dual, Silk, Triple, Echo, Exciter, NoiseRed, Output, Quad, Limiter, HardTune, Doubler, SweetAir, Smooth, Glass, Smack, Delay, Count };
constexpr int kTypes = (int) Type::Count;
constexpr int kInstances = 4;          // copias máximas por tipo (parámetros reservados para la automatización del DAW)
constexpr int kMaxChain = 40;

struct ParamDef { const char* id; const char* name; float min, max, step, def; float skew = 1.f; bool isBool = false; int choiceSet = -1; };

struct TypeInfo
{
    Type type; const char* key; const char* name; const char* sub; juce::uint32 colour; int width; bool available; bool unique;
    std::vector<ParamDef> params;
};

inline const std::vector<TypeInfo>& catalog()
{
    static const std::vector<TypeInfo> C {
        { Type::Input,   "in", "INPUT", "", 0xff3ddbb4, 236, true, true, {
            { "gain", "Gain", -20, 20, 0.1f, 0 }, { "lcOn", "Low Cut On", 0, 1, 1, 0, 1, true }, { "lc", "Low Cut", 20, 2000, 1, 80, 0.3f },
            { "hcOn", "High Cut On", 0, 1, 1, 0, 1, true }, { "hc", "High Cut", 1000, 20000, 10, 20000, 0.4f },
            { "lcSl", "Low Cut Slope", 0, 2, 1, 0 }, { "hcSl", "High Cut Slope", 0, 2, 1, 0 } } },
        { Type::Preamp,  "pre", "PREAMP 1073", "", 0xffd9674a, 250, false, false,   // retirado (INPUT cumple esa función)
            { { "on", "On", 0, 1, 1, 1, 1, true }, { "gain", "Gain", 20, 70, 1, 40 },
            { "low", "Low", -16, 16, 0.1f, 0 }, { "mid", "Mid", -16, 16, 0.1f, 0 }, { "high", "High", -16, 16, 0.1f, 0 }, { "out", "Out Gain", -18, 18, 0.01f, 0 } } },
        { Type::PitchFix,"pf", "TUNE", "PITCH CORRECTION", 0xff5aaee8, 320, true, false, { { "on", "On", 0, 1, 1, 1, 1, true }, { "amt", "Mix", 0, 100, 0.1f, 100 },
            { "speed", "Speed", 0, 100, 0.1f, 60 }, { "key", "Key", 0, 11, 1, 0, 1, false, 3 }, { "scale", "Scale", 0, 2, 1, 0, 1, false, 4 }, { "sens", "Sensitivity", 0, 100, 0.1f, 50 },
            { "trans", "Transition", 0, 100, 0.1f, 0 }, { "out", "Out Gain", -18, 18, 0.01f, 0 } } },
        { Type::Sweet,   "st", "EQ", "EQUALIZER", 0xfff59e0b, 290, true, false, { { "on", "On", 0, 1, 1, 1, 1, true }, { "amt", "Mix", 0, 100, 0.1f, 50 },
            { "lcOn", "Low Cut", 0, 1, 1, 0, 1, true }, { "lc", "Low Cut Freq", 20, 1000, 1, 80, 0.4f }, { "lcSl", "Low Cut Slope", 0, 2, 1, 1, 1, false, 5 },
            { "hcOn", "High Cut", 0, 1, 1, 0, 1, true }, { "hc", "High Cut Freq", 1000, 20000, 10, 16000, 0.4f }, { "hcSl", "High Cut Slope", 0, 2, 1, 1, 1, false, 5 },
            { "b1on", "Band 1 On", 0, 1, 1, 0, 1, true }, { "b1t", "Band 1 Type", 0, 3, 1, 1, 1, false, 6 }, { "b1f", "Band 1 Freq", 20, 20000, 1, 100, 0.25f }, { "b1g", "Band 1 Gain", -24, 24, 0.01f, 0 }, { "b1q", "Band 1 Q", 0.1f, 18, 0.01f, 0.7, 0.3f },
            { "b2on", "Band 2 On", 0, 1, 1, 0, 1, true }, { "b2t", "Band 2 Type", 0, 3, 1, 0, 1, false, 6 }, { "b2f", "Band 2 Freq", 20, 20000, 1, 250, 0.25f }, { "b2g", "Band 2 Gain", -24, 24, 0.01f, 0 }, { "b2q", "Band 2 Q", 0.1f, 18, 0.01f, 1.0, 0.3f },
            { "b3on", "Band 3 On", 0, 1, 1, 0, 1, true }, { "b3t", "Band 3 Type", 0, 3, 1, 0, 1, false, 6 }, { "b3f", "Band 3 Freq", 20, 20000, 1, 800, 0.25f }, { "b3g", "Band 3 Gain", -24, 24, 0.01f, 0 }, { "b3q", "Band 3 Q", 0.1f, 18, 0.01f, 1.0, 0.3f },
            { "b4on", "Band 4 On", 0, 1, 1, 0, 1, true }, { "b4t", "Band 4 Type", 0, 3, 1, 0, 1, false, 6 }, { "b4f", "Band 4 Freq", 20, 20000, 1, 2500, 0.25f }, { "b4g", "Band 4 Gain", -24, 24, 0.01f, 0 }, { "b4q", "Band 4 Q", 0.1f, 18, 0.01f, 1.0, 0.3f },
            { "b5on", "Band 5 On", 0, 1, 1, 0, 1, true }, { "b5t", "Band 5 Type", 0, 3, 1, 0, 1, false, 6 }, { "b5f", "Band 5 Freq", 20, 20000, 1, 6000, 0.25f }, { "b5g", "Band 5 Gain", -24, 24, 0.01f, 0 }, { "b5q", "Band 5 Q", 0.1f, 18, 0.01f, 1.0, 0.3f },
            { "b6on", "Band 6 On", 0, 1, 1, 0, 1, true }, { "b6t", "Band 6 Type", 0, 3, 1, 2, 1, false, 6 }, { "b6f", "Band 6 Freq", 20, 20000, 1, 12000, 0.25f }, { "b6g", "Band 6 Gain", -24, 24, 0.01f, 0 }, { "b6q", "Band 6 Q", 0.1f, 18, 0.01f, 0.7, 0.3f },
            { "b1d", "Band 1 Dynamic", 0, 1, 1, 0, 1, true }, { "b1r", "Band 1 Range", -24, 24, 0.01f, -6 }, { "b1th", "Band 1 Threshold", -60, 0, 0.1f, -24 }, { "b2d", "Band 2 Dynamic", 0, 1, 1, 0, 1, true }, { "b2r", "Band 2 Range", -24, 24, 0.01f, -6 }, { "b2th", "Band 2 Threshold", -60, 0, 0.1f, -24 }, { "b3d", "Band 3 Dynamic", 0, 1, 1, 0, 1, true }, { "b3r", "Band 3 Range", -24, 24, 0.01f, -6 }, { "b3th", "Band 3 Threshold", -60, 0, 0.1f, -24 },
            { "b4d", "Band 4 Dynamic", 0, 1, 1, 0, 1, true }, { "b4r", "Band 4 Range", -24, 24, 0.01f, -6 }, { "b4th", "Band 4 Threshold", -60, 0, 0.1f, -24 }, { "b5d", "Band 5 Dynamic", 0, 1, 1, 0, 1, true }, { "b5r", "Band 5 Range", -24, 24, 0.01f, -6 }, { "b5th", "Band 5 Threshold", -60, 0, 0.1f, -24 }, { "b6d", "Band 6 Dynamic", 0, 1, 1, 0, 1, true }, { "b6r", "Band 6 Range", -24, 24, 0.01f, -6 }, { "b6th", "Band 6 Threshold", -60, 0, 0.1f, -24 },
            { "dAtk", "Dynamic Attack", 1, 100, 0.1f, 10, 0.5f }, { "dRel", "Dynamic Release", 20, 1000, 1, 120, 0.4f }, { "dAuto", "Dynamic Auto Threshold", 0, 1, 1, 1, 1, true },
            { "out", "Out Gain", -18, 18, 0.01f, 0 } } },
        { Type::Dual,    "dc", "DUAL", "FET + OPTO", 0xffec4899, 220, true, false, { { "on", "On", 0, 1, 1, 1, 1, true }, { "amt", "Mix", 0, 100, 0.1f, 50 },
            // avanzado (valores por defecto = sonido de siempre)
            { "fOn", "FET On", 0, 1, 1, 1, 1, true }, { "fIn", "FET Input", -20, 20, 0.1f, 0 }, { "fRat", "FET Ratio", 0, 4, 1, 0, 1, false, 8 },
            { "fAtk", "FET Attack", 0.02f, 5, 0.01f, 1.2f, 0.4f }, { "fRel", "FET Release", 50, 2000, 1, 1000, 0.4f },
            { "oOn", "Opto On", 0, 1, 1, 1, 1, true }, { "oPk", "Opto Peak Reduction", -20, 20, 0.1f, 0 }, { "oLim", "Opto Limit", 0, 1, 1, 0, 1, true }, { "oEmp", "Opto Emphasis", 0, 100, 0.1f, 0 },
            { "scHp", "Sidechain HPF", 20, 300, 1, 20, 0.5f }, { "mkOn", "Auto Makeup (retired)", 0, 1, 1, 0, 1, true },   // ya no se usa: sin compensación automática
            { "oGain", "Opto Gain", -6, 24, 0.1f, 0 },   // GAIN manual del OPTO (como en un LA-2A)
            { "out", "Out Gain", -18, 18, 0.01f, 0 } } },
        { Type::Silk,    "sk", "SILK", "DE-ESSER", 0xffe5e7eb, 230, true, false, { { "on", "On", 0, 1, 1, 1, 1, true }, { "amt", "De-Ess", 0, 100, 0.1f, 50 },
            { "freq", "Frequency", 2000, 12000, 10, 6500, 0.5f }, { "listen", "Listen", 0, 1, 1, 0, 1, true },
            { "mode", "Mode", 0, 1, 1, 0, 1, true }, { "mix", "S Mix", 0, 100, 0.1f, 0 },
            { "thr", "Threshold", -20, 20, 0.1f, 0 }, { "rng", "Range", -1, 24, 0.1f, -1 }, { "bw", "Bandwidth", 0.5f, 2, 0.01f, 1 },
            { "atk", "Attack", 0.1f, 5, 0.01f, 0.6f, 0.5f }, { "rel", "Release", 5, 200, 0.1f, 28, 0.5f }, { "wide", "Wide Band", 0, 1, 1, 0, 1, true }, { "hold", "Hold", 2, 60, 0.1f, 12, 0.6f },
            { "out", "Out Gain", -18, 18, 0.01f, 0 } } },
        { Type::Triple,  "ts", "SPACE", "REVERB", 0xff0ea5e9, 310, true, false, { { "on", "On", 0, 1, 1, 1, 1, true }, { "amt", "Mix", 0, 100, 0.1f, 35 },
            { "pre", "Pre-Delay", 0, 250, 1, 100 }, { "tone", "Tone", -100, 100, 1, 0 }, { "dec", "Decay", 0.25f, 2.5f, 0.01f, 1 }, { "lc", "Low Cut", 20, 1000, 1, 20, 0.4f }, { "hc", "High Cut", 1000, 20000, 10, 20000, 0.4f },
            { "duck", "Duck", 0, 100, 0.1f, 0 }, { "drel", "Duck Release", 50, 2000, 1, 400, 0.4f },
            { "rm", "Room Level", 0, 200, 0.1f, 100 }, { "pl", "Plate Level", 0, 200, 0.1f, 100 }, { "hl", "Hall Level", 0, 200, 0.1f, 100 },
            { "size", "Size", 50, 200, 0.1f, 100 }, { "er", "Early Reflections", 0, 200, 0.1f, 100 }, { "dist", "Distance", 0, 100, 0.1f, 0 },
            { "dLo", "Low Decay", 25, 400, 0.1f, 100, 0.5f }, { "dHi", "High Decay", 25, 400, 0.1f, 100, 0.5f }, { "width", "Width", 0, 200, 0.1f, 100 },
            // capas ROOM / PLATE / HALL: encendido, decay (× del DECAY general), pre-delay propio y tamaño
            { "rOn", "Room On", 0, 1, 1, 1, 1, true }, { "pOn", "Plate On", 0, 1, 1, 1, 1, true }, { "hOn", "Hall On", 0, 1, 1, 1, 1, true },
            { "rDec", "Room Decay", 0.25f, 4, 0.01f, 1, 0.5f }, { "pDec", "Plate Decay", 0.25f, 4, 0.01f, 1, 0.5f }, { "hDec", "Hall Decay", 0.25f, 4, 0.01f, 1, 0.5f },
            { "rPre", "Room Pre-Delay", 0, 200, 0.1f, 0, 0.5f }, { "pPre", "Plate Pre-Delay", 0, 200, 0.1f, 0, 0.5f }, { "hPre", "Hall Pre-Delay", 0, 200, 0.1f, 0, 0.5f },
            { "rSz", "Room Size", 50, 200, 0.1f, 100 }, { "pSz", "Plate Size", 50, 200, 0.1f, 100 }, { "hSz", "Hall Size", 50, 200, 0.1f, 100 },
            // EQ de la reverb: 4 bandas (Bell · Low Shelf · High Shelf · Notch), apagadas por defecto
            { "q1on", "EQ 1 On", 0, 1, 1, 0, 1, true }, { "q1t", "EQ 1 Type", 0, 3, 1, 1, 1, false, 6 }, { "q1f", "EQ 1 Freq", 20, 20000, 1, 150, 0.25f }, { "q1g", "EQ 1 Gain", -18, 18, 0.01f, 0 }, { "q1q", "EQ 1 Q", 0.1f, 18, 0.01f, 0.7, 0.3f },
            { "q2on", "EQ 2 On", 0, 1, 1, 0, 1, true }, { "q2t", "EQ 2 Type", 0, 3, 1, 0, 1, false, 6 }, { "q2f", "EQ 2 Freq", 20, 20000, 1, 600, 0.25f }, { "q2g", "EQ 2 Gain", -18, 18, 0.01f, 0 }, { "q2q", "EQ 2 Q", 0.1f, 18, 0.01f, 1.0, 0.3f },
            { "q3on", "EQ 3 On", 0, 1, 1, 0, 1, true }, { "q3t", "EQ 3 Type", 0, 3, 1, 0, 1, false, 6 }, { "q3f", "EQ 3 Freq", 20, 20000, 1, 2500, 0.25f }, { "q3g", "EQ 3 Gain", -18, 18, 0.01f, 0 }, { "q3q", "EQ 3 Q", 0.1f, 18, 0.01f, 1.0, 0.3f },
            { "q4on", "EQ 4 On", 0, 1, 1, 0, 1, true }, { "q4t", "EQ 4 Type", 0, 3, 1, 2, 1, false, 6 }, { "q4f", "EQ 4 Freq", 20, 20000, 1, 8000, 0.25f }, { "q4g", "EQ 4 Gain", -18, 18, 0.01f, 0 }, { "q4q", "EQ 4 Q", 0.1f, 18, 0.01f, 0.7, 0.3f },
            { "eng", "Engine (retired)", 0, 1, 1, 0, 1, true },   // ya no se usa: SPACE siempre usa el motor algorítmico (se conserva para abrir sesiones guardadas)
            { "out", "Out Gain", -18, 18, 0.01f, 0 } } },
        { Type::Echo,    "ec", "ECHO", "DELAY", 0xffff8a1f, 360, true, false, { { "on", "On", 0, 1, 1, 1, 1, true },
            { "a1", "Slapback", 0, 100, 0.1f, 30 }, { "a2", "Stereo", 0, 100, 0.1f, 25 }, { "a3", "Long", 0, 100, 0.1f, 20 },
            { "t1", "Slapback Time", 0, 7, 1, 2, 1, false, 0 }, { "t2", "Stereo Time", 0, 8, 1, 2, 1, false, 1 }, { "t3", "Long Time", 0, 8, 1, 2, 1, false, 2 },
            { "sync", "Host Sync", 0, 1, 1, 1, 1, true }, { "bpm", "Tap BPM", 40, 240, 0.1f, 120 }, { "lc", "Low Cut", 20, 1000, 1, 20, 0.4f }, { "hc", "High Cut", 1000, 20000, 10, 20000, 0.4f },
            { "fb1", "Feedback 1", -5, 95, 0.1f, -5 }, { "md1", "Mod Depth 1", 0, 100, 0.1f, 0 }, { "mr1", "Mod Rate 1", 0.05f, 10, 0.01f, 0.8f, 0.4f }, { "an1", "Analog 1", 0, 100, 0.1f, 0 }, { "lf1", "LoFi 1", 0, 100, 0.1f, 0 }, { "hp1", "HPF 1", 20, 2000, 1, 20, 0.35f }, { "lp1", "LPF 1", 1000, 20000, 10, 20000, 0.4f }, { "tm1", "Free Time 1", 0, 2000, 0.1f, 0, 0.5f },
            { "fb2", "Feedback 2", -5, 95, 0.1f, -5 }, { "md2", "Mod Depth 2", 0, 100, 0.1f, 0 }, { "mr2", "Mod Rate 2", 0.05f, 10, 0.01f, 0.8f, 0.4f }, { "an2", "Analog 2", 0, 100, 0.1f, 0 }, { "lf2", "LoFi 2", 0, 100, 0.1f, 0 }, { "hp2", "HPF 2", 20, 2000, 1, 20, 0.35f }, { "lp2", "LPF 2", 1000, 20000, 10, 20000, 0.4f }, { "tm2", "Free Time 2", 0, 2000, 0.1f, 0, 0.5f },
            { "fb3", "Feedback 3", -5, 95, 0.1f, -5 }, { "md3", "Mod Depth 3", 0, 100, 0.1f, 0 }, { "mr3", "Mod Rate 3", 0.05f, 10, 0.01f, 0.8f, 0.4f }, { "an3", "Analog 3", 0, 100, 0.1f, 0 }, { "lf3", "LoFi 3", 0, 100, 0.1f, 0 }, { "hp3", "HPF 3", 20, 2000, 1, 20, 0.35f }, { "lp3", "LPF 3", 1000, 20000, 10, 20000, 0.4f }, { "tm3", "Free Time 3", 0, 2000, 0.1f, 0, 0.5f },
            { "on1", "Slapback On", 0, 1, 1, 1, 1, true }, { "on2", "Stereo On", 0, 1, 1, 1, 1, true }, { "on3", "Long On", 0, 1, 1, 1, 1, true },
            { "du1", "Duck 1", -5, 100, 0.1f, -5 }, { "du2", "Duck 2", -5, 100, 0.1f, -5 }, { "du3", "Duck 3", -5, 100, 0.1f, -5 },
            { "serial", "Serial", 0, 1, 1, 0, 1, true }, { "tone", "Tone", 0, 2, 1, 0, 1, false, 9 },
            { "dkOn", "Total Ducking On", 0, 1, 1, 0, 1, true }, { "dk", "Total Ducking", 0, 100, 0.1f, 25 }, { "wet", "Delay Mix", 0, 100, 0.1f, 100 },
            { "out", "Out Gain", -18, 18, 0.01f, 0 } } },
        { Type::Exciter, "hx", "HARMONICS", "SATURATOR", 0xffd8c3a0, 250, true, false, { { "on", "On", 0, 1, 1, 1, 1, true },
            { "int", "Intensity", 0, 10, 0.01f, 5 }, { "output", "Output", -12, 12, 0.01f, 0 }, { "freq", "Focus", 0, 2, 1, 0 }, { "mix", "Mix", 0, 100, 0.1f, 50 } } },
        { Type::NoiseRed,"nr", "DENOISE", "NOISE", 0xffa8cc52, 236, true, false, { { "on", "On", 0, 1, 1, 1, 1, true }, { "ns", "Mix", 0, 100, 0.1f, 40 },
            { "out", "Out Gain", -18, 18, 0.01f, 0 } } },
        { Type::Output,  "out", "OUTPUT", "", 0xff9b7bff, 230, true, true, { { "on", "On", 0, 1, 1, 1, 1, true }, { "gain", "Gain", -24, 12, 0.1f, 0 },
            { "clip", "Clipper", 0, 1, 1, 0, 1, true }, { "cmode", "Clipper Mode", 0, 2, 1, 0, 1, false, 7 }, { "ceil", "Ceiling", -60, 0, 0.1f, -0.3f, 2.5f } } },
        { Type::Quad,    "qb", "QUAD", "PARALLEL COMP", 0xffd6ad62, 650, true, false, { { "on", "On", 0, 1, 1, 1, 1, true },
            { "en", "Energy", 0, 100, 0.1f, 0 }, { "wa", "Warmth", 0, 100, 0.1f, 0 }, { "bo", "Body", 0, 100, 0.1f, 0 }, { "pu", "Punch", 0, 100, 0.1f, 0 },
            { "cl", "Clean Voice", 0, 100, 0.1f, 100 }, { "drive", "Drive", 0, 30, 0.1f, 12 }, { "out", "Out Gain", -18, 18, 0.01f, 0 } } },
        // OUT GAIN del limitador solo baja (−24…0 dB): compensa el GAIN sin pasar nunca del techo
        { Type::Limiter, "lm", "LIMIT", "LIMITER", 0xffef4444, 250, true, false, { { "on", "On", 0, 1, 1, 1, 1, true },
            { "gain", "Gain", 0, 24, 0.1f, 0 }, { "ceil", "Ceiling", -12, 0, 0.1f, -1 }, { "rel", "Release", 10, 1000, 1, 100, 0.4f },
            { "auto", "Auto Gain", 0, 1, 1, 0, 1, true }, { "out", "Out Gain", -24, 0, 0.01f, 0 } } },
        { Type::HardTune,"ht", "BOT", "HARD TUNE", 0xffd946ef, 300, true, false, { { "on", "On", 0, 1, 1, 1, 1, true },
            { "robot", "Robot", 0, 100, 0.1f, 100 }, { "key", "Key", 0, 11, 1, 0, 1, false, 3 }, { "scale", "Scale", 0, 2, 1, 0, 1, false, 4 },
            { "amt", "Mix", 0, 100, 0.1f, 100 }, { "out", "Out Gain", -18, 18, 0.01f, 0 } } },
        { Type::Doubler, "ad", "DOUBLE", "DOUBLER", 0xff34d399, 300, true, false, { { "on", "On", 0, 1, 1, 1, 1, true },
            { "mix", "Mix", 0, 100, 0.1f, 50 }, { "width", "Width", 0, 100, 0.1f, 70 }, { "time", "Timing", 5, 60, 0.1f, 24, 0.6f }, { "drift", "Drift", 0, 100, 0.1f, 35 },
            { "speed", "Speed", 0, 100, 0.1f, 30 }, { "warm", "Warmth", 0, 100, 0.1f, 30 }, { "out", "Out Gain", -18, 18, 0.01f, 0 } } },
        // SWEET AIR: voz abierta y detallada por realce dinámico (sin saturación ni armónicos). Reemplaza a HARMONICS en el menú.
        { Type::SweetAir, "sa", "AIR", "PRESENCE", 0xff9fd4ff, 280, true, false, { { "on", "On", 0, 1, 1, 1, 1, true },
            { "air", "Air", 0, 100, 0.1f, 40 }, { "pres", "Presence", 0, 100, 0.1f, 30 }, { "mix", "Mix", 0, 100, 0.1f, 100 }, { "out", "Out Gain", -18, 18, 0.01f, 0 } } },
        // SMOOTH: supresor de resonancias dinámico (estilo «soothe»). Índices: 0 on · 1 depth · 2 sharp · 3 sel · 4 lo · 5 hi · 6 hard · 7 delta · 8 mix · 9 out
        { Type::Smooth, "sm", "SMOOTH", "RESONANCE", 0xff7dd3c0, 300, true, false, { { "on", "On", 0, 1, 1, 1, 1, true },
            { "depth", "Depth", 0, 100, 0.1f, 40 }, { "sharp", "Sharpness", 0, 100, 0.1f, 50 }, { "sel", "Selectivity", 0, 100, 0.1f, 50 },
            { "lo", "Low Freq", 100, 8000, 1, 1000, 0.35f }, { "hi", "High Freq", 1000, 20000, 10, 12000, 0.45f }, { "hard", "Hard", 0, 1, 1, 0, 1, true },
            { "delta", "Delta", 0, 1, 1, 0, 1, true }, { "mix", "Mix", 0, 100, 0.1f, 100 }, { "out", "Out Gain", -18, 18, 0.01f, 0 } } },
        // GLASS: compresor transparente (nivelador lento + compresor suave, sin respirar). Índices: 0 on · 1 squeeze · 2 gain · 3 mix · 4 out
        { Type::Glass, "gl", "GLASS", "CLEAN COMP", 0xff93c5fd, 260, true, false, { { "on", "On", 0, 1, 1, 1, 1, true },
            { "squeeze", "Squeeze", 0, 100, 0.1f, 30 }, { "gain", "Gain", -6, 24, 0.1f, 0 }, { "mix", "Mix", 0, 100, 0.1f, 100 }, { "out", "Out Gain", -18, 18, 0.01f, 0 } } },
        // SMACK!!: realzador de batería (bombo / redoblante). Índices: 0 on · 1 snare · 2 punch · 3 body · 4 crack · 5 sustain · 6 smash · 7 tune · 8 mix · 9 out
        { Type::Smack, "smk", "SMACK", "DRUMS", 0xfff97316, 300, true, false, { { "on", "On", 0, 1, 1, 1, 1, true }, { "snare", "Drum", 0, 2, 1, 0 },   // 0 bombo · 1 redoblante · 2 toms (id «snare» por compatibilidad)
            { "punch", "Punch", 0, 100, 0.1f, 40 }, { "body", "Body", 0, 100, 0.1f, 30 }, { "crack", "Crack", 0, 100, 0.1f, 30 }, { "sustain", "Sustain", -100, 100, 0.1f, 0 },
            { "smash", "Smash", 0, 100, 0.1f, 25 }, { "tune", "Tune", -12, 12, 0.1f, 0 }, { "mix", "Mix", 0, 100, 0.1f, 100 }, { "out", "Out Gain", -18, 18, 0.01f, -6 } } },
        // DELAY: tres unidades estilo H-Delay (tiempos L/R, ping pong, analogo, lofi, filtros, modulacion,
        // auto pan y ducking en cada una). Mismo motor que el plugin AC Delay. 59 parametros.
        { Type::Delay, "dl", "DELAY", "H-DELAY", 0xffff8a1f, 360, true, false, {
            { "a_on", "A On", 0, 1, 1, 1, 1, true }, { "a_mode", "A Mode", 0, 2, 1, 0, 1, false, 11 },
            { "a_iL", "A Phase L", 0, 1, 1, 0, 1, true }, { "a_iR", "A Phase R", 0, 1, 1, 0, 1, true },
            { "a_dL", "A Division L", 0, 16, 1, 6, 1, false, 10 }, { "a_dR", "A Division R", 0, 16, 1, 6, 1, false, 10 },
            { "a_fb", "A Feedback", 0, 200, 0.1f, 20, 0.4f }, { "a_an", "A Analog", 0, 4, 1, 0, 1, false, 12 },
            { "a_lo", "A LoFi", 0, 1, 1, 0, 1, true }, { "a_hp", "A Hi Pass", 20, 20000, 1, 20, 0.25f }, { "a_lp", "A Lo Pass", 20, 20000, 1, 20000, 0.25f },
            { "a_md", "A Mod Depth", 0, 100, 0.1f, 0 }, { "a_mr", "A Mod Rate", 0.05f, 12, 0.01f, 0.8f, 0.3f },
            { "a_pd", "A Pan Depth", 0, 100, 0.1f, 0 }, { "a_pr", "A Pan Rate", 0.05f, 12, 0.01f, 0.5f, 0.3f },
            { "a_dk", "A Ducking", 0, 100, 0.1f, 0 }, { "a_mx", "A Mix", 0, 100, 0.1f, 30 },
            { "b_on", "B On", 0, 1, 1, 1, 1, true }, { "b_mode", "B Mode", 0, 2, 1, 1, 1, false, 11 },
            { "b_iL", "B Phase L", 0, 1, 1, 0, 1, true }, { "b_iR", "B Phase R", 0, 1, 1, 0, 1, true },
            { "b_dL", "B Division L", 0, 16, 1, 8, 1, false, 10 }, { "b_dR", "B Division R", 0, 16, 1, 8, 1, false, 10 },
            { "b_fb", "B Feedback", 0, 200, 0.1f, 38, 0.4f }, { "b_an", "B Analog", 0, 4, 1, 0, 1, false, 12 },
            { "b_lo", "B LoFi", 0, 1, 1, 0, 1, true }, { "b_hp", "B Hi Pass", 20, 20000, 1, 20, 0.25f }, { "b_lp", "B Lo Pass", 20, 20000, 1, 20000, 0.25f },
            { "b_md", "B Mod Depth", 0, 100, 0.1f, 0 }, { "b_mr", "B Mod Rate", 0.05f, 12, 0.01f, 0.8f, 0.3f },
            { "b_pd", "B Pan Depth", 0, 100, 0.1f, 0 }, { "b_pr", "B Pan Rate", 0.05f, 12, 0.01f, 0.5f, 0.3f },
            { "b_dk", "B Ducking", 0, 100, 0.1f, 0 }, { "b_mx", "B Mix", 0, 100, 0.1f, 25 },
            { "c_on", "C On", 0, 1, 1, 0, 1, true }, { "c_mode", "C Mode", 0, 2, 1, 2, 1, false, 11 },
            { "c_iL", "C Phase L", 0, 1, 1, 0, 1, true }, { "c_iR", "C Phase R", 0, 1, 1, 0, 1, true },
            { "c_dL", "C Division L", 0, 16, 1, 11, 1, false, 10 }, { "c_dR", "C Division R", 0, 16, 1, 13, 1, false, 10 },
            { "c_fb", "C Feedback", 0, 200, 0.1f, 45, 0.4f }, { "c_an", "C Analog", 0, 4, 1, 0, 1, false, 12 },
            { "c_lo", "C LoFi", 0, 1, 1, 0, 1, true }, { "c_hp", "C Hi Pass", 20, 20000, 1, 20, 0.25f }, { "c_lp", "C Lo Pass", 20, 20000, 1, 20000, 0.25f },
            { "c_md", "C Mod Depth", 0, 100, 0.1f, 0 }, { "c_mr", "C Mod Rate", 0.05f, 12, 0.01f, 0.8f, 0.3f },
            { "c_pd", "C Pan Depth", 0, 100, 0.1f, 0 }, { "c_pr", "C Pan Rate", 0.05f, 12, 0.01f, 0.5f, 0.3f },
            { "c_dk", "C Ducking", 0, 100, 0.1f, 0 }, { "c_mx", "C Mix", 0, 100, 0.1f, 20 },
            { "ser", "Serial", 0, 1, 1, 0, 1, true }, { "dkOn", "Total Ducking On", 0, 1, 1, 0, 1, true }, { "dk", "Total Ducking", 0, 100, 0.1f, 25 },
            { "wet", "Delay Mix", 0, 100, 0.1f, 100 }, { "tbase", "Time Base", 0, 1, 1, 1, 1, false, -1 }, { "bpm", "Tap BPM", 40, 240, 0.1f, 120 },
            { "tab", "Open Unit", 0, 2, 1, 0 },
            { "out", "Out Gain", -18, 18, 0.01f, 0 } } },
    };
    return C;
}
inline const TypeInfo& info (Type t) { return catalog()[(size_t) t]; }
// orden en el menú «Añadir módulo»
inline const std::vector<Type>& pickerOrder() { static const std::vector<Type> o { Type::PitchFix, Type::HardTune, Type::Sweet, Type::Dual, Type::Glass, Type::Quad, Type::Smack, Type::Silk, Type::Smooth, Type::Triple, Type::Delay, Type::SweetAir, Type::NoiseRed, Type::Limiter, Type::Doubler }; return o; }

inline const juce::StringArray& echoTimes (int engine)
{
    static const juce::StringArray T[13] = { { "60 ms", "80 ms", "100 ms", "120 ms", "150 ms", "1/32", "1/16T", "1/16" },
                                           { "1/16", "1/8T", "1/8", "1/8D", "150 ms", "200 ms", "250 ms", "300 ms", "375 ms" },
                                           { "1/8D", "1/4T", "1/4", "1/4D", "1/2", "375 ms", "500 ms", "750 ms", "1 s" },
                                           { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" },
                                           { "Chromatic", "Major", "Minor" },
                                           { "12 dB/oct", "24 dB/oct", "48 dB/oct" },
                                           { "Bell", "Low Shelf", "High Shelf", "Notch" },
                                           { "Soft", "Hard", "Limit" },
                                           { "4:1", "8:1", "12:1", "20:1", "ALL" },
                                           { "Clean", "Analog", "Tape" },
                                           { "1/64T", "1/64", "1/32T", "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2", "1/2D", "1 Bar", "2 Bar" },
                                           { "MONO", "PING PONG", "DUAL" },
                                           { "OFF", "1", "2", "3", "4" } };
    return T[engine];
}

// ID de parámetro de una instancia: "dc2_amt". INPUT tiene una sola instancia: "in_gain".
inline juce::String pid (Type t, int inst, const char* p) { const auto& I = info (t); return I.unique ? juce::String (I.key) + "_" + p : juce::String (I.key) + juce::String (inst + 1) + "_" + p; }

struct Slot { Type type; int inst; bool operator== (const Slot& o) const { return type == o.type && inst == o.inst; } };

} // namespace rack
