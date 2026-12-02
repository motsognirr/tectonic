"""Builds the data files tectonic reads at runtime.

Run with `bin/prepare-data` (uv run python prepare.py). Inputs are downloaded
into ../.cache on first use; outputs go to ../data. The app itself never needs
Python: everything heavy (partitioning coastlines into plates, triangulating,
sampling rotations, resolving plate boundaries) happens here once.

Sources:
  - Plate model: Müller et al. 2025 (based on Cao et al. 2024), 1800-0 Ma,
    fetched with plate-model-manager. CC BY 4.0.
  - Coastlines: GSHHG 2.3.7 (Wessel & Smith), LGPL.
  - Relief: SRTM15+ v2.7 at 2 arc minutes, served by the GMT data server.
  - Ice volume: LR04 benthic d18O stack (Lisiecki & Raymo 2005).
"""

import glob
import json
import math
import os
import struct
import subprocess
import sys
import time
import urllib.request
import zipfile
from concurrent.futures import ProcessPoolExecutor

import mapbox_earcut as earcut
import numpy as np
import pygplates
import shapefile
import shapely
from shapely.geometry import Polygon, box

HERE = os.path.dirname(os.path.abspath(__file__))
CACHE = os.path.join(HERE, "..", ".cache")
OUT = os.path.join(HERE, "..", "data")
MODEL = os.path.join(CACHE, "models", "muller2025")
MODEL_START = 1800  # Ma, oldest time the plate model reconstructs
TIME_STEP = 1.0  # Ma between rotation samples and boundary snapshots

GSHHG_URL = "https://www.soest.hawaii.edu/pwessel/gshhg/gshhg-shp-2.3.7.zip"
RELIEF_URL = "https://oceania.generic-mapping-tools.org/server/earth/earth_relief/earth_relief_02m_p/"
LR04_URL = "https://lorraine-lisiecki.com/LR04stack.txt"


def log(*args):
    print(time.strftime("%H:%M:%S"), *args, flush=True)


def download(url, path):
    if os.path.exists(path):
        return path
    os.makedirs(os.path.dirname(path), exist_ok=True)
    log("download", url)
    tmp = path + ".part"
    urllib.request.urlretrieve(url, tmp)
    os.replace(tmp, path)
    return path


# ---------------------------------------------------------------- inputs


def fetch_inputs():
    if not os.path.exists(os.path.join(MODEL, "Rotations")):
        from plate_model_manager import PlateModelManager

        model = PlateModelManager().get_model("muller2025", data_dir=os.path.join(CACHE, "models"))
        for layer in ["StaticPolygons", "ContinentalPolygons", "Topologies"]:
            model.get_layer(layer)
        model.get_rotation_model()
    gshhg = os.path.join(CACHE, "gshhg")
    if not os.path.exists(os.path.join(gshhg, "GSHHS_shp")):
        z = download(GSHHG_URL, os.path.join(gshhg, "gshhg-shp.zip"))
        zipfile.ZipFile(z).extractall(gshhg)
    download(LR04_URL, os.path.join(CACHE, "LR04stack.txt"))
    for row in ["N30", "S30", "S90"]:
        for col in ["W180", "W120", "W060", "E000", "E060", "E120"]:
            name = f"{row}{col}.earth_relief_02m_p.jp2"
            download(RELIEF_URL + name, os.path.join(CACHE, "relief02", name))


def rotation_model():
    return pygplates.RotationModel(sorted(glob.glob(os.path.join(MODEL, "Rotations", "*.rot"))))


# ---------------------------------------------------------------- polygons


def wrapped_polygons(feature, wrapper):
    """A feature's present-day polygon(s) as shapely lon/lat polygons, split at the antimeridian."""
    result = []
    for geometry in feature.get_geometries():
        if not isinstance(geometry, pygplates.PolygonOnSphere):
            continue
        for wrapped in wrapper.wrap(geometry):
            ring = [(p.get_longitude(), p.get_latitude()) for p in wrapped.get_exterior_points()]
            if len(ring) < 3:
                continue
            poly = shapely.make_valid(Polygon(ring))
            result.extend(polygon_parts(poly))
    return result


def polygon_parts(geom):
    if geom is None or geom.is_empty:
        return []
    if geom.geom_type == "Polygon":
        return [geom]
    if geom.geom_type in ("MultiPolygon", "GeometryCollection"):
        out = []
        for g in geom.geoms:
            out.extend(polygon_parts(g))
        return out
    return []


