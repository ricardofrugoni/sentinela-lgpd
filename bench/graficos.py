# /// script
# requires-python = ">=3.11"
# dependencies = ["matplotlib>=3.8", "fonttools>=4.50", "brotli>=1.1"]
# ///
"""Gera os gráficos do benchmark a partir de bench/resultados.json, em versão clara e escura,
com o tema das imagens do README (docs/media/tema.py).

Uso: uv run bench/graficos.py [--saida docs/media]
"""

from __future__ import annotations

import argparse
import json
import sys
from dataclasses import dataclass
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib import font_manager

RAIZ = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(RAIZ / "docs" / "media"))
import tema as tema_readme

SENTINELA = "Sentinela (+ modelo)"
PRESIDIO = "Presidio"
ORDEM_TIPOS = ["CPF", "CNPJ", "CEP", "PLACA", "TELEFONE", "EMAIL", "CARTAO", "NOME", "ENDERECO"]
NOMES_TIPOS = {"TELEFONE": "Telefone", "EMAIL": "E-mail", "CARTAO": "Cartão", "PLACA": "Placa",
               "NOME": "Nome", "ENDERECO": "Endereço"}


@dataclass(frozen=True)
class Tema:
    nome: str
    fundo: str
    texto: str
    texto_secundario: str
    grade: str
    sentinela: str
    presidio: str


# O Sentinela em azul de marca e a referência em neutro: o laranja fica reservado ao dado pessoal real.
TEMAS = [Tema(t.nome, t.fundo, t.tinta, t.apagado, t.linha, t.serie_principal, t.serie_referencia)
         for t in tema_readme.TEMAS]
FAMILIA = "Atkinson Hyperlegible Next"


def numero(valor: float, casas: int) -> str:
    return f"{valor:.{casas}f}".replace(".", ",")


def preparar(tema: Tema, largura: float, altura: float):
    for peso in (400, 700):
        font_manager.fontManager.addfont(str(tema_readme.fonte_estatica(tema_readme.SANS, peso)))
    plt.rcParams.update({"font.family": FAMILIA, "font.size": 11, "svg.fonttype": "path"})
    figura = plt.figure(figsize=(largura, altura), facecolor=tema.fundo)
    return figura


def estilizar_eixo(eixo, tema: Tema) -> None:
    eixo.set_facecolor(tema.fundo)
    for lado in ("top", "right", "left"):
        eixo.spines[lado].set_visible(False)
    eixo.spines["bottom"].set_color(tema.grade)
    eixo.tick_params(colors=tema.texto_secundario, length=0)
    eixo.grid(axis="x", color=tema.grade, linewidth=0.8)
    eixo.set_axisbelow(True)


def legenda(figura, tema: Tema, y: float) -> None:
    for i, (rotulo, cor) in enumerate([("Sentinela", tema.sentinela), ("Presidio 2.2 + spaCy pt_core_news_lg", tema.presidio)]):
        x = 0.04 + i * 0.2
        figura.patches.append(plt.Rectangle((x, y - 0.008), 0.014, 0.022, transform=figura.transFigure,
                                            facecolor=cor, edgecolor="none"))
        figura.text(x + 0.02, y, rotulo, color=tema.texto, fontsize=11, va="center")


def salvar(figura, tema: Tema, saida: Path) -> None:
    # Sem data nem metadados: o SVG só muda quando os dados mudam.
    figura.savefig(saida, facecolor=tema.fundo, metadata={"Date": None, "Creator": None, "Format": None, "Type": None})
    plt.close(figura)


def grafico_f1(dados: dict, tema: Tema, saida: Path) -> None:
    figura = preparar(tema, 9, 6.2)
    figura.text(0.04, 0.955, "F1 por tipo de dado (casamento exato de tipo e limites)", fontsize=15,
                fontweight="bold", color=tema.texto)
    figura.text(0.04, 0.915, f"{dados['conjunto']['frases']} frases sintéticas de atendimento · maior é melhor",
                fontsize=11, color=tema.texto_secundario)
    legenda(figura, tema, 0.865)
    eixo = figura.add_axes([0.14, 0.08, 0.82, 0.74])
    estilizar_eixo(eixo, tema)

    altura_barra, intervalo = 0.36, 0.04  # intervalo = espaço da cor de fundo entre as barras do par
    for linha, tipo in enumerate(ORDEM_TIPOS):
        y = len(ORDEM_TIPOS) - 1 - linha
        for k, (ferramenta, cor) in enumerate([(SENTINELA, tema.sentinela), (PRESIDIO, tema.presidio)]):
            medida = dados["ferramentas"][ferramenta]["tipos"][tipo]
            centro = y + (altura_barra + intervalo) / 2 * (1 if k == 0 else -1)
            if medida is None:
                eixo.text(0.01, centro, "não suportado", va="center", fontsize=10, color=tema.texto_secundario,
                          style="italic")
                continue
            f1 = medida["exato"]["f1"]
            eixo.barh(centro, f1, height=altura_barra, color=cor, linewidth=0)
            eixo.text(f1 + 0.012, centro, numero(f1, 2), va="center", fontsize=10, color=tema.texto)

    eixo.set_yticks(range(len(ORDEM_TIPOS)))
    eixo.set_yticklabels([NOMES_TIPOS.get(t, t) for t in reversed(ORDEM_TIPOS)], color=tema.texto, fontsize=11)
    eixo.set_xlim(0, 1.1)
    eixo.set_xticks([0, 0.25, 0.5, 0.75, 1.0])
    eixo.set_xticklabels(["0", "0,25", "0,5", "0,75", "1"])
    eixo.set_ylim(-0.6, len(ORDEM_TIPOS) - 0.4)
    salvar(figura, tema, saida)


