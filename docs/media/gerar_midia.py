# /// script
# requires-python = ">=3.11"
# dependencies = ["pillow>=10", "fonttools>=4.50", "brotli>=1.1"]
# ///
"""Gera as imagens do README a partir da saída real da CLI, com o tema de docs/media/tema.py.

Produz, em versão clara e escura quando faz sentido:
- cofre-*.svg: animação do cofre para quem não é da área técnica;
- terminal.svg: a CLI em uso (scan, redact e restore) sobre examples/demo_atendimento.txt;
- fluxo-*.svg: o caminho do texto até o LLM e de volta;
- social-preview.png (1280×640, para Settings → Social preview do GitHub).

Os dados dos exemplos são sintéticos. Os gráficos do benchmark ficam em bench/graficos.py.

Uso: uv run docs/media/gerar_midia.py [--build build]
"""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import tempfile
from dataclasses import dataclass
from pathlib import Path

import cofre
from animacao import Linha
from PIL import Image, ImageDraw, ImageFont
from tema import ESCURO, MONO, PILHA_MONO, PILHA_SANS, SANS, TEMAS, Medidor, Tema, escapar, fonte_estatica, fontes_css

RAIZ = Path(__file__).resolve().parents[2]
SAIDA = Path(__file__).resolve().parent
EXEMPLO = RAIZ / "examples" / "demo_atendimento.txt"
SENHA_DEMO = "senha-so-da-demo"
RESPOSTA_LLM = "Olá, [NOME_1]! O reembolso vai para o CPF [CPF_1]; aviso em email_1."
# Tokens canônicos e a variação que LLMs costumam escrever ("email_1"), só para o destaque visual.
TOKEN = re.compile(r"\[[A-Z]+_\d+\]|\b[a-z]+_\d+\b")
CLARO_SOBRE_COFRE = "#eef1f5"


# --- execução real da CLI -----------------------------------------------------------------------

@dataclass
class Execucao:
    original: str
    trechos: list[tuple[int, int]]  # posições (em caracteres) dos dados pessoais no original
    scan: str
    anonimizado: str
    restaurado: str
    valores: list[str]


def executar(build: Path) -> Execucao:
    sentinela, modelo = build / "sentinela", build / "models" / "sentinela-ner.bin"
    ambiente = {**os.environ, "SENTINELA_MAP_PASSWORD": SENHA_DEMO}
    rodar = lambda *args, entrada=None: subprocess.run(
        [str(sentinela), *args], input=entrada, capture_output=True, text=True, check=True, env=ambiente).stdout
    original = EXEMPLO.read_text(encoding="utf-8")
    with tempfile.TemporaryDirectory() as pasta:
        mapa = str(Path(pasta) / "mapa.snt")
        relatorio = json.loads(rodar("scan", "--json", "--model", str(modelo), str(EXEMPLO)))
        scan = rodar("scan", "--model", str(modelo), str(EXEMPLO))
        anonimizado = rodar("redact", "--model", str(modelo), "--map", mapa, str(EXEMPLO))
        restaurado = rodar("restore", "--map", mapa, entrada=RESPOSTA_LLM + "\n")
    # O relatório traz offsets em bytes; o desenho trabalha com caracteres.
    em_bytes = original.encode()
    trechos = [(len(em_bytes[:f["begin"]].decode()), len(em_bytes[:f["end"]].decode())) for f in relatorio["findings"]]
    return Execucao(original, trechos, scan, anonimizado, restaurado, [original[a:b] for a, b in trechos])


# --- texto com destaques ------------------------------------------------------------------------

Segmento = tuple[str, str | None]  # texto e realce: None, "comentario", "dado" ou "etiqueta"


def segmentos(linha: str, trechos: list[tuple[int, int]], realce: str) -> list[Segmento]:
    saida, pos = [], 0
    for a, b in sorted(trechos):
        if a < pos:
            continue
        saida += [(linha[pos:a], None), (linha[a:b], realce)]
        pos = b
    return [s for s in saida + [(linha[pos:], None)] if s[0]]


