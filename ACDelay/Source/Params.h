// AC DELAY — catálogo de parámetros.
// Tres unidades con los mismos controles (prefijos u1_, u2_, u3_) y los maestros (m_).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/ACDelayEngine.h"

namespace ac {

inline const char* unitPrefix (int i) { static const char* p[3] = { "u1_", "u2_", "u3_" }; return p[i < 0 ? 0 : (i > 2 ? 2 : i)]; }
inline const char* unitName   (int i) { static const char* p[3] = { "SLAPBACK", "STEREO", "LONG" }; return p[i < 0 ? 0 : (i > 2 ? 2 : i)]; }
inline const char* unitSub    (int i) { static const char* p[3] = { "SHORT ECHO", "PING PONG", "LONG ECHO" }; return p[i < 0 ? 0 : (i > 2 ? 2 : i)]; }
inline juce::Colour unitColour (int i)
{
    static const juce::uint32 c[3] = { 0xff49c3d6, 0xffc06ce6, 0xffffb21e };
    return juce::Colour (c[i < 0 ? 0 : (i > 2 ? 2 : i)]);
}

inline juce::String pid (int unit, const char* id) { return juce::String (unitPrefix (unit)) + id; }
inline juce::String mid (const char* id)           { return juce::String ("m_") + id; }

// valores por defecto de cada unidad: cortita / ping-pong / larga
struct UnitDefault { int divL, divR; int mode; float fb, mix, send; };
inline const UnitDefault& unitDefault (int i)
{
    //                              divL divR  mode                       fb   mix  send
    static const UnitDefault D[3] {{   6,   6, (int) Mode::Mono,          20.f, 30.f,  0.f },   // 1/16D
                                   {   8,   8, (int) Mode::PingPong,      38.f, 25.f, 20.f },   // 1/8
                                   {  11,  11, (int) Mode::Dual,          45.f, 20.f, 30.f }};  // 1/4
    return D[i < 0 ? 0 : (i > 2 ? 2 : i)];
}

inline juce::StringArray divNames()
{
    juce::StringArray a; for (const auto& d : divs()) a.add (d.name); return a;
}

inline juce::AudioProcessorValueTreeState::ParameterLayout buildLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout L;
    auto fl = [] (const String& id, const String& nm, float lo, float hi, float def, float skew = 1.f, const String& unit = {})
    {
        NormalisableRange<float> r (lo, hi);
        if (skew != 1.f) r.setSkewForCentre (lo + (hi - lo) * skew);
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, nm, r, def,
                                                      AudioParameterFloatAttributes().withLabel (unit));
    };
    auto bl = [] (const String& id, const String& nm, bool def)
    { return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, nm, def); };
    auto ch = [] (const String& id, const String& nm, const StringArray& items, int def)
    { return std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, nm, items, def); };

    for (int u = 0; u < kUnits; ++u)
    {
        const UnitDefault& D = unitDefault (u);
        const String n = String (unitName (u)) + " ";
        L.add (bl (pid (u, "on"),   n + "On", true));
        L.add (ch (pid (u, "mode"), n + "Mode", { "MONO", "PING PONG", "DUAL" }, D.mode));
        L.add (bl (pid (u, "invL"), n + "Phase L", false));
        L.add (bl (pid (u, "invR"), n + "Phase R", false));
        L.add (ch (pid (u, "divL"), n + "Division L", divNames(), D.divL));
        L.add (ch (pid (u, "divR"), n + "Division R", divNames(), D.divR));
        L.add (fl (pid (u, "msL"),  n + "Time L", 1.f, 2000.f, 250.f, 0.3f, "ms"));
        L.add (fl (pid (u, "msR"),  n + "Time R", 1.f, 2000.f, 250.f, 0.3f, "ms"));
        L.add (fl (pid (u, "fb"),   n + "Feedback", 0.f, 200.f, D.fb, 0.4f, "%"));
        L.add (ch (pid (u, "analog"), n + "Analog", { "OFF", "1", "2", "3", "4" }, 0));
        L.add (bl (pid (u, "lofi"), n + "LoFi", false));
        L.add (fl (pid (u, "hpf"),  n + "Hi Pass", 20.f, 20000.f, 20.f, 0.25f, "Hz"));
        L.add (fl (pid (u, "lpf"),  n + "Lo Pass", 20.f, 20000.f, 20000.f, 0.25f, "Hz"));
        L.add (bl (pid (u, "flink"), n + "Filter Link", false));
        L.add (fl (pid (u, "mdep"), n + "Mod Depth", 0.f, 100.f, 0.f, 1.f, "%"));
        L.add (fl (pid (u, "mrate"), n + "Mod Rate", 0.05f, 12.f, 0.8f, 0.3f, "Hz"));
        L.add (fl (pid (u, "pdep"), n + "Pan Depth", 0.f, 100.f, 0.f, 1.f, "%"));
        L.add (fl (pid (u, "prate"), n + "Pan Rate", 0.05f, 12.f, 0.5f, 0.3f, "Hz"));
        L.add (bl (pid (u, "psync"), n + "Pan Sync", true));
        L.add (ch (pid (u, "pdiv"), n + "Pan Division", divNames(), 11));
        L.add (ch (pid (u, "pwave"), n + "Pan Wave", { "SINE", "TRI", "SQUARE" }, 0));
        L.add (fl (pid (u, "duck"), n + "Ducking", 0.f, 100.f, 0.f, 1.f, "%"));
        L.add (fl (pid (u, "send"), n + "Reverb Send", 0.f, 100.f, D.send, 1.f, "%"));
        L.add (fl (pid (u, "mix"),  n + "Mix", 0.f, 100.f, D.mix, 1.f, "%"));
    }

    L.add (bl (mid ("bypass"), "Bypass", false));
    L.add (fl (mid ("dry"),    "Dry", 0.f, 100.f, 100.f, 1.f, "%"));
    L.add (fl (mid ("wet"),    "Wet", 0.f, 100.f, 40.f, 1.f, "%"));
    L.add (fl (mid ("out"),    "Output", -18.f, 18.f, 0.f, 1.f, "dB"));
    L.add (ch (mid ("space"),  "Reverb Type", { "ROOM", "PLATE", "HALL" }, 1));
    L.add (fl (mid ("size"),   "Reverb Size", 0.f, 100.f, 46.f, 1.f, "%"));
    L.add (ch (mid ("tbase"),  "Time Base", { "BPM", "HOST", "MS" }, 1));
    L.add (fl (mid ("bpm"),    "Tap BPM", 40.f, 240.f, 120.f, 1.f, "BPM"));
    L.add (ch (mid ("tab"),    "Open Tab", { "SLAPBACK", "STEREO", "LONG" }, 0));

    return L;
}

} // namespace ac
