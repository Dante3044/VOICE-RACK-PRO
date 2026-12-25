import { useMemo, useState } from "react";

// Todos los archivos del repositorio del plugin se importan como texto plano
const rawFiles = import.meta.glob(
  [
    "/CMakeLists.txt",
    "/README.md",
    "/Source/*.h",
    "/Source/*.cpp",
    "/.github/workflows/build.yml",
  ],
  { query: "?raw", import: "default", eager: true }
) as Record<string, string>;

const ORDER = [
  "/CMakeLists.txt",
  "/.github/workflows/build.yml",
  "/Source/PluginProcessor.h",
  "/Source/PluginProcessor.cpp",
  "/Source/PluginEditor.h",
  "/Source/PluginEditor.cpp",
  "/Source/CustomLookAndFeel.h",
  "/Source/DspModules.h",
  "/README.md",
];

const CHAIN = [
  ["01", "Input + Low Cut", "-18/+18 dB · HPF Butterworth 12 dB/oct · Off / 80 / 120 Hz"],
  ["02", "De-Boxy", "Banda dividida dinámica 250–400 Hz"],
  ["03", "De-Harsher", "Control dinámico suave 2–4 kHz"],
  ["04", "De-Esser", "Sidechain 5–8 kHz · salida GR para LEDs"],
  ["05", "Compresor", "COMP único · FAST (FET) / SMOOTH (óptico) · Auto Gain"],
  ["06", "Saturador", "TAPE / TUBE · oversampling 4x con crossfade"],
  ["07", "Fresh Air", "Shelf dinámico + excitador 10–16 kHz · Clarity"],
  ["08", "Width / Double", "Chorus/Haas solo en laterales · centro mono intacto"],
  ["09", "Delay", "Ping-pong estéreo · Time / Feedback / Mix · Ducking"],
  ["10", "Reverb", "FDN de 8 líneas plate/hall · Size / Mix · Ducking"],
  ["11", "Salida", "Mix dry/wet · Output · Gain Match · Bypass · VU"],
];

const STEPS = [
  {
    t: "Crea el repositorio",
    d: "En GitHub: New repository (vacío). No necesitas instalar nada en tu PC.",
  },
  {
    t: "Sube todos los archivos",
    d: "Arrastra CMakeLists.txt, la carpeta Source/ y la carpeta oculta .github/ (con workflows/build.yml) al repositorio.",
  },
  {
    t: "Espera la compilación",
    d: "Pestaña Actions → «Build VOICE RACK PRO (Windows VST3)». Tarda ~10 min la primera vez (descarga JUCE 8).",
  },
  {
    t: "Descarga el .zip",
    d: "En la ejecución terminada, sección Artifacts → VoiceRackPro-VST3-Windows. Copia el .vst3 a C:\\Program Files\\Common Files\\VST3.",
  },
];

function download(name: string, text: string) {
  const blob = new Blob([text], { type: "text/plain;charset=utf-8" });
  const a = document.createElement("a");
  a.href = URL.createObjectURL(blob);
  a.download = name;
  a.click();
  URL.revokeObjectURL(a.href);
}

