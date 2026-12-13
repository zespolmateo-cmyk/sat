# Mateo Saturation Pro

Wielopasmowa saturacja VST3 (Windows) z modulacją i AI – drewniana obudowa, pokrętła 3D, logo M.
Niezależnie od wybranego typu zniekształcenia **Mateo Saturation Pro zawsze zachowuje kremowe, „producenckie” brzmienie** (moduł CREAM).

![Mateo Saturation Pro](docs/screenshot.png)

## Funkcje

| Funkcja | Mateo Saturation Pro |
|---|---|
| Style zniekształceń | **28** w 6 kategoriach: Tube, Tape, Saturation, Transformer, Amp, FX (Smudge, Breakdown, Foldback, Rectify, Destroy, Cream Fuzz) |
| Wielopasmowość | do **6 pasm**, zwrotnice 6 / 12 / 24 / 48 dB/okt, opcjonalnie **Linear Phase** |
| Parametry pasma | Drive (+ pan), Mix, Feedback (+ częstotliwość), Dynamika, Tone (Bass / Mid / Treble / Presence), Level (+ pan), Solo / Mute / On |
| Jakość | Normal (2x), **Good (8x)**, **Superb (32x)** nadpróbkowanie |
| Modulacja | **16-krokowe XLFO**, Envelope Generator (krzywe, detekcja transjentów), Envelope Follower, MIDI Source, XY Controller / XY Slider |
| Połączenia | **drag & drop**, macierz **50 slotów**, modulacja parametrów źródeł i głębokości slotów, wizualizacja modulacji na żywo |
| Wyświetlacz | interaktywny: analizator widma, przeciąganie zwrotnic, dodawanie pasm „+”, poziom / drive myszą, animowany „żar” saturacji |
| Sterowanie | MIDI Learn, cofnij / ponów, porównanie A/B + kopiowanie, Mid/Side, płynny bypass |
| Presety | 32 fabryczne (8 kategorii), presety użytkownika, presety sekcji (pasmo / LFO / EG / EF / MIDI) |
| Interfejs | rozmiary S / M / L / XL, swobodne skalowanie, pełny ekran, akceleracja GPU (OpenGL), podpowiedzi po polsku |
| AI | **AI SATURATION ASSIST** – słucha materiału, dobiera pasma, style, barwę i drive |
| Formaty | VST3 (64-bit) + aplikacja Standalone, wejście sidechain (dla EG/EF) |

## Kompilacja przez GitHub (tak samo jak poprzednie wtyczki Mateo)