def load_model_polygons(path):
    """Polygons with (plate id, begin time) from a plate-model feature collection."""
    wrapper = pygplates.DateLineWrapper()
    polys, plates, begins = [], [], []
    for feature in pygplates.FeatureCollection(path):
        begin, _ = feature.get_valid_time()
        if not math.isfinite(begin):
            # A few Baltic blocks carry no age ("distant past"): give the
            # Archean cratons (Kola, Karelia) an Archean age and the rest the
            # Svecofennian one, rather than letting them exist forever.
            begin = 3500.0 if "Craton" in (feature.get_name() or "") else 1900.0
        begin = float(begin)
        pid = feature.get_reconstruction_plate_id()
        for poly in wrapped_polygons(feature, wrapper):
            polys.append(poly)
            plates.append(pid)
            begins.append(begin)
    return polys, np.array(plates), np.array(begins)


def load_gshhg(resolution, level):
    reader = shapefile.Reader(os.path.join(CACHE, "gshhg", "GSHHS_shp", resolution, f"GSHHS_{resolution}_L{level}"))
    polys = []
    for shape in reader.shapes():
        pts = shape.points
        parts = list(shape.parts) + [len(pts)]
        for a, b in zip(parts[:-1], parts[1:]):
            ring = pts[a:b]
            if len(ring) >= 4:
                polys.extend(polygon_parts(shapely.make_valid(Polygon(ring))))
    return polys


def to_xyz(lon, lat):
    lon = np.radians(lon)
    lat = np.radians(lat)
    c = np.cos(lat)
    return np.stack([c * np.cos(lon), c * np.sin(lon), np.sin(lat)], axis=-1)


class MeshBuilder:
    """Triangulates polygons cell by cell so no triangle spans more than a few
    degrees: the globe draws land without a depth buffer and relies on
    back-face culling to hide the far side, which needs small triangles that
    hug the sphere."""

    def __init__(self, cell_degrees):
        self.cell = cell_degrees
        self.vertices = []  # arrays (n, 6): x y z plate begin extra
        self.indices = []
        self.chunks = []  # (plate index, cx, cy, cz, radius, first, count)
        self.base = 0
        self.index_count = 0

    def add(self, poly, plate_index, begin, extra=0.0, chunk_key=None):
        rings = [np.asarray(poly.exterior.coords)[:-1]] + [np.asarray(r.coords)[:-1] for r in poly.interiors]
        rings = [r for r in rings if len(r) >= 3]
        if not rings:
            return 0
        flat = np.concatenate(rings).astype(np.float64)
        ends = np.cumsum([len(r) for r in rings]).astype(np.uint32)
        tris = earcut.triangulate_float64(flat, ends).astype(np.int64).reshape(-1, 3)
        if len(tris) == 0:
            return 0
        xyz = to_xyz(flat[:, 0], flat[:, 1])
        a, b, c = xyz[tris[:, 0]], xyz[tris[:, 1]], xyz[tris[:, 2]]
        normal = np.cross(b - a, c - a)
        flip = np.einsum("ij,ij->i", normal, a + b + c) < 0
        tris[flip] = tris[flip][:, [0, 2, 1]]
        n = len(flat)
        v = np.empty((n, 6), np.float32)
        v[:, :3] = xyz
        v[:, 3] = plate_index
        v[:, 4] = begin
        v[:, 5] = extra
        self.vertices.append(v)
        self.indices.append((tris + self.base).astype(np.uint32).ravel())
        self.base += n
        return len(tris) * 3

    def build(self, pieces):
        """pieces: iterable of (cell_key, polygon, plate_index, begin, extra), grouped into chunks."""
        groups = {}
        for key, poly, plate_index, begin, extra in pieces:
            groups.setdefault((key, plate_index), []).append((poly, begin, extra))
        for (key, plate_index), items in sorted(groups.items()):
            first = self.index_count
            count = 0
            bounds = []
            for poly, begin, extra in items:
                count += self.add(poly, plate_index, begin, extra)
                bounds.append(poly.bounds)
            if count == 0:
                continue
            b = np.array(bounds)
            lon0, lat0, lon1, lat1 = b[:, 0].min(), b[:, 1].min(), b[:, 2].max(), b[:, 3].max()
            corners = to_xyz(np.array([lon0, lon1, lon0, lon1, (lon0 + lon1) / 2]),
                             np.array([lat0, lat0, lat1, lat1, (lat0 + lat1) / 2]))
            center = corners.mean(axis=0)
            center /= np.linalg.norm(center)
            radius = float(np.max(np.arccos(np.clip(corners @ center, -1, 1))))
            self.chunks.append((plate_index, *center, radius, first, count))
            self.index_count += count

    def write(self, path):
        vertices = np.concatenate(self.vertices) if self.vertices else np.zeros((0, 6), np.float32)
        indices = np.concatenate(self.indices) if self.indices else np.zeros(0, np.uint32)
        chunks = self.chunks
        with open(path, "wb") as f:
            f.write(b"TMSH")
            f.write(struct.pack("<III", len(vertices), len(indices), len(chunks)))
            f.write(vertices.astype("<f4").tobytes())
            f.write(indices.astype("<u4").tobytes())
            for plate, cx, cy, cz, radius, first, count in chunks:
                f.write(struct.pack("<IffffII", plate, cx, cy, cz, radius, first, count))
        log(f"  {os.path.basename(path)}: {len(vertices)} vertices, {len(indices) // 3} triangles, {len(chunks)} chunks")


