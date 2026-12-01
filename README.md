# Donatello Audio Rack

Rack de efectos de Donatello como plugin **VST3 / AU** (Mac) y **VST3** (Windows).

Cadena: Input → Sweet Trick → Dual Comp → Silk → Triple Space → Echology → Output

- `Source/dsp/` — motor de audio (C++ puro, sin dependencias).
- `tests/` — pruebas del motor con las mismas mediciones que en Donatello.
- Cada `push` compila automáticamente en GitHub Actions (pestaña **Actions** → artefactos).