1. Utwórz nowe repozytorium na GitHubie i wgraj **całą zawartość** tego folderu (razem z ukrytym folderem `.github`).
2. Zakładka **Actions** → workflow *Build Mateo Saturation Pro (Windows VST3)* uruchomi się sam (albo kliknij *Run workflow*).
3. Po ok. 10–15 min pobierz artefakt **Mateo-Saturation-Pro-Windows-VST3**. Znajdziesz w nim:
   - `Mateo Saturation Pro.vst3`: skopiuj do `C:\Program Files\Common Files\VST3\`,
   - `Mateo Saturation Pro.exe`: wersja Standalone,
   - `Mateo-Saturation-Pro-Setup.exe`: instalator, który sam kopiuje VST3 (jeśli krok Inno Setup się udał).
4. W DAW przeskanuj wtyczki. Wtyczka jest w kategorii *Fx / Distortion*, producent *Mateo*.

Lokalnie: `cmake -B build -A x64` i `cmake --build build --config Release` (Visual Studio 2022, CMake ≥ 3.22). JUCE 8.0.9 pobiera się automatycznie.

## Szybki start

1. Wybierz preset (np. *Wokale → Kremowy Lead Vocal*) albo kliknij **AI**.
2. Na wyświetlaczu kliknij **„+”** u dołu, aby dodać podział pasma. Uchwyty zwrotnic przeciągaj w poziomie, a prawy klik daje wybór nachylenia.
3. Kliknij pasmo i ustaw jego **styl**, **DRIVE**, **MIX** itd. w panelu pod wyświetlaczem.
4. Kliknij **+ ŹRÓDŁO**, dodaj np. Step LFO i **przeciągnij okrągły uchwyt** źródła na dowolne pokrętło. Pojawi się kolorowy łuk zakresu i punkt pokazujący bieżącą wartość.

### Wyświetlacz pasm
- Przeciąganie pasma w pionie zmienia **poziom**, z **Alt** zmienia **drive**. Kółko myszy też zmienia drive, a dwuklik ustawia poziom 0 dB.
- Nagłówek pasma zawiera włącznik, nazwę stylu oraz przyciski **S** (solo) i **M** (mute).
- Etykieta nachylenia pod uchwytem (6/12/24/48) przełącza nachylenie, a dwuklik na uchwycie usuwa podział.

### Modulacja
- Źródła: **Step LFO (XLFO)** do 16 kroków (rysowanie myszą, krzywe, glide, losowość, synchronizacja z tempem), **EG** (próg, ADSR, wyzwalanie: wejście / sidechain / pasmo / MIDI), **EF** (attack, release, tryb transjentów), **MIDI** (velocity, pitch bend, mod wheel, aftertouch, nuta, CC), **XY** (pad lub suwak, automatyzowalny).
- Uchwyt źródła możesz upuścić na pokrętło, na parametr innego źródła (np. Rate LFO) albo na suwak głębokości w panelu slotów (modulacja modulacji).
- Znaczek z liczbą przy pokrętle (albo prawy klik → *Modulacje…*) otwiera **panel slotów**: głębokość od -100 do +100%, włącz/wyłącz, usuń.

### AI SATURATION ASSIST
1. Kliknij **AI**, wybierz, co przetwarzasz (Lead Vocal, Backing Vocals, Perkusja, Bas, Mix Bus, Mastering, Gitary / Klawisze, Syntezatory), i charakter (Kremowy, Ciepły, Punch, Agresywny, Lo-Fi).
2. Kliknij **SŁUCHAJ I DOPASUJ** i odtwarzaj materiał w DAW przez ok. 6 s.
3. AI analizuje widmo i dynamikę, dobiera liczbę pasm, zwrotnice, style i barwę, a następnie **symuluje silnik na Twoim nagraniu** i dobiera drive (oraz w razie potrzeby mix), aby trafić w docelową ilość harmonicznych.
4. Wynik jest stosowany od razu, z opisem po polsku. **Cofnij zmiany AI** przywraca poprzednie ustawienia.

Działa w 100% lokalnie, bez internetu.

### CREAM: kremowe brzmienie zawsze
Moduł CREAM (pokrętło w nagłówku, domyślnie 65%) działa w każdym stylu:
- dynamicznie wygładza ostre harmoniczne 2.5–5 kHz,
- miękko zaokrągla górę,
- dodaje ciepła w dole,
- łagodnie ogranicza szczyty na wyjściu.

Każde pasmo ma też automatyczne wyrównanie głośności, więc drive zmienia barwę, a nie głośność.

### Skróty
- Ctrl+Z: cofnij. Ctrl+Shift+Z lub Ctrl+Y: ponów.
- Shift + przeciąganie: precyzyjna regulacja. Dwuklik: wartość domyślna.
- Prawy klik na pokrętle: MIDI Learn, usunięcie przypisania, modulacje.
- **MIDI LEARN** (dolny pasek): kliknij pokrętło, porusz kontrolerem i gotowe.

Presety użytkownika są zapisywane w `Dokumenty\Mateo\Mateo Saturation Pro\Presets` (`.mspreset`), a presety sekcji w `...\Sections`.

## Uwagi
- **Pro Tools / sterowniki sprzętowe Pro Tools:** dotyczą formatu AAX, a ta wtyczka jest VST3. W DAW działa standardowa automatyzacja i kontrolery przez MIDI Learn.
- **Presety Saturn 1 (V1)** nie dotyczą tej wtyczki. Ma własny format presetów.
- **GPU:** OpenGL jest domyślnie włączony na Windows. Przy problemach z wyświetlaniem wyłącz go: **SIZE → Akceleracja GPU**.
- **CPU:** typowo 3 pasma w trybie Normal zajmują około 1–2% rdzenia. **Superb (32x)** jest bardzo ciężki, najlepiej włączać go przy eksporcie.
- **Latencja:** Normal 4 próbki. Linear Phase dodaje ok. 1024 próbki przy 44.1/48 kHz. Wtyczka zgłasza latencję do DAW automatycznie.
- Wszystkie nazwy stylów, presetów i modułów są własne (Mateo). Wtyczka nie używa nazw ani grafik FabFilter.

## Testy (wykonane przy budowie)
- Suma 6 pasm względem wejścia: od -145 do -163 dB błędu (idealna rekonstrukcja) dla każdego nachylenia, w trybie min-phase i linear-phase.
- Tor czysty (mix 0%): 0.00 dB płaskości od 40 Hz do 18 kHz.
- 28 stylów przy drive 50%: poziom wyjścia w zakresie ±0.6 dB względem wejścia (auto-gain), bez NaN.
- 32 presety fabryczne: stabilne, poziom ±2 dB.
- Przełączanie liczby pasm / HQ / solo / on-off bez trzasków.
- Zapis i odczyt stanu (parametry, modulacja, MIDI Learn) oraz cofanie działają.
- AI trafia w docelową ilość harmonicznych z dokładnością ±0.2 dB, w czasie ok. 2.5–5 s.