def supercell_boxes(size):
    for lon in range(-180, 180, size):
        for lat in range(-90, 90, size):
            yield lon, lat, box(lon, lat, lon + size, lat + size)


def partition(polys, plate_polys, plate_ids, plate_begins, plate_index, cell, extra_of=None, plate_extra=None):
    """Cuts polygons by the plate polygons and a lon/lat grid of `cell` degrees.

    Yields (cell key, piece, plate index, begin, extra). Hierarchical 30 degree
    supercells keep the clipping of continent-sized polygons cheap."""
    poly_tree = shapely.STRtree(polys)
    plate_tree = shapely.STRtree(plate_polys)
    for lon, lat, sbox in supercell_boxes(30):
        src = [polys[i] for i in poly_tree.query(sbox, predicate="intersects")]
        if not src:
            continue
        land = shapely.union_all([shapely.intersection(p, sbox) for p in src])
        land = shapely.make_valid(land)
        if land.is_empty:
            continue
        for j in plate_tree.query(sbox, predicate="intersects"):
            piece = shapely.intersection(land, shapely.intersection(plate_polys[j], sbox))
            if piece.is_empty:
                continue
            pid = int(plate_ids[j])
            begin = float(plate_begins[j])
            extra = float(plate_extra[j]) if plate_extra is not None else 0.0
            for clon in np.arange(lon, lon + 30, cell):
                for clat in np.arange(lat, lat + 30, cell):
                    cbox = box(clon, clat, clon + cell, clat + cell)
                    if not piece.intersects(cbox):
                        continue
                    for part in polygon_parts(shapely.intersection(piece, cbox)):
                        if part.area > 1e-10:
                            yield (float(clon), float(clat)), part, plate_index[pid], begin, extra


# ---------------------------------------------------------------- outputs


def write_rotations(plate_ids, model):
    """Absolute (mantle frame) rotation of each plate, sampled every TIME_STEP Ma,
    as unit quaternions (w, x, y, z) that take present-day positions to the past."""
    times = np.arange(0, MODEL_START + TIME_STEP / 2, TIME_STEP)
    data = np.zeros((len(plate_ids), len(times), 4), np.float32)
    for i, pid in enumerate(plate_ids):
        prev = None
        for k, t in enumerate(times):
            axis, angle = model.get_rotation(float(t), int(pid)).get_euler_pole_and_angle()
            x, y, z = axis.to_xyz()
            s = math.sin(angle / 2)
            q = np.array([math.cos(angle / 2), x * s, y * s, z * s])
            # Keep consecutive samples on the same hemisphere so slerp takes
            # the short way.
            if prev is not None and np.dot(q, prev) < 0:
                q = -q
            data[i, k] = q
            prev = q
    with open(os.path.join(OUT, "rotations.bin"), "wb") as f:
        f.write(b"TROT")
        f.write(struct.pack("<IIf", len(plate_ids), len(times), TIME_STEP))
        f.write(np.asarray(plate_ids, "<i4").tobytes())
        f.write(data.astype("<f4").tobytes())
    log(f"  rotations.bin: {len(plate_ids)} plates x {len(times)} samples")