def linhas_com_dados(texto: str, trechos: list[tuple[int, int]]) -> list[list[Segmento]]:
    resultado, inicio = [], 0
    for linha in texto.rstrip("\n").split("\n"):
        fim = inicio + len(linha)
        locais = [(a - inicio, b - inicio) for a, b in trechos if a >= inicio and b <= fim]
        resultado.append(segmentos(linha, locais, "dado"))
        inicio = fim + 1
    return resultado


def com_etiquetas(linha: str) -> list[Segmento]:
    return segmentos(linha, [m.span() for m in TOKEN.finditer(linha)], "etiqueta")


def com_valores(linha: str, valores: list[str]) -> list[Segmento]:
    trechos = []
    for valor in valores:
        if (i := linha.find(valor)) >= 0:
            trechos.append((i, i + len(valor)))
    return segmentos(linha, trechos, "dado")


def quebrar(linha: list[Segmento], colunas: int) -> list[list[Segmento]]:
    """Quebra uma linha longa como um terminal, sem partir um trecho destacado."""
    linhas, atual, usado = [], [], 0
    for texto, realce in linha:
        while texto:
            cabe = colunas - usado
            if realce is not None and len(texto) > cabe and usado > 0:
                linhas.append(atual)
                atual, usado = [], 0
                continue
            atual.append((texto[:cabe], realce))
            usado += len(texto[:cabe])
            texto = texto[cabe:]
            if texto:
                linhas.append(atual)
                atual, usado = [], 0
    return linhas + [atual]


# --- terminal animado ---------------------------------------------------------------------------

