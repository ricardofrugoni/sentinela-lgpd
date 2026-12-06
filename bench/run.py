"""Benchmark reproduzível: Sentinela LGPD × Microsoft Presidio em dados pessoais brasileiros.

Uso (a partir da raiz do projeto, depois de compilar):
    uv run --project bench bench/run.py [--build build] [--size 3000] [--seed 42] [--runs 5]

Gera bench/resultados.md e bench/resultados.json.
"""

from __future__ import annotations

import argparse
import datetime
import json
import os
import platform
import resource
import statistics
import subprocess
import time
from importlib import metadata
from pathlib import Path

from metrics import Entity, Evaluation, char_to_byte_offsets, evaluate

HERE = Path(__file__).resolve().parent
TYPES = ["CPF", "CNPJ", "TELEFONE", "EMAIL", "CARTAO", "CEP", "PLACA", "NOME", "ENDERECO"]
LARGE_FILE_BYTES = 32 * 1024 * 1024
SPACY_MODEL = "pt_core_news_lg"


# ---------- execução e medição ----------


def run_measured(command: list[str], stdout_path: Path | None = None) -> tuple[str, float, int]:
    """Executa um processo e devolve (saída, segundos, pico de memória em KB)."""
    out = open(stdout_path, "wb") if stdout_path else subprocess.PIPE
    start = time.perf_counter()
    process = subprocess.Popen(command, stdout=out, stderr=subprocess.PIPE)
    captured = b"" if stdout_path else process.stdout.read()
    _, status, usage = os.wait4(process.pid, 0)
    elapsed = time.perf_counter() - start
    if stdout_path:
        out.close()
    if os.waitstatus_to_exitcode(status) not in (0, 1):
        raise RuntimeError(f"falhou: {' '.join(command)}\n{process.stderr.read().decode()}")
    return captured.decode("utf-8"), elapsed, usage.ru_maxrss


def median_seconds(measure, runs: int) -> float:
    measure()  # aquecimento
    return statistics.median(measure() for _ in range(runs))


# ---------- conjunto de avaliação ----------


def export_test_set(build: Path, work: Path, size: int, seed: int) -> tuple[list[str], list[list[Entity]], Path]:
    jsonl = work / "teste.jsonl"
    run_measured([str(build / "sentinela-train"), "--export-test", str(jsonl), "--test", str(size), "--seed", str(seed)])
    texts, gold = [], []
    for line in jsonl.read_text(encoding="utf-8").splitlines():
        record = json.loads(line)
        texts.append(record["text"])
        gold.append([(e["type"], e["begin"], e["end"]) for e in record["entities"]])
    plain = work / "teste.txt"
    plain.write_text("\n".join(texts) + "\n", encoding="utf-8")
    return texts, gold, plain


def line_starts(texts: list[str]) -> list[int]:
    starts, offset = [], 0
    for text in texts:
        starts.append(offset)
        offset += len(text.encode("utf-8")) + 1
    return starts


# ---------- Sentinela ----------


def sentinela_command(build: Path, command: str, path: Path, model: Path | None, *flags: str) -> list[str]:
    args = [str(build / "sentinela"), command, *flags]
    if model:
        args += ["--model", str(model)]
    return args + [str(path)]


def sentinela_predictions(build: Path, plain: Path, texts: list[str], model: Path | None, mapping: dict):
    output, _, _ = run_measured(sentinela_command(build, "scan", plain, model, "--json"))
    starts = line_starts(texts)
    predicted: list[list[Entity]] = [[] for _ in texts]
    for finding in json.loads(output)["findings"]:
        index = finding["line"] - 1
        start = starts[index]
        predicted[index].append((mapping[finding["type"]], finding["begin"] - start, finding["end"] - start))
    return predicted


def sentinela_performance(build: Path, plain: Path, large: Path, model: Path | None, runs: int) -> dict:
    def seconds(command: str, path: Path) -> float:
        return run_measured(sentinela_command(build, command, path, model), stdout_path=Path(os.devnull))[1]

    _, _, peak_kb = run_measured(sentinela_command(build, "scan", plain, model), stdout_path=Path(os.devnull))
    _, _, large_peak_kb = run_measured(sentinela_command(build, "redact", large, model), stdout_path=Path(os.devnull))
    return {
        "mb_s_conjunto": plain.stat().st_size / 1e6 / median_seconds(lambda: seconds("scan", plain), runs),
        "mb_s_arquivo_grande": large.stat().st_size / 1e6 / median_seconds(lambda: seconds("redact", large), runs),
        "memoria_mb": peak_kb / 1024,
        "memoria_arquivo_grande_mb": large_peak_kb / 1024,
    }