def write_relief():
    """Mosaics the 2' SRTM15+ tiles into one 10800x5400 int16 grid, north row
    first, in units of half metres (the server's own scaling)."""
    path = os.path.join(OUT, "relief.i16")
    tile = 1800
    grid = np.zeros((3 * tile, 6 * tile), np.int16)
    rows = {"N30": 0, "S30": 1, "S90": 2}
    cols = {"W180": 0, "W120": 1, "W060": 2, "E000": 3, "E060": 4, "E120": 5}
    tmp = os.path.join(CACHE, "tile.rawl")
    for r, ri in rows.items():
        for c, ci in cols.items():
            src = os.path.join(CACHE, "relief02", f"{r}{c}.earth_relief_02m_p.jp2")
            subprocess.run(["opj_decompress", "-i", src, "-o", tmp], check=True, capture_output=True)
            data = np.fromfile(tmp, "<i2").reshape(tile, tile)
            grid[ri * tile:(ri + 1) * tile, ci * tile:(ci + 1) * tile] = data
    os.remove(tmp)
    grid.astype("<i2").tofile(path)
    log(f"  relief.i16: {grid.shape[1]}x{grid.shape[0]}, {grid.min() / 2:.0f}..{grid.max() / 2:.0f} m")
    return grid


def write_lr04():
    ages, d18o = [], []
    with open(os.path.join(CACHE, "LR04stack.txt"), encoding="latin-1") as f:
        for line in f:
            parts = line.split()
            if len(parts) >= 2:
                try:
                    ages.append(float(parts[0]) / 1000.0)
                    d18o.append(float(parts[1]))
                except ValueError:
                    pass
    with open(os.path.join(OUT, "lr04.json"), "w") as f:
        json.dump({"source": "Lisiecki & Raymo 2005, LR04 benthic d18O stack",
                   "age_ma": ages, "d18o": d18o}, f, separators=(",", ":"))
    log(f"  lr04.json: {len(ages)} samples to {ages[-1]} Ma")


BOUNDARY_TYPES = {"MidOceanRidge": 1, "ContinentalRift": 1, "SubductionZone": 2, "Transform": 3}


def boundary_snapshot(t):
    model = rotation_model()
    files = [pygplates.FeatureCollection(x) for x in sorted(glob.glob(os.path.join(MODEL, "Topologies", "*.gpml")))]
    return _snapshot(pygplates.TopologicalModel(files, model), t)


_TOPOLOGY = None


def _init_worker():
    global _TOPOLOGY
    model = rotation_model()
    files = [pygplates.FeatureCollection(x) for x in sorted(glob.glob(os.path.join(MODEL, "Topologies", "*.gpml")))]
    _TOPOLOGY = pygplates.TopologicalModel(files, model)


def _snapshot_worker(t):
    return _snapshot(_TOPOLOGY, t)


def _snapshot(topology, t):
    """Resolved plate boundaries at time t as line strips: (type, polarity, lon/lat array)."""
    snapshot = topology.topological_snapshot(float(t))
    strips = []
    for section in snapshot.get_resolved_topological_sections():
        feature = section.get_topological_section_feature()
        kind = BOUNDARY_TYPES.get(feature.get_feature_type().get_name(), 0)
        polarity = 0
        if kind == 2:
            value = feature.get_enumeration(pygplates.PropertyName.gpml_subduction_polarity, "Unknown")
            polarity = {"Left": 1, "Right": 2}.get(value, 0)
        for segment in section.get_shared_sub_segments():
            geom = segment.get_resolved_geometry()
            if geom is None:
                continue
            line = pygplates.PolylineOnSphere(geom).to_tessellated(math.radians(1.0))
            pts = np.array([p.to_lat_lon() for p in line.get_points()], np.float32)
            if len(pts) >= 2:
                # Shared sub-segments keep their section feature's direction,
                # so the feature's polarity says which side the teeth go on.
                strips.append((kind, polarity, pts))
    return t, strips


