"""Export the original AlphaMeow policy tensors for the browser runtime."""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
import json

import numpy as np
import torch

EXPECTED_CHECKPOINT = "11a4de72d1f319ac43bd0678c0c01d3ded919ae758c2cea7966e3bf0d28b7c18"
ROOT = Path(__file__).resolve().parents[1]


def export(checkpoint: Path) -> None:
    digest = sha256(checkpoint.read_bytes()).hexdigest()
    if digest != EXPECTED_CHECKPOINT:
        raise ValueError("Checkpoint does not match the released AlphaMeow policy.")
    contents = torch.load(checkpoint, map_location="cpu", weights_only=True)
    assert contents["architecture"] == {"width": 32, "residual_blocks": 5}
    weights = contents["model_state"]
    layers = ["features.0"]
    for block in range(2, 7):
        layers.extend(f"features.{block}.layers.{layer}" for layer in (0, 2))
    layers.append("policy_head")
    names = [f"{layer}.{key}" for layer in layers for key in ("weight", "bias")]
    assert set(names) == set(weights)
    flat = np.concatenate([weights[key].numpy().reshape(-1) for key in names]).astype("<f4")
    assert len(flat) == 93121 and np.isfinite(flat).all()
    asset = ROOT / "docs/assets/policy.f32"
    asset.write_bytes(flat.tobytes())
    metadata = {
        "name": "AlphaMeow", "board_size": 15, "width": 32, "residual_blocks": 5,
        "parameters": len(flat), "weights_sha256": sha256(asset.read_bytes()).hexdigest(),
        "source_checkpoint_sha256": digest, "tensor_order": names,
        "search": {"depth": 11, "width": 9, "prior_weight": 18, "nodes": 130000, "threat_nodes": 140},
    }
    (ROOT / "model/manifest.json").write_text(json.dumps(metadata, indent=2) + "\n", encoding="utf-8")
    print(f"{len(flat)} little-endian float32 weights, SHA-256 {metadata['weights_sha256']}")


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("checkpoint", type=Path)
    export(cli.parse_args().checkpoint)
