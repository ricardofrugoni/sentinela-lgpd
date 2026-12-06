"""Métricas de detecção com o mesmo critério do ner::evaluate: só conta a entidade com tipo e limites exatos."""

from __future__ import annotations

from collections import defaultdict
from dataclasses import dataclass, field

Entity = tuple[str, int, int]  # (tipo, início, fim) em bytes


@dataclass
class Scores:
    true_positives: int = 0
    false_positives: int = 0
    false_negatives: int = 0

    @property
    def precision(self) -> float:
        found = self.true_positives + self.false_positives
        return self.true_positives / found if found else 0.0

    @property
    def recall(self) -> float:
        expected = self.true_positives + self.false_negatives
        return self.true_positives / expected if expected else 0.0

    @property
    def f1(self) -> float:
        p, r = self.precision, self.recall
        return 2 * p * r / (p + r) if p + r else 0.0

    def as_dict(self) -> dict:
        return {
            "precisao": round(self.precision, 3),
            "revocacao": round(self.recall, 3),
            "f1": round(self.f1, 3),
            "acertos": self.true_positives,
            "falsos_positivos": self.false_positives,
            "perdidos": self.false_negatives,
        }


@dataclass
class Evaluation:
    exact: dict[str, Scores] = field(default_factory=lambda: defaultdict(Scores))
    overlap: dict[str, Scores] = field(default_factory=lambda: defaultdict(Scores))


def _overlaps(a: Entity, b: Entity) -> bool:
    return a[0] == b[0] and a[1] < b[2] and b[1] < a[2]


def _count_overlap(gold: list[Entity], predicted: list[Entity], scores: dict[str, Scores]) -> None:
    # Casamento guloso um a um: cada entidade do gabarito vale no máximo um acerto.
    unused = list(predicted)
    for g in gold:
        match = next((p for p in unused if _overlaps(g, p)), None)
        if match is None:
            scores[g[0]].false_negatives += 1
        else:
            unused.remove(match)
            scores[g[0]].true_positives += 1
    for p in unused:
        scores[p[0]].false_positives += 1


def evaluate(gold: list[list[Entity]], predicted: list[list[Entity]], types: set[str]) -> Evaluation:
    """Compara gabarito e predição, exemplo a exemplo, só nos tipos informados."""
    if len(gold) != len(predicted):
        raise ValueError("gabarito e predição com tamanhos diferentes")
    result = Evaluation()
    for gold_entities, predicted_entities in zip(gold, predicted):
        g = {e for e in gold_entities if e[0] in types}
        p = {e for e in predicted_entities if e[0] in types}
        for t, *_ in g & p:
            result.exact[t].true_positives += 1
        for t, *_ in p - g:
            result.exact[t].false_positives += 1
        for t, *_ in g - p:
            result.exact[t].false_negatives += 1
        _count_overlap(sorted(g), sorted(p), result.overlap)
    return result


def char_to_byte_offsets(text: str) -> list[int]:
    """offsets[i] é a posição em bytes UTF-8 do caractere i (com uma posição extra para o fim)."""
    offsets = [0]
    for ch in text:
        offsets.append(offsets[-1] + len(ch.encode("utf-8")))
    return offsets