def write_boundaries():
    times = np.arange(0, MODEL_START + TIME_STEP / 2, TIME_STEP)
    results = {}
    with ProcessPoolExecutor(max_workers=os.cpu_count(), initializer=_init_worker) as pool:
        for t, strips in pool.map(_snapshot_worker, times, chunksize=8):
            results[t] = strips
    path = os.path.join(OUT, "boundaries.bin")
    total = 0
    with open(path, "wb") as f:
        f.write(b"TBND")
        f.write(struct.pack("<If", len(times), TIME_STEP))
        for t in times:
            strips = results[t]
            f.write(struct.pack("<I", len(strips)))
            for kind, polarity, pts in strips:
                q = np.round(pts * 100).astype("<i2")  # lat, lon in 1/100 degree
                f.write(struct.pack("<BBH", kind, polarity, len(q)))
                f.write(q.tobytes())
                total += len(q)
    log(f"  boundaries.bin: {len(times)} snapshots, {total} points")


def point_plates(lonlat, plate_polys, plate_ids):
    tree = shapely.STRtree(plate_polys)
    pts = shapely.points(lonlat)
    out = np.zeros(len(pts), np.int64)
    pi, gi = tree.query(pts, predicate="within")
    out[pi] = plate_ids[gi]
    missing = np.setdiff1d(np.arange(len(pts)), pi)
    if len(missing):
        near = tree.nearest(pts[missing])
        out[missing] = plate_ids[near]
    return out


def write_lines(path, polys, plate_polys, plate_ids, plate_begins, plate_index):
    """Coastline outlines as GL_LINES: each vertex carries its plate and begin time."""
    tree = shapely.STRtree(plate_polys)
    rings = []
    for p in polys:
        rings.append(np.asarray(p.exterior.coords))
        rings.extend(np.asarray(r.coords) for r in p.interiors)
    coords = np.concatenate(rings)
    pts = shapely.points(coords)
    owner = np.full(len(pts), -1, np.int64)
    pi, gi = tree.query(pts, predicate="intersects")
    owner[pi] = gi
    missing = np.where(owner < 0)[0]
    if len(missing):
        owner[missing] = tree.nearest(pts[missing])
    v = np.empty((len(coords), 6), np.float32)
    v[:, :3] = to_xyz(coords[:, 0], coords[:, 1])
    v[:, 3] = [plate_index[int(plate_ids[o])] for o in owner]
    v[:, 4] = plate_begins[owner]
    v[:, 5] = 0
    idx = []
    start = 0
    for r in rings:
        n = len(r)
        a = np.arange(start, start + n - 1)
        b = a + 1
        same = owner[a] == owner[b]
        idx.append(np.stack([a[same], b[same]], axis=1).ravel())
        start += n
    idx = np.concatenate(idx).astype("<u4")
    with open(path, "wb") as f:
        f.write(b"TLIN")
        f.write(struct.pack("<II", len(v), len(idx)))
        f.write(v.astype("<f4").tobytes())
        f.write(idx.tobytes())
    log(f"  {os.path.basename(path)}: {len(v)} vertices, {len(idx) // 2} segments")


# Ice-sheet nucleation regions for the Quaternary model: present-day centre,
# semi-axes (great-circle degrees, east-west then north-south) at the Last
# Glacial Maximum, present-day size, and whether they need the northern
# hemisphere glaciation (after ~2.7 Ma). Extents are rough outlines of the LGM
# ice sheets (Laurentide to ~39 N, Fennoscandian to ~52 N) and are drawn
# schematically, not from an ice-sheet reconstruction.
ICE_SHEETS = [
    # name, lon, lat, a_lgm, b_lgm, a_now, b_now, onset (ice index at which it starts to grow)
    ("Laurentide", -86.0, 58.5, 21.0, 20.0, 0.0, 0.0, 0.05),
    ("Cordilleran", -127.0, 56.0, 6.5, 12.0, 0.0, 0.0, 0.3),
    ("Innuitian", -85.0, 78.5, 8.0, 5.0, 2.5, 2.0, 0.2),
    ("Fennoscandian", 18.0, 63.0, 15.5, 11.5, 0.0, 0.0, 0.1),
    ("British-Irish", -4.5, 55.5, 4.5, 4.5, 0.0, 0.0, 0.45),
    ("Barents-Kara", 50.0, 76.0, 12.0, 7.0, 0.8, 0.8, 0.35),
    ("Greenland", -41.0, 72.5, 7.5, 13.5, 6.2, 12.0, 0.0),
    ("Iceland", -18.5, 64.8, 3.6, 2.6, 0.8, 0.6, 0.0),
    ("Alps", 10.0, 46.5, 4.0, 1.6, 0.3, 0.2, 0.25),
    ("Patagonia", -72.5, -47.0, 2.0, 9.5, 0.6, 3.5, 0.15),
    ("Southern Alps", 170.5, -43.5, 1.2, 3.0, 0.15, 0.4, 0.2),
    ("Tibet", 88.0, 31.0, 7.0, 3.5, 0.6, 0.4, 0.35),
]


