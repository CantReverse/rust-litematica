"""Check a local P60 pack against its export record and the shipped catalog."""
import argparse
import hashlib
import json
import math
import mmap
from pathlib import Path
import struct


def require(condition, message):
    if not condition:
        raise ValueError(message)


def verify(folder, geometry=None, dll=None):
    pack = folder / "model-assets.bin"
    if not pack.exists():
        raise ValueError("Run export-textured-models.py before verifying the pack.")
    reference = json.loads((folder / "texture-evidence.json").read_bytes())
    local = folder / "texture-evidence.local.json"
    record = json.loads(local.read_bytes()) if local.exists() else reference
    data = memoryview(pack.read_bytes())
    require(len(data) == record["pack_bytes"], "Pack length differs from the export record.")
    require(hashlib.sha256(data).hexdigest() == record["pack_sha256"],
            "Pack checksum mismatch. Regenerate the local pack and its record together.")
    offset = 0

    def take(fmt):
        nonlocal offset
        result = struct.unpack_from(fmt, data, offset)
        offset += struct.calcsize(fmt)
        return result

    magic, models, materials, textures = take("<8s3I")
    require(magic == b"RLMAT050" and models == 144 and 0 < materials <= 1024 and textures <= 2048,
            "Incompatible P60 header.")
    require((models, materials, textures) == tuple(len(record[k]) for k in ("models", "materials", "textures")),
            "Catalog totals differ from the export record.")
    # The renderer indexes meshes by catalog order. Parts and texture data may
    # change between installations, but the identity at each index must match.
    triangles = 0
    maximum_error = 0
    for i, model in enumerate(record["models"]):
        name = model["source_prefab"]
        require(all(model[k] == reference["models"][i][k] for k in ("canonical", "grade", "source_prefab")),
                f"Unexpected model in P60 slot {i}: {name}")
        vc, ic, gc = take("<3I")
        require((vc, ic, gc) == (model["vertices"], model["triangles"] * 3, len(model["groups"])),
                f"Mesh counts disagree for {name}")
        require(0 < vc <= 1000000 and 0 < ic <= 3000000 and 0 < gc <= 1024, f"Invalid mesh size for {name}")
        require(all(map(math.isfinite, take("<6f"))), f"Invalid bounds for {name}")
        size, = take("<I")
        require(bytes(data[offset:offset+size]).rstrip(b"\0") == name.encode() and size % 4 == 0,
                f"Incorrect mesh path for {name}")
        offset += size
        vertices = [take("<18f") for _ in range(vc)]
        indices = take(f"<{ic}I")
        require(all(math.isfinite(x) for v in vertices for x in v) and max(indices) < vc,
                f"Invalid vertices or indices for {name}")
        for group in model["groups"]:
            first, count, material = take("<3I")
            require([first, count, material] == group and first + count <= ic and material < materials,
                    f"Invalid material group for {name}")
        triangles += ic // 3
        # Optional developer comparison against a separately supplied geometry
        # export. A fresh clone has no dependency on historical research data.
        if geometry is not None:
            baseline = geometry[i]
            require(ic == len(baseline["triangles"]) * 3, f"Reference triangle count differs for {name}")
            for n, tri in enumerate(baseline["triangles"]):
                for k, index in enumerate(tri):
                    actual = vertices[indices[3*n + k]][:3]
                    expected = baseline["vertices"][index]
                    maximum_error = max(maximum_error, *(abs(a-b) for a, b in zip(actual, expected)))
    for material in record["materials"]:
        row = take("<4I16f")
        require(list(row[:4]) == material["textures"] and all(t < textures or t == 0xffffffff for t in row[:4]),
                "Invalid material texture index.")
        require(all(map(math.isfinite, row[4:])), "Non-finite material parameter.")
    for t in record["textures"]:
        header = take("<5I")
        require(header == tuple(t[k] for k in ("width", "height", "mips", "dxgi_format", "bytes")),
                f"Texture header mismatch for {t['name']}")
        size = header[-1]
        require(hashlib.sha256(data[offset:offset+size]).hexdigest() == t["sha256"],
                f"Texture payload mismatch for {t['name']}")
        offset += size + (-size) % 4
    require(offset == len(data), "Unexpected data after the texture payloads.")
    if geometry is not None:
        require(maximum_error < 1e-5, f"Reference geometry differs by {maximum_error} m.")
        print(f"Maximum reference position error: {maximum_error} m")
    if dll:
        # Check the linked resource without loading or executing the DLL.
        with dll.open("rb") as stream, mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as image:
            start = image.find(data[:64])
            require(start >= 0 and
                    hashlib.sha256(memoryview(image)[start:start+len(data)]).hexdigest() == record["pack_sha256"],
                    "DLL does not contain the current asset pack. Rebuild with --clean-first.")
        print(f"Verified embedded asset pack in {dll.name}.")
    print(f"Verified {models} models, {materials} materials, {textures} textures, {triangles} triangles.")
    print(f"Pack SHA-256: {record['pack_sha256']}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference-geometry", type=Path, help="Optional render-models.json from the same Rust build")
    parser.add_argument("--dll", type=Path, help="Also verify the complete pack inside a built DLL")
    args = parser.parse_args()
    try:
        geometry = json.loads(args.reference_geometry.read_bytes()) if args.reference_geometry else None
        verify(Path(__file__).resolve().parent, geometry, args.dll)
    except (OSError, ValueError, IndexError, KeyError, struct.error) as error:
        raise SystemExit(f"Asset verification failed: {error}") from error
