# Roaming

Ett fridfullt 3D-äventyrsspel i öppen värld skrivet i fristående **C++20 / WebAssembly** med en egen **WebGL2-renderare** för Firefox och Chrome.

Utforska en kuperad värld (`960 × 960 m`) med berg, ängar, skogar, bäckar, forsar, vattenfall, gruva, stugor, brunnar, dolda skattkistor och 3 glittrande uppåtvindar – rid på hästar, vargar och björnar (`+60` i rörelsehastighet), använd svärd, yxa och mugg, och träffa vänliga gnomes, människor och troll.

## Spela
- **Enklast lokalt (ingen webbserver behövs):** Ladda ner [`dist/roaming_standalone.html`](dist/roaming_standalone.html) och öppna filen direkt i Firefox eller Chrome.
- **Via webbserver / GitHub Pages:** Publicera innehållet i `dist/` (workflow finns i [`.github/workflows/pages.yml`](.github/workflows/pages.yml)).
- **Kontroller:** Stöd för både tangentbord/mus och handkontroll. Alla kontroller kan ändras i huvudmenyn eller pausmenyn (`Esc` / `Start`).

## Standardkontroller
- **Gå:** `W` `A` `S` `D` / Vänster spak
- **Hoppa / Springa:** `Mellanslag` / `Shift`
- **Interagera / Gräva / Öppna kista / Fyll mugg:** `E` (eller klicka)
- **Använd verktyg (Svärd / Yxa / Mugg):** Vänsterklick / `RT`
- **Rida / Stiga av:** `F` / `B` *(tämj vilda djur med `E`, spurt med `Shift`)*
- **Smyga (på/av):** `C` / `L3` *(kom nära vildhästar utan att skrämma dem)*
- **Vissla på riddjur:** `G` / `Ner`
- **Ryggsäck:** `B` / `Tab` / `Y`
- **Pausmeny:** `Esc` / `Start`

## Bygga och testa
Kräver `clang++` (18+), `lld` (`wasm-ld`) och `python3`.

```bash
./build.sh                        # Bygger dist/game.wasm (~2–3 s) och kopierar web/* -> dist/
python3 tools/make_standalone.py  # Skapar fristående dist/roaming_standalone.html
make test                         # Kompilerar och kör 13 nativa C++-enhetstester
```

För arkitektur, ABI-kontrakt och viktiga tekniska detaljer för vidareutveckling, se [`AGENTS.md`](AGENTS.md).