class Terminal:
    """A CLI em uso, em SVG animado. Sempre escuro: é uma janela de terminal."""

    LARGURA, ALTURA, MARGEM, TOPO, LINHA, LETRA = 960, 540, 28, 66, 23, 14
    DIGITACAO = 0.032  # segundos por caractere

    def __init__(self) -> None:
        self.t = ESCURO
        self.largura_letra = Medidor(MONO).largura("M", self.LETRA)
        self.colunas = int((self.LARGURA - 2 * self.MARGEM) // self.largura_letra)
        self.agora = 0.6
        self.linha_atual = 0
        self.textos: list[str] = []
        # A linha do tempo é montada em duas passadas: primeiro os instantes, depois o SVG com a duração total.
        self.eventos: list[tuple[str, tuple]] = []

    def tela(self) -> None:
        self.eventos.append(("tela", (self.agora,)))
        self.linha_atual = 0

    def comentario(self, texto: str) -> None:
        self.mostrar([[(texto, "comentario")]], 0.2)

    def digitar(self, comando: str) -> None:
        duracao = len(comando) * self.DIGITACAO
        self.eventos.append(("comando", (self.agora, self.linha_atual, comando, duracao)))
        self.textos.append(comando)
        self.linha_atual += 1
        self.agora += duracao + 0.45

    def mostrar(self, linhas: list[list[Segmento]], pausa: float) -> None:
        for linha in linhas:
            for pedaco in quebrar(linha, self.colunas):
                self.eventos.append(("linha", (self.agora, self.linha_atual, pedaco)))
                self.textos.extend(texto for texto, _ in pedaco)
                self.linha_atual += 1
            self.agora += 0.06
        self.agora += pausa

    def pular(self) -> None:
        self.linha_atual += 1

    def _y(self, linha: int) -> float:
        return self.TOPO + 18 + linha * self.LINHA

    def _segmentos(self, x: float, y: float, pedaco: list[Segmento]) -> str:
        t, partes = self.t, []
        for texto, realce in pedaco:
            largura = len(texto) * self.largura_letra
            if realce in ("dado", "etiqueta"):
                borda, fundo, cor = ((t.dado_borda, t.dado_fundo, t.dado_texto) if realce == "dado" else
                                     (t.etiqueta_borda, t.etiqueta_fundo, t.etiqueta_texto))
                partes.append(f'<rect x="{x - 3:.1f}" y="{y - 14.5:.1f}" width="{largura + 6:.1f}" height="20" '
                              f'rx="5" fill="{fundo}" stroke="{borda}" stroke-width="1.2"/>')
            else:
                cor = t.apagado if realce == "comentario" else t.tinta
            partes.append(f'<text x="{x:.1f}" y="{y:.1f}" fill="{cor}" xml:space="preserve">{escapar(texto)}</text>')
            x += largura
        return "".join(partes)

    def _aparece(self, L: Linha, instante: float) -> str:
        return L.anima([(0.0, "opacity:0"), (instante, "opacity:0"), (instante + 0.04, "opacity:1")])

    def montar(self) -> str:
        duracao = self.agora + 0.8
        L = Linha(duracao)
        inicios = [args[0] for tipo, args in self.eventos if tipo == "tela"] + [duracao - 0.4]
        grupos: list[list[str]] = [[] for _ in inicios[:-1]]
        tela = -1
        for tipo, args in self.eventos:
            if tipo == "tela":
                tela += 1
            elif tipo == "linha":
                instante, linha, pedaco = args
                grupos[tela].append(f'<g class="{self._aparece(L, instante)}">'
                                    f'{self._segmentos(self.MARGEM, self._y(linha), pedaco)}</g>')
            else:
                instante, linha, comando, digitacao = args
                y, x = self._y(linha), self.MARGEM + 2 * self.largura_letra
                largura = len(comando) * self.largura_letra
                # Uma faixa da cor do fundo desliza para a direita, um caractere por vez: a digitação.
                cobre = L.anima([(0.0, "transform:none"), (instante, "transform:none"),
                                 (instante + digitacao, f"transform:translateX({largura:.1f}px)")],
                                f"steps({len(comando)},end)")
                grupos[tela].append(
                    f'<g class="{self._aparece(L, instante)}"><text x="{self.MARGEM}" y="{y}" '
                    f'fill="{self.t.seguro}">$</text>'
                    f'<text x="{x:.1f}" y="{y}" fill="{self.t.tinta}" xml:space="preserve">{escapar(comando)}</text>'
                    f'<rect class="{cobre}" x="{x - 1:.1f}" y="{y - 16}" width="{largura + 12:.1f}" height="22" '
                    f'fill="{self.t.superficie}"/></g>')
        telas = []
        for k, conteudo in enumerate(grupos):
            entra, sai = inicios[k], inicios[k + 1]
            classe = L.anima([(0.0, "opacity:0"), (entra, "opacity:0"), (entra + 0.2, "opacity:1"),
                              (sai - 0.25, "opacity:1"), (sai, "opacity:0")])
            telas.append(f'<g class="{classe}">{"".join(conteudo)}</g>')
        return self.documento("".join(telas), L, duracao)

    def documento(self, corpo: str, L: Linha, duracao: float) -> str:
        t, W, H = self.t, self.LARGURA, self.ALTURA
        titulo = "sentinela · dados sintéticos"
        estilo = "\n".join([fontes_css(titulo, "".join(set("".join(self.textos) + "$"))),
                            f"text{{font-family:{PILHA_MONO};font-size:{self.LETRA}px}}",
                            f".titulo{{font-family:{PILHA_SANS};font-size:13px}}", L.css(duracao - 1.0)])
        pontos = "".join(f'<circle cx="{26 + i * 18}" cy="24" r="5.5" fill="{t.linha}"/>' for i in range(3))
        return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" '
                f'role="img" aria-labelledby="titulo descricao"><title id="titulo">Sentinela no terminal</title>'
                f'<desc id="descricao">O scan encontra nome, CPF, e-mail, telefone, endereço e CEP sem exibi-los; '
                f'o redact troca cada um por uma etiqueta como [NOME_1]; o restore devolve os valores reais na '
                f'resposta do LLM, inclusive a etiqueta reescrita email_1.</desc>'
                f'<style>{estilo}</style>'
                f'<rect x="0.75" y="0.75" width="{W - 1.5}" height="{H - 1.5}" rx="14" fill="{t.superficie}" '
                f'stroke="{t.linha}" stroke-width="1.5"/>{pontos}'
                f'<text class="titulo" x="{W / 2}" y="28.5" text-anchor="middle" fill="{t.apagado}">{titulo}</text>'
                f'<line x1="0" y1="48" x2="{W}" y2="48" stroke="{t.linha}"/>{corpo}</svg>\n')


