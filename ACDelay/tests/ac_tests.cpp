// Pruebas del DSP de AC DELAY. Se compilan sin JUCE.
//   g++ -O2 -std=c++17 -I../../Source/dsp -I../Source/dsp ac_tests.cpp -o /tmp/act && /tmp/act
#include "ACDelayEngine.h"
#include <cstdio>
#include <cstring>
#include <string>

static int fails = 0;
static void ok (bool c, const std::string& what)
{
    if (! c) { std::printf ("  FALLA: %s\n", what.c_str()); ++fails; }
}
static void okNear (double a, double b, double tol, const std::string& what)
{
    if (std::fabs (a - b) > tol) { std::printf ("  FALLA: %s  (%.5f vs %.5f, tol %.5f)\n", what.c_str(), a, b, tol); ++fails; }
}

static const double FS = 48000.0;

// un impulso en ambos canales, luego silencio
static void impulse (std::vector<float>& L, std::vector<float>& R, int n, float amp = 1.f)
{
    L.assign ((size_t) n, 0.f); R.assign ((size_t) n, 0.f);
    L[0] = amp; R[0] = amp;
}
static double rms (const std::vector<float>& v, int from = 0, int to = -1)
{
    if (to < 0) to = (int) v.size();
    double s = 0; int n = 0;
    for (int i = from; i < to; ++i) { s += (double) v[(size_t) i] * v[(size_t) i]; ++n; }
    return n ? std::sqrt (s / n) : 0.0;
}
static double peak (const std::vector<float>& v, int from = 0, int to = -1)
{
    if (to < 0) to = (int) v.size();
    double p = 0; for (int i = from; i < to; ++i) p = std::max (p, (double) std::fabs (v[(size_t) i]));
    return p;
}

// motor con una sola unidad activa y los maestros en posición neutra
static void solo (ac::ACDelayEngine& E, const ac::UnitParams& u, float dry = 100.f, float wet = 100.f)
{
    ac::UnitParams off; off.on = false;
    E.setUnit (0, u); E.setUnit (1, off); E.setUnit (2, off);
    ac::MasterParams M; M.dry = dry; M.wet = wet; M.output = 0.f; M.space = ac::Space::Plate; M.size = 46.f;
    E.setMaster (M);
}

// ----------------------------------------------------------------- TAP → BPM
static void testTap()
{
    std::printf ("TAP al BPM mas cercano\n");
    okNear (ac::tapToBpm (0.5),        120.0, 1e-9, "0,5 s = 120 BPM");
    okNear (ac::tapToBpm (60.0 / 93),   93.0, 1e-9, "93 BPM exacto");
    // un pulso humano impreciso debe caer en un BPM redondo, no en un decimal cualquiera
    const double b = ac::tapToBpm (60.0 / 128.17);
    okNear (b, 128.0, 0.26, "128,17 BPM cae en 128");
    ok (std::fabs (b * 2 - std::round (b * 2)) < 1e-9, "siempre multiplo de 0,5 BPM");
    // fuera del rango musical: se doblan o se parten hasta 40..240
    ok (ac::tapToBpm (2.5) >= 40.0 && ac::tapToBpm (2.5) <= 240.0, "pulso muy lento entra en rango");
    ok (ac::tapToBpm (0.12) >= 40.0 && ac::tapToBpm (0.12) <= 240.0, "pulso muy rapido entra en rango");
    // las divisiones salen del BPM, no al reves
    okNear (ac::divSeconds (11, 120.0), 0.5,   1e-9, "1/4 a 120 BPM = 500 ms");
    okNear (ac::divSeconds (8,  120.0), 0.25,  1e-9, "1/8 a 120 BPM = 250 ms");
    okNear (ac::divSeconds (9,  120.0), 0.375, 1e-9, "1/8D a 120 BPM = 375 ms");
}

// ----------------------------------------------------- el eco llega a tiempo
static void testTiming()
{
    std::printf ("Los ecos caen donde toca\n");
    ac::ACDelayEngine E; E.prepare (FS, 512);
    ac::UnitParams u; u.mode = ac::Mode::Mono; u.timeL = u.timeR = 0.25f;
    u.feedback = 0.f; u.mix = 100.f; u.analog = 0; u.modDepth = 0; u.panDepth = 0; u.duck = 0; u.send = 0;
    solo (E, u, 0.f, 100.f);   // solo el humedo, para medir el eco limpio

    const int n = (int) (FS * 0.6);
    std::vector<float> L, R; impulse (L, R, n);
    E.process (L.data(), R.data(), n);

    int at = -1; double best = 0;
    for (int i = 10; i < n; ++i) if (std::fabs (L[(size_t) i]) > best) { best = std::fabs (L[(size_t) i]); at = i; }
    okNear (at / FS, 0.25, 0.002, "el eco cae a los 250 ms");
    ok (best > 0.2, "el eco se oye");
}

