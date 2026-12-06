"""Compara variantes do treino em várias sementes e imprime a média de F1 de nome e endereço.

Uso: uv run tools/train/ablation.py [--build build] [--seeds 1,2,3,4] [-- flags extras do sentinela-train]
Exemplo: uv run tools/train/ablation.py -- --epochs 8
"""

from __future__ import annotations

import argparse
import re
import statistics
import subprocess
import tempfile
from pathlib import Path

SCORE = re.compile(r"^\s+(NOME\*?|ENDERECO\*?)\s+precisão ([\d.]+)\s+revocação ([\d.]+)\s+F1 ([\d.]+)", re.M)
FLOAT = re.compile(r"float32.*F1 NOME ([\d.]+), ENDERECO ([\d.]+)")


def train(build: Path, seed: int, extra: list[str]) -> dict[str, tuple[float, float, float]]:
    with tempfile.TemporaryDirectory() as tmp:
        command = [str(build / "sentinela-train"), "--out", f"{tmp}/m.bin", "--seed", str(seed), *extra]
        output = subprocess.run(command, check=True, capture_output=True, text=True).stdout
    scores = {m[0]: (float(m[1]), float(m[2]), float(m[3])) for m in SCORE.findall(output)}
    if full := FLOAT.search(output):
        scores["float32"] = (float(full[1]), float(full[2]))
    return scores


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build", type=Path, default=Path("build"))
    parser.add_argument("--seeds", default="1,2,3,4")
    parser.add_argument("extra", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    extra = [a for a in args.extra if a != "--"]

    runs = [train(args.build, int(seed), extra) for seed in args.seeds.split(",")]
    for entity in ("NOME", "ENDERECO", "NOME*", "ENDERECO*"):
        f1 = [run[entity][2] for run in runs]
        precision = statistics.mean(run[entity][0] for run in runs)
        recall = statistics.mean(run[entity][1] for run in runs)
        print(f"{entity:9} F1 médio {statistics.mean(f1):.3f} (±{statistics.pstdev(f1):.3f})  "
              f"P {precision:.3f}  R {recall:.3f}  por semente: {' '.join(f'{v:.3f}' for v in f1)}")
    if all("float32" in run for run in runs):
        names = statistics.mean(run["float32"][0] for run in runs)
        addresses = statistics.mean(run["float32"][1] for run in runs)
        print(f"float32   F1 médio NOME {names:.3f}, ENDERECO {addresses:.3f} (antes da quantização int8)")


if __name__ == "__main__":
    main()