export default function App() {
  const files = useMemo(() => {
    const keys = Object.keys(rawFiles);
    const sorted = [
      ...ORDER.filter((k) => keys.includes(k)),
      ...keys.filter((k) => !ORDER.includes(k)).sort(),
    ];
    return sorted.map((path) => ({
      path,
      label: path.replace(/^\//, ""),
      content: rawFiles[path],
      lines: rawFiles[path].split("\n").length,
    }));
  }, []);

  const [selected, setSelected] = useState(0);
  const [copied, setCopied] = useState(false);
  const current = files[selected];

  const copy = async () => {
    if (!current) return;
    try {
      await navigator.clipboard.writeText(current.content);
      setCopied(true);
      setTimeout(() => setCopied(false), 1500);
    } catch {
      /* clipboard no disponible */
    }
  };

  const totalLines = files.reduce((a, f) => a + f.lines, 0);

  return (
    <div className="min-h-screen bg-[#26241E] text-[#E6DEC8] font-sans">
      {/* Cabecera */}
      <header className="border-b border-black/50 bg-gradient-to-b from-[#4A463B] to-[#38352C] px-6 py-8 shadow-lg">
        <div className="mx-auto max-w-7xl">
          <div className="flex flex-wrap items-end justify-between gap-4">
            <div>
              <h1 className="text-4xl font-bold tracking-wide drop-shadow-[0_2px_0_rgba(0,0,0,0.5)] md:text-5xl">
                VOICE RACK PRO
              </h1>
              <p className="mt-1 text-xs tracking-[0.25em] text-[#E6DEC8]/80">
                ALL-IN-ONE VOCAL PRODUCTION CHAIN · VST3 · JUCE 8 / C++17
              </p>
            </div>
            <div className="flex gap-3 text-xs">
              <Badge>{files.length} archivos</Badge>
              <Badge>{totalLines.toLocaleString("es")} líneas</Badge>
              <Badge>Windows · GitHub Actions</Badge>
            </div>
          </div>
        </div>
      </header>

      <main className="mx-auto max-w-7xl space-y-10 px-6 py-10">
        {/* Pasos */}
        <section>
          <SectionTitle>Compilar en la nube en 4 pasos</SectionTitle>
          <div className="grid gap-4 md:grid-cols-4">
            {STEPS.map((s, i) => (
              <div
                key={s.t}
                className="rounded-md border border-black/60 bg-[#38352C] p-4 shadow-[inset_0_1px_0_rgba(255,255,255,0.08)]"
              >
                <div className="mb-2 flex h-8 w-8 items-center justify-center rounded-full border border-[#C9A961]/60 bg-black/30 text-sm font-bold text-[#C9A961]">
                  {i + 1}
                </div>
                <h3 className="font-semibold">{s.t}</h3>
                <p className="mt-1 text-sm leading-relaxed text-[#E6DEC8]/70">{s.d}</p>
              </div>
            ))}
          </div>
        </section>

        {/* Cadena */}
        <section>
          <SectionTitle>Cadena DSP (orden exacto en serie)</SectionTitle>
          <div className="grid gap-3 sm:grid-cols-2 lg:grid-cols-3">
            {CHAIN.map(([n, name, desc]) => (
              <div
                key={n}
                className="flex gap-3 rounded-md border border-black/60 bg-[#33302A] p-3"
              >
                <span className="font-mono text-lg font-bold text-[#C9A961]">{n}</span>
                <div>
                  <div className="text-sm font-semibold">{name}</div>
                  <div className="text-xs text-[#E6DEC8]/65">{desc}</div>
                </div>
              </div>
            ))}
          </div>
        </section>

        {/* Visor de código */}
        <section>
          <SectionTitle>Código fuente completo</SectionTitle>
          <div className="grid gap-4 lg:grid-cols-[260px_1fr]">
            <nav className="rounded-md border border-black/60 bg-[#2E2B24] p-2">
              {files.map((f, i) => (
                <button
                  key={f.path}
                  onClick={() => setSelected(i)}
                  className={`flex w-full items-center justify-between rounded px-3 py-2 text-left font-mono text-xs transition ${
                    i === selected
                      ? "bg-[#C9A961]/20 text-[#E6DEC8] ring-1 ring-[#C9A961]/50"
                      : "text-[#E6DEC8]/70 hover:bg-white/5"
                  }`}
                >
                  <span className="truncate">{f.label}</span>
                  <span className="ml-2 shrink-0 text-[10px] text-[#E6DEC8]/40">{f.lines}</span>
                </button>
              ))}
            </nav>

            <div className="min-w-0 overflow-hidden rounded-md border border-black/60 bg-[#1B1A16]">
              <div className="flex items-center justify-between border-b border-black/60 bg-[#2E2B24] px-4 py-2">
                <span className="truncate font-mono text-xs text-[#C9A961]">{current?.label}</span>
                <div className="flex gap-2">
                  <button
                    onClick={copy}
                    className="rounded border border-black/60 bg-[#4A463B] px-3 py-1 text-xs font-semibold hover:bg-[#5A5648]"
                  >
                    {copied ? "¡Copiado!" : "Copiar"}
                  </button>
                  <button
                    onClick={() =>
                      current && download(current.label.split("/").pop() ?? "file.txt", current.content)
                    }
                    className="rounded border border-black/60 bg-[#4A463B] px-3 py-1 text-xs font-semibold hover:bg-[#5A5648]"
                  >
                    Descargar
                  </button>
                </div>
              </div>
              <pre className="max-h-[640px] overflow-auto p-4 text-[12px] leading-5 text-[#D9D2BD]">
                <code>{current?.content}</code>
              </pre>
            </div>
          </div>
        </section>
      </main>

      <footer className="border-t border-black/50 py-6 text-center text-xs text-[#E6DEC8]/50">
        VOICE RACK PRO · Interfaz 1100×620 dibujada 100 % con juce::Graphics · sin imágenes externas
      </footer>
    </div>
  );
}

function SectionTitle({ children }: { children: React.ReactNode }) {
  return (
    <h2 className="mb-4 flex items-center gap-3 text-lg font-bold tracking-wide">
      <span className="h-px w-8 bg-[#C9A961]" />
      {children}
    </h2>
  );
}

function Badge({ children }: { children: React.ReactNode }) {
  return (
    <span className="rounded border border-black/60 bg-black/30 px-3 py-1 text-[#E6DEC8]/80">
      {children}
    </span>
  );
}