// --------------------------------------------- PING PONG: rebota de L a R
static void testPingPong()
{
    std::printf ("PING PONG rebota\n");
    ac::ACDelayEngine E; E.prepare (FS, 512);
    ac::UnitParams u; u.mode = ac::Mode::PingPong; u.timeL = u.timeR = 0.2f;
    u.feedback = 70.f; u.mix = 100.f;
    solo (E, u, 0.f, 100.f);

    const int n = (int) (FS * 1.0);
    std::vector<float> L, R; impulse (L, R, n);
    E.process (L.data(), R.data(), n);

    const int w = (int) (FS * 0.02);
    const int e1 = (int) (FS * 0.2), e2 = (int) (FS * 0.4);
    const double l1 = peak (L, e1 - w, e1 + w), r1 = peak (R, e1 - w, e1 + w);
    const double l2 = peak (L, e2 - w, e2 + w), r2 = peak (R, e2 - w, e2 + w);
    ok (l1 > r1 * 4, "la primera repeticion suena a la izquierda");
    ok (r2 > l2 * 4, "la segunda rebota a la derecha");
}

// ------------------------------------ DUAL: L y R con tiempos distintos
static void testDual()
{
    std::printf ("DUAL con tiempos L y R distintos\n");
    ac::ACDelayEngine E; E.prepare (FS, 512);
    ac::UnitParams u; u.mode = ac::Mode::Dual; u.timeL = 0.375f; u.timeR = 0.5f;
    u.feedback = 0.f; u.mix = 100.f;
    solo (E, u, 0.f, 100.f);

    const int n = (int) (FS * 1.0);
    std::vector<float> L, R; impulse (L, R, n);
    E.process (L.data(), R.data(), n);

    int aL = -1, aR = -1; double bL = 0, bR = 0;
    for (int i = 10; i < n; ++i) { if (std::fabs (L[(size_t) i]) > bL) { bL = std::fabs (L[(size_t) i]); aL = i; }
                                   if (std::fabs (R[(size_t) i]) > bR) { bR = std::fabs (R[(size_t) i]); aR = i; } }
    okNear (aL / FS, 0.375, 0.002, "la izquierda a 375 ms");
    okNear (aR / FS, 0.500, 0.002, "la derecha a 500 ms");
    ok (aL != aR, "los dos lados son independientes");
}

// --------------------------------------------- inversion de fase por lado
static void testPhase()
{
    std::printf ("Inversion de fase por lado\n");
    auto firstEcho = [] (bool invL)
    {
        ac::ACDelayEngine E; E.prepare (FS, 512);
        ac::UnitParams u; u.mode = ac::Mode::Mono; u.timeL = u.timeR = 0.2f;
        u.feedback = 0.f; u.mix = 100.f; u.invL = invL;
        solo (E, u, 0.f, 100.f);
        const int n = (int) (FS * 0.5);
        std::vector<float> L, R; impulse (L, R, n);
        E.process (L.data(), R.data(), n);
        const int e = (int) (FS * 0.2); int at = e; double best = 0;
        for (int i = e - 300; i < e + 300; ++i) if (std::fabs (L[(size_t) i]) > best) { best = std::fabs (L[(size_t) i]); at = i; }
        return (double) L[(size_t) at];
    };
    const double a = firstEcho (false), b = firstEcho (true);
    ok (a * b < 0, "con OL el eco sale al reves");
    okNear (std::fabs (a), std::fabs (b), std::fabs (a) * 0.02, "y con el mismo nivel");
}