def gerar_terminal(execucao: Execucao, caminho: Path) -> None:
    t = Terminal()
    t.tela()
    t.comentario("# Uma conversa de atendimento com dados pessoais")
    t.digitar("cat conversa.txt")
    t.mostrar(linhas_com_dados(execucao.original, execucao.trechos), 1.6)
    t.pular()
    t.comentario("# scan: encontra e valida, sem exibir os dados")
    t.digitar("sentinela scan --model modelo.bin conversa.txt")
    t.mostrar([[(linha, None)] for linha in execucao.scan.rstrip("\n").split("\n")], 3.2)

    t.tela()
    t.comentario("# redact: o LLM só recebe etiquetas; o mapa fica local e cifrado")
    t.digitar("export SENTINELA_MAP_PASSWORD='********'")
    t.digitar("sentinela redact --model modelo.bin --map mapa.snt conversa.txt")
    t.mostrar([com_etiquetas(linha) for linha in execucao.anonimizado.rstrip("\n").split("\n")], 2.6)
    t.pular()
    t.comentario("# restore: a resposta do LLM volta com os dados reais")
    t.digitar("cat resposta.txt        # o LLM reescreveu uma etiqueta: email_1")
    t.mostrar([com_etiquetas(RESPOSTA_LLM)], 1.2)
    t.digitar("sentinela restore --map mapa.snt resposta.txt")
    t.mostrar([com_valores(execucao.restaurado.rstrip("\n"), execucao.valores)], 4.5)
    caminho.write_text(t.montar(), encoding="utf-8")


# --- diagrama do fluxo --------------------------------------------------------------------------