# ---------- Presidio ----------


def presidio_engine():
    from presidio_analyzer import AnalyzerEngine, RecognizerRegistry
    from presidio_analyzer.nlp_engine import NlpEngineProvider
    from presidio_analyzer.predefined_recognizers import (
        CreditCardRecognizer,
        EmailRecognizer,
        PhoneRecognizer,
        SpacyRecognizer,
    )

    nlp = NlpEngineProvider(
        nlp_configuration={"nlp_engine_name": "spacy", "models": [{"lang_code": "pt", "model_name": SPACY_MODEL}]}
    ).create_engine()
    registry = RecognizerRegistry(supported_languages=["pt"])
    recognizers = [
        SpacyRecognizer(supported_language="pt", supported_entities=["PERSON", "LOCATION"]),
        EmailRecognizer(supported_language="pt"),
        CreditCardRecognizer(supported_language="pt", context=["cartão", "cartao", "crédito", "débito"]),
        PhoneRecognizer(supported_language="pt", supported_regions=["BR"],
                        context=["telefone", "celular", "whatsapp", "fone", "ligar"]),
    ]
    for recognizer in recognizers:
        registry.add_recognizer(recognizer)
    engine = AnalyzerEngine(registry=registry, nlp_engine=nlp, supported_languages=["pt"])
    return engine, [type(r).__name__ for r in recognizers]


def presidio_predictions(engine, texts: list[str], mapping: dict) -> list[list[Entity]]:
    predicted = []
    for text in texts:
        offsets = char_to_byte_offsets(text)
        entities = []
        for result in engine.analyze(text=text, language="pt", entities=list(mapping)):
            entities.append((mapping[result.entity_type], offsets[result.start], offsets[result.end]))
        predicted.append(entities)
    return predicted


def presidio_performance(engine, texts: list[str], plain: Path, runs: int) -> dict:
    def seconds() -> float:
        start = time.perf_counter()
        for text in texts:
            engine.analyze(text=text, language="pt")
        return time.perf_counter() - start

    return {
        "mb_s_conjunto": plain.stat().st_size / 1e6 / median_seconds(seconds, runs),
        "memoria_mb": resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 1024,
    }


# ---------- relatório ----------


def scores_table(evaluation: Evaluation, supported: set[str]) -> dict:
    table = {}
    for t in TYPES:
        if t not in supported:
            table[t] = None
        else:
            table[t] = {"exato": evaluation.exact[t].as_dict(), "sobreposicao": evaluation.overlap[t].as_dict()}
    return table


def cpu_name() -> str:
    for line in Path("/proc/cpuinfo").read_text().splitlines():
        if line.startswith("model name"):
            return line.split(":", 1)[1].strip()
    return platform.processor() or "desconhecida"


def f1_cell(cell: dict | None, kind: str) -> str:
    return "não suportado" if cell is None else f"{cell[kind]['f1']:.2f}".replace(".", ",")


def prf_cell(cell: dict | None) -> str:
    if cell is None:
        return "—"
    e = cell["exato"]
    return f"{e['precisao']:.2f} / {e['revocacao']:.2f}".replace(".", ",")


def number(value: float, digits: int = 1) -> str:
    return f"{value:.{digits}f}".replace(".", ",")