// ------------------------- ANALOG no cambia el volumen (la obsesion de Angel)
static void testAnalogLevel()
{
    std::printf ("ANALOG 0..4 sin saltos de volumen\n");
    double ref = 0;
    for (int mode = 0; mode <= 4; ++mode)
    {
        ac::ACDelayEngine E; E.prepare (FS, 512);
        ac::UnitParams u; u.mode = ac::Mode::Mono; u.timeL = u.timeR = 0.12f;
        u.feedback = 40.f; u.mix = 100.f; u.analog = mode;
        solo (E, u, 0.f, 100.f);

        const int n = (int) (FS * 1.2);
        std::vector<float> L, R; L.assign ((size_t) n, 0.f); R.assign ((size_t) n, 0.f);
        // rafaga de ruido rosa-ish de 200 ms, luego cola
        uint32_t s = 12345; float lpz = 0;
        for (int i = 0; i < (int) (FS * 0.2); ++i)
        { s ^= s << 13; s ^= s >> 17; s ^= s << 5; const float w = (float) ((int32_t) s) * 4.6566128e-10f;
          lpz += (w - lpz) * 0.25f; L[(size_t) i] = R[(size_t) i] = lpz * 0.5f; }
        E.process (L.data(), R.data(), n);

        const double r = rms (L, (int) (FS * 0.12), (int) (FS * 0.5));
        if (mode == 0) ref = r;
        else
        {
            const double db = 20.0 * std::log10 (r / std::max (1e-12, ref));
            // los modos cierran la banda, asi que algo baja; pero nunca mas de 3 dB ni sube nada
            ok (db < 0.8, "ANALOG " + std::to_string (mode) + " no sube el volumen (" + std::to_string (db) + " dB)");
            ok (db > -3.5, "ANALOG " + std::to_string (mode) + " no lo hunde (" + std::to_string (db) + " dB)");
        }
    }
}

// --------------------------------- AUTO PAN de potencia constante
static void testAutoPan()
{
    std::printf ("AUTO PAN no mueve el nivel total\n");
    auto energy = [] (float depth)
    {
        ac::ACDelayEngine E; E.prepare (FS, 512);
        ac::UnitParams u; u.mode = ac::Mode::Mono; u.timeL = u.timeR = 0.05f;
        u.feedback = 55.f; u.mix = 100.f; u.panDepth = depth; u.panRate = 3.f;
        solo (E, u, 0.f, 100.f);
        const int n = (int) (FS * 1.5);
        std::vector<float> L, R; impulse (L, R, n, 1.f);
        E.process (L.data(), R.data(), n);
        double s = 0; for (int i = 0; i < n; ++i) s += (double) L[(size_t) i] * L[(size_t) i] + (double) R[(size_t) i] * R[(size_t) i];
        return s;
    };
    const double e0 = energy (0.f), e1 = energy (100.f);
    const double db = 10.0 * std::log10 (e1 / std::max (1e-18, e0));
    ok (std::fabs (db) < 0.6, "con AUTO PAN al 100 por ciento la energia no cambia (" + std::to_string (db) + " dB)");
}

// ---------------------------- MIX a 0 y bypass: la senal sale intacta
static void testTransparency()
{
    std::printf ("Con MIX a 0 y en bypass la senal no se toca\n");
    for (int pass = 0; pass < 2; ++pass)
    {
        ac::ACDelayEngine E; E.prepare (FS, 512);
        ac::UnitParams u; u.mix = 0.f; u.feedback = 80.f; u.analog = 3; u.mode = ac::Mode::PingPong;
        ac::UnitParams off; off.on = false;
        E.setUnit (0, pass ? off : u); E.setUnit (1, off); E.setUnit (2, off);
        ac::MasterParams M; M.dry = 100.f; M.wet = 100.f; M.output = 0.f; M.bypass = (pass == 1);
        E.setMaster (M);

        const int n = 4096;
        std::vector<float> L ((size_t) n), R ((size_t) n), L0, R0;
        for (int i = 0; i < n; ++i) { L[(size_t) i] = 0.3f * std::sin (i * 0.05f); R[(size_t) i] = 0.3f * std::sin (i * 0.07f); }
        L0 = L; R0 = R;
        // dos bloques: el suavizado de ganancia ya ha llegado a su sitio
        E.process (L.data(), R.data(), n);
        std::vector<float> L2 = L0, R2 = R0;
        E.process (L2.data(), R2.data(), n);

        double d = 0; for (int i = 0; i < n; ++i) d = std::max (d, (double) std::fabs (L2[(size_t) i] - L0[(size_t) i]));
        ok (d < 0.002, std::string (pass ? "bypass" : "MIX 0") + " deja la senal igual (dif " + std::to_string (d) + ")");
    }
}