class Fluxo:
    """O caminho do texto: redact na ida, o LLM no meio, restore na volta e o mapa entre os dois."""

    LARGURA, ALTURA = 960, 430

    def __init__(self, tema: Tema) -> None:
        self.t = tema
        self.sans, self.mono = Medidor(SANS), Medidor(MONO)
        self.textos_sans: list[str] = []
        self.textos_mono: list[str] = []

    def caixa(self, x, y, w, h, fundo=None, borda=None) -> str:
        return (f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="14" fill="{fundo or self.t.superficie}" '
                f'stroke="{borda or self.t.linha}" stroke-width="1.5"/>')

    def texto(self, x, y, conteudo, tamanho=15, cor=None, peso=400, familia="sans") -> str:
        (self.textos_mono if familia == "mono" else self.textos_sans).append(conteudo)
        return (f'<text class="{familia}" x="{x}" y="{y}" font-size="{tamanho}" font-weight="{peso}" '
                f'fill="{cor or self.t.tinta}" xml:space="preserve">{escapar(conteudo)}</text>')

    def pastilha(self, x, y, conteudo, dado: bool) -> tuple[str, float]:
        t = self.t
        medida, familia, tamanho = (self.sans, "sans", 14) if dado else (self.mono, "mono", 13)
        largura = medida.largura(conteudo, tamanho) + 12
        borda, fundo, cor = ((t.dado_borda, t.dado_fundo, t.dado_texto) if dado else
                             (t.etiqueta_borda, t.etiqueta_fundo, t.etiqueta_texto))
        svg = (f'<rect x="{x}" y="{y - 15}" width="{largura:.1f}" height="21" rx="6" fill="{fundo}" '
               f'stroke="{borda}" stroke-width="1.2"/>' + self.texto(x + 6, y, conteudo, tamanho, cor, familia=familia))
        return svg, x + largura

    def frase(self, x, y, partes: list[tuple[str, str | None]]) -> str:
        """Texto corrido com trechos realçados: (texto, None | 'dado' | 'etiqueta')."""
        svg = []
        for conteudo, realce in partes:
            if realce is None:
                svg.append(self.texto(x, y, conteudo, 14))
                x += self.sans.largura(conteudo, 14)
            else:
                trecho, x = self.pastilha(x + 2, y, conteudo, realce == "dado")
                svg.append(trecho)
                x += 2
        return "".join(svg)

    def seta(self, x1, y1, x2, y2, tracejada=False) -> str:
        traco = ' stroke-dasharray="4 5"' if tracejada else ""
        return (f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="{self.t.apagado}" stroke-width="1.6"'
                f'{traco} marker-end="url(#ponta)"/>')

    def cartao(self, x, y, w, titulo, partes) -> str:
        return (self.caixa(x, y, w, 92) + self.texto(x + 18, y + 32, titulo, 13.5, self.t.apagado)
                + self.frase(x + 18, y + 64, partes))

    def etapa(self, x, y, comando, linhas) -> str:
        partes = [self.caixa(x, y, 250, 92), self.texto(x + 18, y + 33, comando, 16, peso=700, familia="mono")]
        partes += [self.texto(x + 18, y + 58 + i * 19, linha, 13.5, self.t.apagado) for i, linha in enumerate(linhas)]
        return "".join(partes)

    def montar(self) -> str:
        t, W, H = self.t, self.LARGURA, self.ALTURA
        p = [(f'<rect x="20" y="20" width="620" height="{H - 40}" rx="18" fill="{t.superficie}" '
              f'fill-opacity=".5" stroke="{t.linha}" stroke-dasharray="3 6"/>'),
             self.texto(40, 50, "NA SUA MÁQUINA", 12, t.seguro, 700), self.texto(680, 50, "FORA DELA", 12, t.apagado, 700)]
        # Ida.
        p.append(self.cartao(40, 72, 200, "Texto original", [("Helena,", None), ("529.982.247-25", "dado")]))
        p.append(self.seta(242, 118, 274, 118))
        p.append(self.etapa(280, 72, "sentinela redact", ["valida CPF, CNPJ, cartão...", "e acha nomes com o modelo"]))
        p.append(self.seta(532, 118, 674, 118))
        p.append(self.cartao(680, 72, 260, "O LLM recebe", [("[NOME_1]", "etiqueta"), (",", None),
                                                            ("[CPF_1]", "etiqueta")]))
        # Volta.
        p.append(self.seta(810, 166, 810, 294))
        p.append(self.cartao(680, 300, 260, "O LLM responde", [("[NOME_1]", "etiqueta"), (" aprovada", None)]))
        p.append(self.seta(678, 346, 536, 346))
        p.append(self.etapa(280, 300, "sentinela restore", ["aceita cpf_1, [ CPF 1 ]...", "inclusive em streaming"]))
        p.append(self.seta(278, 346, 246, 346))
        p.append(self.cartao(40, 300, 200, "Resposta final", [("Helena", "dado"), (" aprovada", None)]))
        # O mapa liga as duas etapas e nunca sai da máquina.
        p.append(self.caixa(290, 190, 230, 84, t.cofre, t.cofre_aresta))
        p.append(self.texto(308, 218, "mapa", 15, CLARO_SOBRE_COFRE, 700, familia="mono"))
        p.append(self.texto(356, 218, "(o cofre)", 13.5, CLARO_SOBRE_COFRE))
        p.append(self.texto(308, 242, "[NOME_1] → Helena", 13, CLARO_SOBRE_COFRE, familia="mono"))
        p.append(self.texto(308, 262, "permissão 600 · AES-256-GCM", 12, "#c3cad4"))
        p.append(self.seta(405, 166, 405, 186, tracejada=True))
        p.append(self.seta(405, 276, 405, 296, tracejada=True))

        css = "\n".join([fontes_css("".join(self.textos_sans), "".join(self.textos_mono)),
                         f".sans{{font-family:{PILHA_SANS}}}", f".mono{{font-family:{PILHA_MONO}}}"])
        return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" '
                f'role="img" aria-labelledby="titulo descricao"><title id="titulo">Como o texto vai ao LLM e volta'
                f'</title><desc id="descricao">Na sua máquina, sentinela redact troca os dados do texto por '
                f'etiquetas e grava o mapa (o cofre). O LLM, fora da máquina, recebe e responde só com etiquetas. '
                f'sentinela restore usa o mapa para devolver os dados reais na resposta.</desc><style>{css}</style>'
                f'<defs><marker id="ponta" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" '
                f'orient="auto-start-reverse"><path d="M0,1 L9,5 L0,9" fill="none" stroke="{t.apagado}" '
                f'stroke-width="1.6"/></marker></defs>'
                f'<rect width="{W}" height="{H}" rx="18" fill="{t.fundo}"/>{"".join(p)}</svg>\n')


