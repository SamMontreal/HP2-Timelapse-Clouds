"""Reassemble optional raw PCM banks and verify the original byte hashes."""
from pathlib import Path
from hashlib import sha256

root = Path(__file__).resolve().parent
for name, parts, expected in (
    ("rain_taps", 3, "26d90c8a99cbebb0f2ba96db9a472297f2ef02090198cdaf491800fbc708ffba"),
    ("rain_runoff", 6, "b6b3ce9e63a58cb089092b2ea6403c89b28859f4da84f2a738601dcde92e9fb9"),
):
    data = b"".join((root / "banks" / f"{name}.pcm.{i:02}").read_bytes()
                    for i in range(1, parts + 1))
    if sha256(data).hexdigest() != expected:
        raise SystemExit(f"Checksum failure for {name}")
    output = root / f"{name}.pcm"
    if output.exists() and output.read_bytes() != data:
        raise SystemExit(f"Refusing to overwrite different file: {output.name}")
    output.write_bytes(data)
    print(expected, output.name)