// -------------------- nada de deriva: el nivel de salida se mantiene estable
static void testNoDrift()
{
    std::printf ("Sin deriva de volumen a lo largo del tiempo\n");
    ac::ACDelayEngine E; E.prepare (FS, 512);
    ac::UnitParams a, b, c;
    a.mode = ac::Mode::Mono;     a.timeL = a.timeR = 0.12f; a.feedback = 35.f; a.mix = 30.f; a.analog = 1;
    b.mode = ac::Mode::PingPong; b.timeL = b.timeR = 0.25f; b.feedback = 45.f; b.mix = 25.f; b.send = 30.f;
    c.mode = ac::Mode::Dual;     c.timeL = 0.5f; c.timeR = 0.75f; c.feedback = 40.f; c.mix = 20.f; c.analog = 2;
    E.setUnit (0, a); E.setUnit (1, b); E.setUnit (2, c);
    ac::MasterParams M; M.dry = 100.f; M.wet = 50.f; E.setMaster (M);

    // a 48 kHz, 480 muestras = 10 ms exactos -> 100 bloques por segundo.
    // La fuente se modula a 0,5 Hz (2 s = 200 bloques), y las ventanas miden 4 s = 2 periodos
    // enteros, alineadas al mismo punto de la modulacion. Asi lo que se compara es el motor,
    // no en que parte de la onda cayo la medida.
    const int blk = 480, blocks = 1600;                 // 16 s
    const int winA0 = 200,  winA1 = 600;                // 2 s .. 6 s
    const int winB0 = 1200, winB1 = 1600;               // 12 s .. 16 s
    std::vector<float> L ((size_t) blk), R ((size_t) blk);
    double first = 0, last = 0; int nf = 0, nl = 0; long t = 0;
    for (int bI = 0; bI < blocks; ++bI)
    {
        for (int i = 0; i < blk; ++i, ++t)
        {
            const double x = 0.25 * std::sin (2 * M_PI * 220.0 * t / FS) * (0.6 + 0.4 * std::sin (2 * M_PI * 0.5 * t / FS));
            L[(size_t) i] = R[(size_t) i] = (float) x;
        }
        E.process (L.data(), R.data(), blk);
        const double r = rms (L);
        if (bI >= winA0 && bI < winA1) { first += r * r; ++nf; }
        if (bI >= winB0 && bI < winB1) { last  += r * r; ++nl; }
    }
    const double db = 10.0 * std::log10 ((last / nl) / std::max (1e-18, first / nf));
    ok (std::fabs (db) < 0.4, "tras 16 s el nivel es el mismo (" + std::to_string (db) + " dB)");
}

// ------------------------------ feedback alto: crece pero nunca revienta
static void testFeedbackSafety()
{
    std::printf ("Feedback al 200%% no revienta\n");
    ac::ACDelayEngine E; E.prepare (FS, 512);
    ac::UnitParams u; u.mode = ac::Mode::PingPong; u.timeL = u.timeR = 0.15f;
    u.feedback = 200.f; u.mix = 100.f;
    solo (E, u, 0.f, 100.f);

    const int blk = 512, blocks = (int) (FS * 20 / blk);
    std::vector<float> L ((size_t) blk), R ((size_t) blk);
    double worst = 0;
    for (int bI = 0; bI < blocks; ++bI)
    {
        std::fill (L.begin(), L.end(), 0.f); std::fill (R.begin(), R.end(), 0.f);
        if (bI == 0) { L[0] = 0.9f; R[0] = 0.9f; }
        E.process (L.data(), R.data(), blk);
        worst = std::max (worst, peak (L));
        worst = std::max (worst, peak (R));
    }
    ok (worst < 1.05, "la cola se queda por debajo de 0 dBFS (pico " + std::to_string (worst) + ")");
    ok (std::isfinite (worst), "no hay NaN ni infinitos");
}

// ------------------------------------------- DUCKING baja los ecos al cantar
static void testDucking()
{
    std::printf ("DUCKING aparta los ecos mientras hay senal\n");
    auto tail = [] (float duck)
    {
        ac::ACDelayEngine E; E.prepare (FS, 512);
        ac::UnitParams u; u.mode = ac::Mode::Mono; u.timeL = u.timeR = 0.2f;
        u.feedback = 60.f; u.mix = 100.f; u.duck = duck;
        solo (E, u, 0.f, 100.f);
        const int n = (int) (FS * 2.0);
        std::vector<float> L ((size_t) n, 0.f), R ((size_t) n, 0.f);
        // nota sostenida durante 1 s: con ducking los ecos deben quedar por debajo
        for (int i = 0; i < (int) (FS * 1.0); ++i) { const float v = 0.4f * std::sin (2 * (float) M_PI * 300.f * i / (float) FS); L[(size_t) i] = R[(size_t) i] = v; }
        E.process (L.data(), R.data(), n);
        return rms (L, (int) (FS * 0.4), (int) (FS * 0.95));
    };
    const double off = tail (0.f), on = tail (80.f);
    const double db = 20.0 * std::log10 (on / std::max (1e-12, off));
    ok (db < -6.0, "con DUCKING al 80 por ciento los ecos bajan de verdad (" + std::to_string (db) + " dB)");
    ok (db > -30.0, "pero no desaparecen del todo");
}

