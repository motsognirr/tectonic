#include "timescale.h"

#include <QtGlobal>
#include <algorithm>

#define U(level, name, start, end, color) {level, QT_TRANSLATE_NOOP("Timescale", name), start, end, color}
#define E(text, start, end) {QT_TRANSLATE_NOOP("Timescale", text), start, end}

const std::vector<TimeUnit> &Timescale::units() {
    static const std::vector<TimeUnit> table = {
        U(0, "Hadean", 4567, 4031, "#AE027E"),
        U(0, "Archean", 4031, 2500, "#F0047F"),
        U(0, "Proterozoic", 2500, 538.8, "#F73563"),
        U(0, "Phanerozoic", 538.8, 0, "#9AD9DD"),

        U(1, "Eoarchean", 4031, 3600, "#DA037F"),
        U(1, "Paleoarchean", 3600, 3200, "#F4449F"),
        U(1, "Mesoarchean", 3200, 2800, "#F768A9"),
        U(1, "Neoarchean", 2800, 2500, "#F99BC1"),
        U(1, "Paleoproterozoic", 2500, 1600, "#F74370"),
        U(1, "Mesoproterozoic", 1600, 1000, "#FDB462"),
        U(1, "Neoproterozoic", 1000, 538.8, "#FEB342"),
        U(1, "Paleozoic", 538.8, 251.902, "#99C08D"),
        U(1, "Mesozoic", 251.902, 66.0, "#67C5CA"),
        U(1, "Cenozoic", 66.0, 0, "#F2F91D"),

        U(2, "Siderian", 2500, 2300, "#F74F7C"),
        U(2, "Rhyacian", 2300, 2050, "#F75B89"),
        U(2, "Orosirian", 2050, 1800, "#F76898"),
        U(2, "Statherian", 1800, 1600, "#F875A7"),
        U(2, "Calymmian", 1600, 1400, "#FDC07A"),
        U(2, "Ectasian", 1400, 1200, "#FDCC8A"),
        U(2, "Stenian", 1200, 1000, "#FED99A"),
        U(2, "Tonian", 1000, 720, "#FEBF4E"),
        U(2, "Cryogenian", 720, 635, "#FECC5C"),
        U(2, "Ediacaran", 635, 538.8, "#FED96A"),
        U(2, "Cambrian", 538.8, 486.85, "#7FA056"),
        U(2, "Ordovician", 486.85, 443.1, "#009270"),
        U(2, "Silurian", 443.1, 419.62, "#B3E1B6"),
        U(2, "Devonian", 419.62, 358.86, "#CB8C37"),
        U(2, "Carboniferous", 358.86, 298.9, "#67A599"),
        U(2, "Permian", 298.9, 251.902, "#F04028"),
        U(2, "Triassic", 251.902, 201.4, "#812B92"),
        U(2, "Jurassic", 201.4, 143.1, "#34B2C9"),
        U(2, "Cretaceous", 143.1, 66.0, "#7FC64E"),
        U(2, "Paleogene", 66.0, 23.03, "#FD9A52"),
        U(2, "Neogene", 23.03, 2.58, "#FFE619"),
        U(2, "Quaternary", 2.58, 0, "#F9F97F"),

        U(3, "Terreneuvian", 538.8, 521, "#8CB06C"),
        U(3, "Cambrian Series 2", 521, 506.5, "#99C078"),
        U(3, "Miaolingian", 506.5, 497, "#A6CF86"),
        U(3, "Furongian", 497, 486.85, "#B3E095"),
        U(3, "Early Ordovician", 486.85, 471.26, "#1A9D6F"),
        U(3, "Middle Ordovician", 471.26, 458.18, "#4DB47E"),
        U(3, "Late Ordovician", 458.18, 443.1, "#7FCA93"),
        U(3, "Llandovery", 443.1, 432.93, "#99D7B3"),
        U(3, "Wenlock", 432.93, 426.74, "#B3E1C2"),
        U(3, "Ludlow", 426.74, 422.73, "#BFE6CF"),
        U(3, "Pridoli", 422.73, 419.62, "#E6F5E1"),
        U(3, "Early Devonian", 419.62, 393.47, "#E5AC4D"),
        U(3, "Middle Devonian", 393.47, 382.31, "#F1C868"),
        U(3, "Late Devonian", 382.31, 358.86, "#F1E19D"),
        U(3, "Mississippian", 358.86, 323.4, "#678F66"),
        U(3, "Pennsylvanian", 323.4, 298.9, "#99C2B5"),
        U(3, "Cisuralian", 298.9, 274.4, "#EF5845"),
        U(3, "Guadalupian", 274.4, 259.51, "#FB745C"),
        U(3, "Lopingian", 259.51, 251.902, "#FBA794"),
        U(3, "Early Triassic", 251.902, 246.7, "#983999"),
        U(3, "Middle Triassic", 246.7, 237, "#B168B1"),
        U(3, "Late Triassic", 237, 201.4, "#BD8CC3"),
        U(3, "Early Jurassic", 201.4, 174.7, "#42AED0"),
        U(3, "Middle Jurassic", 174.7, 161.5, "#80CFD8"),
        U(3, "Late Jurassic", 161.5, 143.1, "#B3E3EE"),
        U(3, "Early Cretaceous", 143.1, 100.5, "#8CCD57"),
        U(3, "Late Cretaceous", 100.5, 66.0, "#A6D84A"),
        U(3, "Paleocene", 66.0, 56.0, "#FDA75F"),
        U(3, "Eocene", 56.0, 33.9, "#FDB46C"),
        U(3, "Oligocene", 33.9, 23.03, "#FEC07A"),
        U(3, "Miocene", 23.03, 5.333, "#FFFF00"),
        U(3, "Pliocene", 5.333, 2.58, "#FFFF99"),
        U(3, "Pleistocene", 2.58, 0.0117, "#FFF2AE"),
        U(3, "Holocene", 0.0117, 0, "#FEF2E0"),
    };
    return table;
}