def painel(eixo, tema: Tema, titulo: str, valores: list[tuple[str, float, str, str]], log: bool) -> None:
    estilizar_eixo(eixo, tema)
    eixo.set_title(titulo, loc="left", color=tema.texto, fontsize=12, fontweight="bold", pad=10)
    topo = max(v for _, v, _, _ in valores)
    for y, (_, valor, cor, rotulo) in enumerate(reversed(valores)):
        if log:
            # Em escala log o comprimento de uma barra depende da origem arbitrária: ponto, não barra.
            eixo.plot([valor], [y], marker="o", markersize=11, color=cor, markeredgecolor=tema.fundo,
                      markeredgewidth=2)
            eixo.text(valor * 1.6, y, rotulo, va="center", fontsize=11, color=tema.texto)
        else:
            eixo.barh(y, valor, height=0.5, color=cor, linewidth=0)
            eixo.text(valor + topo * 0.02, y, rotulo, va="center", fontsize=11, color=tema.texto)
    eixo.set_yticks(range(len(valores)))
    eixo.set_yticklabels([nome for nome, *_ in reversed(valores)], color=tema.texto, fontsize=11)
    if log:
        eixo.set_xscale("log")
        eixo.set_xlim(0.005, 300)
        eixo.set_xticks([0.01, 0.1, 1, 10, 100])
        eixo.set_xticklabels(["0,01", "0,1", "1", "10", "100"])
    else:
        eixo.set_xlim(0, topo * 1.3)
    eixo.set_ylim(-0.6, len(valores) - 0.4)


def grafico_desempenho(dados: dict, tema: Tema, saida: Path) -> None:
    sentinela = dados["ferramentas"][SENTINELA]["desempenho"]
    presidio = dados["ferramentas"][PRESIDIO]["desempenho"]
    figura = preparar(tema, 9, 3.6)
    figura.text(0.04, 0.92, "Desempenho no mesmo conjunto, um núcleo", fontsize=15, fontweight="bold",
                color=tema.texto)
    razao = sentinela["mb_s_conjunto"] / presidio["mb_s_conjunto"]
    figura.text(0.04, 0.84, f"Sentinela com o modelo de nomes, ~{razao:.0f}× mais rápido · {dados['ambiente']['cpu']}",
                fontsize=11, color=tema.texto_secundario)

    vazao = [("Sentinela", sentinela["mb_s_conjunto"], tema.sentinela, f"{numero(sentinela['mb_s_conjunto'], 1)} MB/s"),
             ("Presidio", presidio["mb_s_conjunto"], tema.presidio, f"{numero(presidio['mb_s_conjunto'], 3)} MB/s")]
    memoria = [("Sentinela", sentinela["memoria_mb"], tema.sentinela, f"{numero(sentinela['memoria_mb'], 0)} MB"),
               ("Presidio", presidio["memoria_mb"], tema.presidio, f"{numero(presidio['memoria_mb'], 0)} MB")]
    painel(figura.add_axes([0.12, 0.14, 0.36, 0.52]), tema, "Vazão em MB/s, escala log (maior é melhor)", vazao, True)
    painel(figura.add_axes([0.62, 0.14, 0.34, 0.52]), tema, "Memória de pico (menor é melhor)", memoria, False)
    salvar(figura, tema, saida)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--resultados", type=Path, default=RAIZ / "bench" / "resultados.json")
    parser.add_argument("--saida", type=Path, default=RAIZ / "docs" / "media")
    args = parser.parse_args()
    dados = json.loads(args.resultados.read_text(encoding="utf-8"))
    args.saida.mkdir(parents=True, exist_ok=True)
    for tema in TEMAS:
        grafico_f1(dados, tema, args.saida / f"f1-por-tipo-{tema.nome}.svg")
        grafico_desempenho(dados, tema, args.saida / f"desempenho-{tema.nome}.svg")
    print(f"gráficos gravados em {args.saida}")


if __name__ == "__main__":
    main()