def render_markdown(report: dict) -> str:
    tools = report["ferramentas"]
    names = list(tools)
    header = "| Tipo | " + " | ".join(names) + " |\n|---|" + "---|" * len(names) + "\n"
    lines = ["# Resultados do benchmark", "",
             f"Gerado por `bench/run.py` em {report['data']}. Metodologia em [`bench/README.md`](README.md).", "",
             "## F1 por tipo (casamento exato de tipo e limites)", "", header.rstrip()]
    for t in TYPES:
        lines.append(f"| {t} | " + " | ".join(f1_cell(tools[n]["tipos"][t], "exato") for n in names) + " |")
    lines += ["", "## F1 por tipo (sobreposição: basta o trecho se sobrepor com o mesmo tipo)", "", header.rstrip()]
    for t in TYPES:
        lines.append(f"| {t} | " + " | ".join(f1_cell(tools[n]["tipos"][t], "sobreposicao") for n in names) + " |")
    lines += ["", "## Precisão / revocação (casamento exato)", "", header.rstrip()]
    for t in TYPES:
        lines.append(f"| {t} | " + " | ".join(prf_cell(tools[n]["tipos"][t]) for n in names) + " |")
    lines += ["", "## Desempenho", "",
              "| Ferramenta | MB/s no conjunto | MB/s em arquivo de 32 MB (`redact`) | Memória (pico) |", "|---|---|---|---|"]
    for n in names:
        perf = tools[n]["desempenho"]
        large = f"{number(perf['mb_s_arquivo_grande'])}" if "mb_s_arquivo_grande" in perf else "—"
        lines.append(f"| {n} | {number(perf['mb_s_conjunto'], 2)} | {large} | {number(perf['memoria_mb'], 0)} MB |")
    env = report["ambiente"]
    lines += ["", "## Ambiente", "",
              f"- Conjunto: {report['conjunto']['frases']} frases ({number(report['conjunto']['bytes'] / 1024, 0)} KB), "
              f"semente {report['conjunto']['semente']}",
              f"- CPU: {env['cpu']}",
              f"- Sentinela {env['sentinela']}; Presidio {env['presidio']}; spaCy {env['spacy']} com `{SPACY_MODEL}` {env['modelo_spacy']}",
              f"- Reconhecedores do Presidio: {', '.join(env['reconhecedores_presidio'])}",
              f"- Python {env['python']}; mediana de {report['execucoes']} execuções após aquecimento", ""]
    return "\n".join(lines)


# ---------- orquestração ----------


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build", type=Path, default=HERE.parent / "build")
    parser.add_argument("--size", type=int, default=3000)
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--runs", type=int, default=5)
    return parser.parse_args()


def make_large_file(plain: Path, work: Path) -> Path:
    large = work / "grande.txt"
    chunk = plain.read_bytes()
    with open(large, "wb") as out:
        for _ in range(LARGE_FILE_BYTES // len(chunk) + 1):
            out.write(chunk)
    return large


def main() -> None:
    args = parse_args()
    build = args.build.resolve()
    model = build / "models" / "sentinela-ner.bin"
    work = HERE / "dados"
    work.mkdir(exist_ok=True)
    mapping = json.loads((HERE / "mapping.json").read_text(encoding="utf-8"))

    texts, gold, plain = export_test_set(build, work, args.size, args.seed)
    large = make_large_file(plain, work)
    tools = {}

    print("Sentinela...", flush=True)
    for name, model_path, supported in [
        ("Sentinela (padrões)", None, set(TYPES) - {"NOME", "ENDERECO"}),
        ("Sentinela (+ modelo)", model, set(TYPES)),
    ]:
        predicted = sentinela_predictions(build, plain, texts, model_path, mapping["sentinela"])
        tools[name] = {
            "tipos": scores_table(evaluate(gold, predicted, supported), supported),
            "desempenho": sentinela_performance(build, plain, large, model_path, args.runs),
        }

    print("Presidio...", flush=True)
    engine, recognizers = presidio_engine()
    presidio_types = set(mapping["presidio"].values())
    predicted = presidio_predictions(engine, texts, mapping["presidio"])
    tools["Presidio"] = {
        "tipos": scores_table(evaluate(gold, predicted, presidio_types), presidio_types),
        "desempenho": presidio_performance(engine, texts, plain, args.runs),
    }

    version, _, _ = run_measured([str(build / "sentinela"), "--version"])
    report = {
        "data": datetime.date.today().isoformat(),
        "execucoes": args.runs,
        "conjunto": {"frases": len(texts), "bytes": plain.stat().st_size, "semente": args.seed},
        "ambiente": {
            "cpu": cpu_name(),
            "python": platform.python_version(),
            "sentinela": version.split()[-1],
            "presidio": metadata.version("presidio-analyzer"),
            "spacy": metadata.version("spacy"),
            "modelo_spacy": metadata.version(SPACY_MODEL.replace("_", "-")),
            "reconhecedores_presidio": recognizers,
        },
        "ferramentas": tools,
    }
    (HERE / "resultados.json").write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    (HERE / "resultados.md").write_text(render_markdown(report), encoding="utf-8")
    print((HERE / "resultados.md").read_text(encoding="utf-8"))


if __name__ == "__main__":
    main()
