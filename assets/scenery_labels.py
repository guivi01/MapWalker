"""Rebuild scenery.bin with the Xenova/clip-vit-base-patch32 tokenizer and quantized text encoder."""
from pathlib import Path
import hashlib
import sys
import numpy as np
import onnxruntime as ort
from tokenizers import Tokenizer

# Same order as the facade and canopy lists in vision.cpp. Include alternatives
# for photos where cars, sky or open space dominate the frame.
labels = [
    "brick terrace houses with white sash windows",
    "ornate stone apartment buildings with wrought iron balconies and mansard roofs",
    "wooden houses with projecting bay windows and siding",
    "stucco apartment blocks with rows of projecting balconies",
    "modern glass office towers with curtain wall facades",
    "stone townhouses with tall narrow sash windows",
    "detached suburban houses with pitched gable roofs",
    "plain industrial warehouses and garages",
    "a road with traffic, cars and street signs",
    "a park with grass and trees",
    "palm trees with long trunks and spreading palm fronds",
    "evergreen pine and fir trees with conical crowns",
    "broadleaf street trees with round leafy crowns",
    "tall narrow columnar cypress trees",
    "bare deciduous trees with leafless branches",
    "grass, low bushes and hedges",
    "buildings, cars and sky without trees",
]

def checked(root, name, digest):
    path = root / name
    assert hashlib.sha256(path.read_bytes()).hexdigest() == digest
    return str(path)

def main(root):
    tokenizer = Tokenizer.from_file(checked(root, "tokenizer.json",
        "f7f3b7af117d467b58374797691a6438d3e6b9e9cef800dfd5dced7f697a90cd"))
    if hasattr(tokenizer, "compile"):
        tokenizer = tokenizer.compile()
    session = ort.InferenceSession(checked(root, "text.onnx",
        "73baab855d406190da9faa498cfedf65f15cf309f4cc7385b7b032e6d08e5c3a"))
    def unit(x):
        return x / np.linalg.norm(x)
    def vector(label):
        rows = []
        for prefix in ("a photo of ", "a street view showing ", "a street lined with "):
            ids = tokenizer.encode(prefix + label).ids
            rows.append(unit(session.run(None, {"input_ids": np.array([ids], dtype=np.int64)})[0][0]))
        return unit(np.mean(rows, axis=0))
    np.array([vector(x) for x in labels], dtype="<f4").tofile(Path(__file__).with_name("scenery.bin"))

if __name__ == "__main__":
    main(Path(sys.argv[1]))