def main():
    os.makedirs(OUT, exist_ok=True)
    fetch_inputs()
    steps = sys.argv[1:] or ["crust", "land", "lakes", "rotations", "relief", "lr04", "boundaries"]

    log("loading plate polygons")
    static_polys, static_ids, static_begins = load_model_polygons(os.path.join(MODEL, "StaticPolygons", "static_polygons.gpmlz"))
    crust_polys, crust_ids, crust_begins = load_model_polygons(os.path.join(MODEL, "ContinentalPolygons", "shapes_continents.gpmlz"))
    # Crust that existed before the plate model starts keeps its protolith age
    # (cratons carry 2.5-3.9 Ga); the rest only appears within the model.
    plate_ids = sorted(set(static_ids.tolist()) | set(crust_ids.tolist()) | {0})
    plate_index = {pid: i for i, pid in enumerate(plate_ids)}

    ice_plates = point_plates(np.array([(s[1], s[2]) for s in ICE_SHEETS]), static_polys, static_ids)

    meta = {
        "model": "Müller et al. 2025 (Cao et al. 2024), 1800-0 Ma",
        "model_start": MODEL_START,
        "plates": plate_ids,
        "ice_sheets": [
            {"name": s[0], "lon": s[1], "lat": s[2], "a_lgm": s[3], "b_lgm": s[4], "a_now": s[5], "b_now": s[6],
             "onset": s[7], "plate": plate_index[int(p)]}
            for s, p in zip(ICE_SHEETS, ice_plates)
        ],
        "relief": {"width": 10800, "height": 5400, "scale": 0.5},
    }
    with open(os.path.join(OUT, "meta.json"), "w") as f:
        json.dump(meta, f, indent=1, ensure_ascii=False)

    if "rotations" in steps:
        log("sampling rotations")
        write_rotations(plate_ids, rotation_model())

    if "crust" in steps:
        log("crust mesh")
        builder = MeshBuilder(3)
        # Continental polygons are their own plate partition.
        pieces = []
        tree_order = shapely.STRtree(crust_polys)
        for lon, lat, sbox in supercell_boxes(30):
            for j in tree_order.query(sbox, predicate="intersects"):
                piece = shapely.intersection(crust_polys[j], sbox)
                for clon in np.arange(lon, lon + 30, 3):
                    for clat in np.arange(lat, lat + 30, 3):
                        cbox = box(clon, clat, clon + 3, clat + 3)
                        if not piece.intersects(cbox):
                            continue
                        for part in polygon_parts(shapely.intersection(piece, cbox)):
                            if part.area > 1e-10:
                                pieces.append(((float(clon), float(clat)), part, plate_index[int(crust_ids[j])],
                                               float(crust_begins[j]), 0.0))
        builder.build(pieces)
        builder.write(os.path.join(OUT, "crust.mesh"))

    if "land" in steps:
        for res, cell in [("i", 3), ("h", 3)]:
            log(f"land mesh ({res})")
            land = load_gshhg(res, 1) + load_gshhg(res, 6)
            builder = MeshBuilder(cell)
            builder.build(partition(land, static_polys, static_ids, static_begins, plate_index, cell))
            builder.write(os.path.join(OUT, f"land_{res}.mesh"))
            write_lines(os.path.join(OUT, f"coast_{res}.lines"), land, static_polys, static_ids, static_begins, plate_index)

    if "lakes" in steps:
        log("lake mesh")
        lakes = [p for p in load_gshhg("h", 2) if p.area > 0.002]
        builder = MeshBuilder(3)
        builder.build(partition(lakes, static_polys, static_ids, static_begins, plate_index, 3))
        builder.write(os.path.join(OUT, "lakes.mesh"))

    if "relief" in steps:
        log("relief")
        write_relief()
    if "lr04" in steps:
        write_lr04()
    if "boundaries" in steps:
        log("plate boundaries")
        write_boundaries()
    log("done")


if __name__ == "__main__":
    main()