// -------------------------- cambiar el tiempo no produce clics
static void testTimeChange()
{
    std::printf ("Cambiar el tiempo no da clics\n");
    ac::ACDelayEngine E; E.prepare (FS, 512);
    ac::UnitParams u; u.mode = ac::Mode::Mono; u.timeL = u.timeR = 0.25f;
    u.feedback = 50.f; u.mix = 100.f;
    solo (E, u, 0.f, 100.f);

    const int blk = 256;
    std::vector<float> L ((size_t) blk), R ((size_t) blk);
    double worstJump = 0; float prev = 0; long t = 0;
    for (int bI = 0; bI < 400; ++bI)
    {
        for (int i = 0; i < blk; ++i, ++t) { const float v = 0.3f * std::sin (2 * (float) M_PI * 180.f * t / (float) FS); L[(size_t) i] = R[(size_t) i] = v; }
        if (bI == 150) { u.timeL = u.timeR = 0.375f; E.setUnit (0, u); }
        if (bI == 250) { u.timeL = u.timeR = 0.125f; E.setUnit (0, u); }
        E.process (L.data(), R.data(), blk);
        for (int i = 0; i < blk; ++i) { worstJump = std::max (worstJump, (double) std::fabs (L[(size_t) i] - prev)); prev = L[(size_t) i]; }
    }
    // a 180 Hz un salto de muestra a muestra legitimo es pequeno; un clic seria enorme
    ok (worstJump < 0.25, "sin saltos bruscos al cambiar el tiempo (" + std::to_string (worstJump) + ")");
}

// ------------------------------- el envio al reverb llega y respeta el 0
static void testSend()
{
    std::printf ("El envio al reverb funciona\n");
    auto energy = [] (float send)
    {
        ac::ACDelayEngine E; E.prepare (FS, 512);
        ac::UnitParams u; u.mode = ac::Mode::Mono; u.timeL = u.timeR = 0.1f;
        u.feedback = 20.f; u.mix = 100.f; u.send = send;
        solo (E, u, 0.f, 100.f);
        const int n = (int) (FS * 3.0);
        std::vector<float> L, R; impulse (L, R, n);
        E.process (L.data(), R.data(), n);
        // despues de 1,5 s solo puede quedar cola de reverb: el delay ya se apago
        return rms (L, (int) (FS * 1.5), n);
    };
    const double e0 = energy (0.f), e1 = energy (80.f);
    ok (e0 < 1e-5, "con SEND a 0 no hay cola de reverb");
    ok (e1 > e0 * 8 && e1 > 1e-6, "con SEND al 80 por ciento hay cola");
}

// --------------------------------- las tres unidades suenan a la vez
static void testThreeUnits()
{
    std::printf ("Las tres unidades suenan a la vez\n");
    ac::ACDelayEngine E; E.prepare (FS, 512);
    ac::UnitParams a, b, c;
    a.mode = ac::Mode::Mono;     a.timeL = a.timeR = 0.1f;  a.feedback = 0.f; a.mix = 100.f;
    b.mode = ac::Mode::Mono;     b.timeL = b.timeR = 0.3f;  b.feedback = 0.f; b.mix = 100.f;
    c.mode = ac::Mode::Mono;     c.timeL = c.timeR = 0.6f;  c.feedback = 0.f; c.mix = 100.f;
    E.setUnit (0, a); E.setUnit (1, b); E.setUnit (2, c);
    ac::MasterParams M; M.dry = 0.f; M.wet = 100.f; E.setMaster (M);

    const int n = (int) (FS * 1.0);
    std::vector<float> L, R; impulse (L, R, n);
    E.process (L.data(), R.data(), n);
    const int w = (int) (FS * 0.01);
    for (double t : { 0.1, 0.3, 0.6 })
    {
        const int at = (int) (FS * t);
        ok (peak (L, at - w, at + w) > 0.15, "hay eco en " + std::to_string ((int) (t * 1000)) + " ms");
    }
}

int main()
{
    std::printf ("\n==== AC DELAY — pruebas de DSP ====\n\n");
    testTap();
    testTiming();
    testPingPong();
    testDual();
    testPhase();
    testAnalogLevel();
    testAutoPan();
    testTransparency();
    testNoDrift();
    testFeedbackSafety();
    testDucking();
    testTimeChange();
    testSend();
    testThreeUnits();
    std::printf ("\n");
    if (fails == 0) { std::printf ("TODAS LAS PRUEBAS OK\n\n"); return 0; }
    std::printf ("%d PRUEBAS FALLAN\n\n", fails);
    return 1;
}
