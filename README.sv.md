# Tectonic

**Se jordytan röra sig, från det att den stelnade för 4,4 miljarder år sedan till i dag.**

![Pangea bryts upp, från 250 miljoner år sedan till i dag](docs/pangaea.gif)

Tectonic är en glob för att utforska djup tid. Dra i tidsreglaget och se
kontinenterna driva, superkontinenter fogas samman och brytas upp, istider
komma och gå och havsytan stiga och sjunka. Zooma sedan ner till några
kilometers höjd och studera en kustlinje, när som helst i historien.

Bakom den finns en publicerad vetenskaplig plattrekonstruktion, isvolym
uppmätt i djuphavssediment, detaljerade kustlinjer och höjddata. Där
vetenskapen tar slut säger appen det på skärmen.

*[In English](README.md)*

---

## Det här kan den

- **4,4 miljarder år på ett reglage.** Kontinenterna placeras enligt
  plattmodellen Müller m.fl. (2025) för de senaste 1,8 miljarder åren, med
  spridningsryggar, subduktionszoner (med taggar på den överskjutande plattan)
  och transformförkastningar, uppdaterade varje miljon år.
- **Geologisk tidsskala.** Eoner, eror, perioder och epoker enligt ICS i sina
  officiella färger, plus en rad för istiderna. Scrolla på tidsskalan för att
  zooma i tiden, från hela jordens historia ner till en enda istidscykel.
  Dubbelklicka på en period för att hoppa dit.
- **Istider som växer och smälter.**
  - De senaste 5,3 miljoner åren följer isvolym och havsnivå LR04‑kurvan
    (bentiska δ¹⁸O), så varje istid och mellanistid syns: Laurentide‑ och
    Weichselisen breder ut sig och drar sig tillbaka, havsisen växer och
    Doggerland och Beringia blir torrt land.
  - Äldre nedisningar följer sin kända tid och utbredning: Huron,
    snöbollsjorden under kryogenium, den andinsk‑sahariska, den
    senpaleozoiska över Gondwana, och Antarktis från 34 miljoner år sedan.
- **Havsnivå.** Låga havsnivåer blottlägger kontinentalsocklarna; höga
  översvämmar låglandet, som kritatidens innanhav.
- **Zooma till kusten.** GSHHG‑kustlinjer med 1,6 miljoner punkter och
  SRTM15+‑terräng med skuggning, från hela globen ner till cirka 3 km höjd.
- **Vad som händer.** En panel visar eon, era, period, epok och nedisning
  och listar händelser kring den valda tiden, från det sena tunga
  bombardemanget till de första civilisationerna.
- **Svenska och engelska.** Följer Omarchys språk och accentfärg, eller välj
  språk i appen.

## Bilder

| | |
|---|---|
| ![Pangea för 200 miljoner år sedan](docs/hero.png) **200 Ma**: Pangea börjar spricka, Centralatlanten öppnas. | ![Senaste glaciala maximum](docs/lgm.png) **21 ka**: senaste glaciala maximum, havsytan 122 m lägre. |
| ![Snöbollsjorden](docs/snowball.png) **690 Ma**: Sturt‑nedisningen, snöbollsjorden. | ![Is över Gondwana](docs/karoo.png) **310 Ma**: den senpaleozoiska istiden över Gondwana. |
| ![Mellersta krita](docs/cretaceous.png) **94 Ma**: kritatidens höga hav översvämmar låglandet. | ![Stockholms skärgård](docs/coast.png) **I dag**: Stockholms skärgård från 110 km höjd. |

## Installera

Tectonic är skrivet i C++/Qt 6 och ritas med OpenGL 3.3. Det är gjort för
[Omarchy](https://omarchy.org) och Arch Linux, men går att bygga överallt där
Qt 6 finns.

```sh
git clone https://github.com/motsognirr/tectonic.git
cd tectonic
bin/prepare-data   # första gången: laddar ner källorna och bygger data/ (~280 MB, 10–15 min)
bin/build
build/tectonic
```

`bin/install` bygger ett Arch‑paket med allt, även datan, och installerar det
med pacman så att Tectonic dyker upp i appstartaren.

Du behöver:
- **För att bygga:** `qt6-base`, `qt6-declarative`, `qt6-wayland`, `gcc` och `make`.
- **För `bin/prepare-data`:** [`uv`](https://docs.astral.sh/uv/), `opj_decompress` (från paketet `openjpeg2`) och en internetanslutning.

## Använda

| Tangent | Gör |
|---|---|
| Mellanslag | Spela upp eller pausa (tiden går mot nutid) |
| ← / → | Stega i tiden (Shift: tio gånger längre) |
| [ / ] | Långsammare / snabbare uppspelning |
| PgUp / PgDn | Zooma tidslinjen in / ut runt aktuell tid |
| 1 – 6 | Hela jordens historia, fanerozoikum, mesozoikum, kenozoikum, kvartär, senaste 150 000 åren |
| N | Hoppa till nutid |
| W A S D | Vrid globen |
| + / − | Zooma in / ut |
| Home | Återställ vyn |
| B C I L R G | Plattgränser, kustlinjer, is, havsnivå, terräng, gradnät |
| F | Helskärm |
| ? | Hjälp |
| Q | Avsluta |

Med musen drar du för att vrida globen, scrollar för att zooma mot pekaren
och dubbelklickar för att zooma in (högerknappen zoomar ut). På tidsskalan
scrollar du för att zooma i tiden, Shift‑drar eller mittendrar för att
panorera och dubbelklickar på en enhet för att visa just den. Uppspelningen
korsar alltid den synliga delen av tidslinjen på cirka 40 sekunder.

## Vad som är data och vad som är schematiskt

- **Plattor och plattgränser 1800–0 Ma** kommer från plattmodellen.
- **Kustlinjerna** är dagens, förda bakåt i tiden på sina plattor. Forntida
  kuster såg annorlunda ut.
- **Före 1,8 miljarder år** finns ingen rekonstruktion. Bara skorpa som är
  så gammal att den finns kvar i dag visas, och dess rörelser är påhittade.
  Det står i appen.
- **Isvolym och havsnivå de senaste 5,3 miljoner åren** kommer från LR04.
- **Inlandsisarnas former** är ellipser kring de verkliga iscentrumen, inte
  rekonstruerade isar.
- **Äldre nedisningar** följer litteraturens tider och breddgrader.
- **Höga havsnivåer** läggs på dagens terräng.
- **Landets färger** är schematiska klimatbälten efter paleobreddgrad.

Mer om hur appen fungerar och om datakällorna finns i den
[engelska README‑filen](README.md#how-it-works).

## Licens och källor

Koden är MIT‑licensierad (se [LICENSE](LICENSE)). Datan som byggs av
`bin/prepare-data` har egna licenser och ingår inte i repot. Datan kommer
från:
- plattmodellen Müller m.fl. 2025 / Cao m.fl. 2024 (CC BY 4.0)
- GSHHG (LGPL)
- SRTM15+
- LR04 (Lisiecki & Raymo 2005)
- ICS tidsskala 2024/12