# --- pré-visualização social --------------------------------------------------------------------

def gerar_social(caminho: Path) -> None:
    t = ESCURO
    fonte = lambda arquivo, peso, tamanho: ImageFont.truetype(str(fonte_estatica(arquivo, peso)), tamanho)
    imagem = Image.new("RGB", (1280, 640), t.fundo)
    d = ImageDraw.Draw(imagem)
    d.text((88, 92), "Sentinela LGPD", font=fonte(SANS, 800, 78), fill=t.tinta)
    d.text((90, 200), "Use IA sem entregar os dados", font=fonte(SANS, 400, 42), fill=t.tinta)
    d.text((90, 252), "pessoais dos seus clientes.", font=fonte(SANS, 400, 42), fill=t.apagado)

    def pastilha(x: float, y: float, texto: str, dado: bool) -> float:
        letra = fonte(SANS if dado else MONO, 500, 30)
        largura = letra.getlength(texto)
        borda, fundo, cor = ((t.dado_borda, t.dado_fundo, t.dado_texto) if dado else
                             (t.etiqueta_borda, t.etiqueta_fundo, t.etiqueta_texto))
        d.rounded_rectangle([x, y, x + largura + 28, y + 54], radius=12, fill=fundo, outline=borda, width=3)
        d.text((x + 14, y + 27), texto, font=letra, fill=cor, anchor="lm")
        return x + largura + 28

    for x, valor, etiqueta in ((90, "Helena Prado", "[NOME_1]"), (650, "529.982.247-25", "[CPF_1]")):
        fim = pastilha(x, 360, valor, True)
        # A fonte não tem a seta: desenhada à mão.
        d.line([(fim + 16, 387), (fim + 44, 387)], fill=t.apagado, width=3)
        d.line([(fim + 35, 378), (fim + 44, 387), (fim + 35, 396)], fill=t.apagado, width=3, joint="curve")
        pastilha(fim + 60, 360, etiqueta, False)

    d.text((90, 490), "CPF · CNPJ alfanumérico · nome · endereço · telefone · e-mail · cartão · CEP · placa",
           font=fonte(SANS, 400, 26), fill=t.tinta)
    d.text((90, 532), "CLI, biblioteca C++ e proxy para Anthropic e OpenAI · código aberto",
           font=fonte(SANS, 400, 26), fill=t.apagado)
    imagem.save(caminho, optimize=True)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build", type=Path, default=RAIZ / "build")
    args = parser.parse_args()
    gerados = cofre.gerar(args.build, SAIDA)
    gerar_terminal(executar(args.build), SAIDA / "terminal.svg")
    for tema in TEMAS:
        caminho = SAIDA / f"fluxo-{tema.nome}.svg"
        caminho.write_text(Fluxo(tema).montar(), encoding="utf-8")
        gerados.append(caminho)
    gerar_social(SAIDA / "social-preview.png")
    for caminho in gerados + [SAIDA / "terminal.svg", SAIDA / "social-preview.png"]:
        print(f"{caminho.name}: {caminho.stat().st_size / 1024:.0f} KB")


if __name__ == "__main__":
    main()
