"""Tema visual comum às imagens do README: paleta clara e escura e a fonte Atkinson Hyperlegible.

Laranja marca o dado pessoal real; azul marca a etiqueta que o substitui. A fonte foi desenhada para
legibilidade e é distribuída sob a SIL Open Font License (docs/media/fontes).
"""

from __future__ import annotations

import base64
import io
import tempfile
from dataclasses import dataclass
from functools import cache
from pathlib import Path

from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer

FONTES = Path(__file__).resolve().parent / "fontes"
SANS = FONTES / "AtkinsonHyperlegibleNext.woff2"
MONO = FONTES / "AtkinsonHyperlegibleMono.woff2"
PILHA_SANS = "'Atkinson Hyperlegible Next', 'Segoe UI', Helvetica, Arial, sans-serif"
PILHA_MONO = "'Atkinson Hyperlegible Mono', ui-monospace, 'SF Mono', Menlo, Consolas, monospace"


@dataclass(frozen=True)
class Tema:
    nome: str
    fundo: str
    superficie: str
    tinta: str
    apagado: str
    linha: str
    dado_borda: str
    dado_fundo: str
    dado_texto: str
    etiqueta_borda: str
    etiqueta_fundo: str
    etiqueta_texto: str
    cofre: str
    cofre_aresta: str
    cofre_interior: str
    seguro: str
    sombra: str
    # Séries dos gráficos: o Sentinela em azul de marca, a referência em neutro.
    serie_principal: str
    serie_referencia: str


CLARO = Tema(
    nome="claro", fundo="#fbf9f5", superficie="#ffffff", tinta="#1b1a17", apagado="#69655d", linha="#e6e1d8",
    dado_borda="#e8590c", dado_fundo="#ffe9db", dado_texto="#8a2f00",
    etiqueta_borda="#2f6feb", etiqueta_fundo="#e3edff", etiqueta_texto="#123e9c",
    cofre="#1d2633", cofre_aresta="#334155", cofre_interior="#f6f3ec", seguro="#1a7f4b", sombra="#1b1a17",
    serie_principal="#2f6feb", serie_referencia="#a8a296",
)

ESCURO = Tema(
    nome="escuro", fundo="#0f1217", superficie="#181c23", tinta="#ece9e3", apagado="#a19c93", linha="#2a3039",
    dado_borda="#ff8a4c", dado_fundo="#3a1e10", dado_texto="#ffc7a8",
    etiqueta_borda="#6197ff", etiqueta_fundo="#13254a", etiqueta_texto="#bcd2ff",
    cofre="#2b3445", cofre_aresta="#46536a", cofre_interior="#10141a", seguro="#3dd68c", sombra="#000000",
    serie_principal="#6197ff", serie_referencia="#6b665e",
)

TEMAS = (CLARO, ESCURO)


@cache
def fonte_estatica(arquivo: Path, peso: int) -> Path:
    """Instância estática (TTF) da fonte variável, para Pillow e matplotlib."""
    fonte = instancer.instantiateVariableFont(TTFont(arquivo), {"wght": peso})
    fonte.flavor = None
    # Cada peso com nome próprio: com nomes iguais, o matplotlib mistura glifos de pesos diferentes.
    familia = fonte["name"].getDebugName(16) or fonte["name"].getDebugName(1)
    estilo = {400: "Regular", 700: "Bold"}.get(peso, f"W{peso}")
    for registro, valor in ((1, familia), (2, estilo), (4, f"{familia} {estilo}"),
                            (6, f"{familia.replace(' ', '')}-{estilo}")):
        fonte["name"].setName(valor, registro, 3, 1, 0x409)
    fonte["name"].removeNames(nameID=16)
    fonte["name"].removeNames(nameID=17)
    destino = Path(tempfile.gettempdir()) / f"sentinela-{arquivo.stem}-{peso}.ttf"
    fonte.save(destino)
    return destino


def font_face(familia: str, arquivo: Path, texto: str) -> str:
    """@font-face com a fonte variável reduzida aos caracteres usados, embutida em base64.

    Um SVG exibido por <img> não carrega arquivos externos: a fonte precisa ir dentro dele.
    """
    opcoes = subset.Options()
    opcoes.flavor = "woff2"
    opcoes.layout_features = ["kern", "liga", "calt"]
    fonte = TTFont(arquivo)
    reducao = subset.Subsetter(opcoes)
    reducao.populate(text=texto + " ")
    reducao.subset(fonte)
    saida = io.BytesIO()
    fonte.flavor = "woff2"
    fonte.save(saida)
    dados = base64.b64encode(saida.getvalue()).decode()
    return (f"@font-face{{font-family:'{familia}';font-weight:200 800;"
            f"src:url(data:font/woff2;base64,{dados}) format('woff2')}}")


def fontes_css(texto_sans: str, texto_mono: str = "") -> str:
    regras = [font_face("Atkinson Hyperlegible Next", SANS, texto_sans)]
    if texto_mono:
        regras.append(font_face("Atkinson Hyperlegible Mono", MONO, texto_mono))
    return "\n".join(regras)


def escapar(texto: str) -> str:
    return texto.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


class Medidor:
    """Largura de texto com as métricas reais da fonte, para posicionar etiquetas e destaques no SVG."""

    def __init__(self, arquivo: Path, peso: int = 400) -> None:
        fonte = TTFont(fonte_estatica(arquivo, peso))
        self._unidades = fonte["head"].unitsPerEm
        self._avanco = fonte["hmtx"].metrics
        self._mapa = fonte.getBestCmap()

    def largura(self, texto: str, tamanho: float) -> float:
        total = 0
        for c in texto:
            glifo = self._mapa.get(ord(c), self._mapa.get(ord("?")))
            total += self._avanco[glifo][0]
        return total * tamanho / self._unidades