const std::vector<HistoryEvent> &Timescale::events() {
    static const std::vector<HistoryEvent> table = {
        E("The magma ocean has solidified; the first crust and oceans form", 4400, 4250),
        E("Oldest known mineral grains (Jack Hills zircons, 4.4 Ga)", 4420, 4380),
        E("Late Heavy Bombardment of asteroid impacts (debated)", 4100, 3800),
        E("Oldest preserved rocks (Acasta gneiss)", 4031, 3940),
        E("Earliest signs of life; stromatolites from 3.5 Ga", 3800, 3400),
        E("Vaalbara, possibly the first supercontinent", 3600, 2800),
        E("Kenorland / Superia supercontinent", 2700, 2450),
        E("Great Oxidation Event: oxygen accumulates in the atmosphere", 2450, 2200),
        E("Columbia (Nuna) supercontinent", 1850, 1350),
        E("Earliest eukaryotic cells", 1850, 1600),
        E("Rodinia supercontinent", 1100, 750),
        E("Snowball Earth episodes", 717, 635),
        E("Ediacaran biota: first large multicellular animals", 575, 539),
        E("Cambrian explosion of animal life", 539, 510),
        E("Gondwana assembled", 550, 180),
        E("First land plants", 470, 430),
        E("End-Ordovician mass extinction", 445.5, 443.5),
        E("Late Devonian mass extinctions", 372.5, 359),
        E("First tetrapods walk on land", 375, 360),
        E("Coal forests of the Carboniferous", 350, 300),
        E("Pangaea supercontinent", 335, 175),
        E("End-Permian mass extinction, the Great Dying", 252.5, 251.5),
        E("Age of the dinosaurs", 233, 66),
        E("The Central Atlantic opens; Pangaea breaks up", 195, 170),
        E("South Atlantic opens", 135, 110),
        E("Chicxulub impact and end-Cretaceous mass extinction", 66.3, 65.7),
        E("Paleocene-Eocene Thermal Maximum", 56.1, 55.8),
        E("India collides with Asia; the Himalaya rises", 55, 35),
        E("Antarctic ice sheet forms", 34.2, 33.4),
        E("Drake Passage opens; Antarctic Circumpolar Current", 34, 30),
        E("Messinian salinity crisis: the Mediterranean dries out", 5.97, 5.33),
        E("Isthmus of Panama closes", 3.5, 2.7),
        E("Northern hemisphere ice sheets begin to grow", 2.8, 2.5),
        E("Genus Homo appears", 2.8, 2.3),
        E("Mid-Pleistocene Transition to 100,000-year glacial cycles", 1.25, 0.7),
        E("Homo sapiens appears", 0.3, 0.2),
        E("Last Glacial Maximum: sea level about 125 m lower", 0.026, 0.019),
        E("Doggerland and Beringia are dry land", 0.07, 0.009),
        E("Agriculture and the first civilisations", 0.0117, 0.0),
    };
    return table;
}

const TimeUnit *Timescale::unitAt(int level, double ma) {
    for (const auto &u : units())
        if (u.level == level && ma <= u.start && (ma > u.end || (u.end == 0 && ma >= 0)))
            return &u;
    return nullptr;
}

std::vector<const HistoryEvent *> Timescale::eventsAt(double ma, double window) {
    // Events under way come first, then those nearest in time; a handful is
    // enough to read while scrubbing.
    std::vector<std::pair<double, const HistoryEvent *>> found;
    for (const auto &e : events()) {
        const double pad = std::max(0.0, window - (e.start - e.end)) / 2;
        if (ma <= e.start + pad && ma >= e.end - pad) {
            const double distance = ma > e.start ? ma - e.start : ma < e.end ? e.end - ma : -1.0;
            found.emplace_back(distance, &e);
        }
    }
    std::stable_sort(found.begin(), found.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    std::vector<const HistoryEvent *> result;
    for (size_t i = 0; i < found.size() && i < 5; ++i)
        result.push_back(found[i].second);
    std::sort(result.begin(), result.end(), [](const auto *a, const auto *b) { return a->start > b->start; });
    return result;
}
