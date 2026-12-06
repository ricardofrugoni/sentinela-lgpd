# /// script
# requires-python = ">=3.11"
# dependencies = ["pillow>=10"]
# ///
"""Gera as imagens do README rodando a CLI de verdade sobre examples/demo_atendimento.txt.

Produz demo.gif (terminal animado), antes-depois.png e social-preview.png (1280×640, para
Settings → Social preview do GitHub). Os dados do exemplo são sintéticos.

Uso: uv run docs/media/gerar_midia.py [--build build]
"""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import tempfile
from dataclasses import dataclass, field
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

RAIZ = Path(__file__).resolve().parents[2]
SAIDA = Path(__file__).resolve().parent
EXEMPLO = RAIZ / "examples" / "demo_atendimento.txt"
FONTES = Path("/usr/share/fonts/truetype/dejavu")
SENHA_DEMO = "senha-so-da-demo"
RESPOSTA_LLM = "Olá, [NOME_1]! O reembolso vai para o CPF [CPF_1]; aviso em email_1."
# Tokens canônicos e a variação que LLMs costumam escrever ("email_1"), só para o destaque visual.
TOKEN = re.compile(r"\[[A-Z]+_\d+\]|\b[a-z]+_\d+\b")

# Cores: laranja marca o dado pessoal real, azul marca o token seguro.
FUNDO = (13, 17, 23)
JANELA = (22, 27, 34)
BORDA = (48, 54, 61)
TEXTO = (230, 237, 243)
APAGADO = (139, 148, 158)
PROMPT = (63, 185, 80)
LARANJA = (231, 102, 36)
AZUL = (51, 140, 237)


def fonte(nome: str, tamanho: int) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(str(FONTES / nome), tamanho)


def misturar(cor: tuple[int, int, int], fundo: tuple[int, int, int], peso: float) -> tuple[int, int, int]:
    return tuple(round(c * peso + f * (1 - peso)) for c, f in zip(cor, fundo))


# --- execução real da CLI -----------------------------------------------------------------------

@dataclass
class Execucao:
    original: str
    trechos: list[tuple[int, int]]  # posições (em caracteres) dos dados pessoais no original
    scan: str
    anonimizado: str
    restaurado: str
    valores: list[str] = field(default_factory=list)


def executar(build: Path) -> Execucao:
    sentinela, modelo = build / "sentinela", build / "models" / "sentinela-ner.bin"
    ambiente = {**os.environ, "SENTINELA_MAP_PASSWORD": SENHA_DEMO}
    rodar = lambda *args, entrada=None: subprocess.run(  # noqa: E731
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
    valores = [original[a:b] for a, b in trechos]
    return Execucao(original, trechos, scan, anonimizado, restaurado, valores)


# --- texto com destaques ------------------------------------------------------------------------

Segmento = tuple[str, tuple[int, int, int] | None, tuple[int, int, int] | None]  # texto, cor, destaque


def segmentos(linha: str, trechos: list[tuple[int, int]], destaque, cor=TEXTO) -> list[Segmento]:
    saida, pos = [], 0
    for a, b in sorted(trechos):
        if a < pos:
            continue
        saida += [(linha[pos:a], cor, None), (linha[a:b], TEXTO, destaque)]
        pos = b
    return saida + [(linha[pos:], cor, None)]


def linhas_com_trechos(texto: str, trechos: list[tuple[int, int]], destaque) -> list[list[Segmento]]:
    resultado, inicio = [], 0
    for linha in texto.rstrip("\n").split("\n"):
        fim = inicio + len(linha)
        locais = [(a - inicio, b - inicio) for a, b in trechos if a >= inicio and b <= fim]
        resultado.append(segmentos(linha, locais, destaque))
        inicio = fim + 1
    return resultado


def trechos_de_tokens(linha: str) -> list[tuple[int, int]]:
    return [m.span() for m in TOKEN.finditer(linha)]


def trechos_de_valores(linha: str, valores: list[str]) -> list[tuple[int, int]]:
    trechos = []
    for valor in valores:
        if (i := linha.find(valor)) >= 0:
            trechos.append((i, i + len(valor)))
    return trechos


def quebrar(linha: list[Segmento], colunas: int) -> list[list[Segmento]]:
    """Quebra uma linha longa como um terminal, sem partir um trecho destacado."""
    linhas, atual, usado = [], [], 0
    for texto, cor, destaque in linha:
        while texto:
            cabe = colunas - usado
            if destaque is not None and len(texto) > cabe and usado > 0:
                linhas.append(atual)
                atual, usado = [], 0
                continue
            atual.append((texto[:cabe], cor, destaque))
            usado += len(texto[:cabe])
            texto = texto[cabe:]
            if texto:
                linhas.append(atual)
                atual, usado = [], 0
    return linhas + [atual]


def desenhar_segmentos(desenho: ImageDraw.ImageDraw, x: float, y: float, linha: list[Segmento],
                       letra: ImageFont.FreeTypeFont, altura: int, fundo) -> None:
    for texto, cor, destaque in linha:
        largura = letra.getlength(texto)
        if destaque is not None and texto:
            folga = altura * 0.12
            desenho.rounded_rectangle([x - folga, y - folga * 0.6, x + largura + folga, y + altura + folga * 0.2],
                                      radius=altura * 0.25, fill=misturar(destaque, fundo, 0.32),
                                      outline=destaque, width=max(1, altura // 14))
        desenho.text((x, y), texto, font=letra, fill=cor)
        x += largura


# --- GIF do terminal ----------------------------------------------------------------------------

class Terminal:
    LARGURA, ALTURA, MARGEM, BARRA = 980, 520, 22, 34

    def __init__(self) -> None:
        self.letra = fonte("DejaVuSansMono.ttf", 15)
        self.altura_linha = 22
        self.linhas: list[list[Segmento]] = []
        self.quadros: list[Image.Image] = []
        self.duracoes: list[int] = []

    def quadro(self, duracao: int) -> None:
        imagem = Image.new("RGB", (self.LARGURA, self.ALTURA), FUNDO)
        desenho = ImageDraw.Draw(imagem)
        desenho.rounded_rectangle([0, 0, self.LARGURA - 1, self.ALTURA - 1], radius=10, fill=JANELA, outline=BORDA)
        for i, cor in enumerate([(255, 95, 86), (255, 189, 46), (39, 201, 63)]):
            desenho.ellipse([16 + i * 20, 12, 28 + i * 20, 24], fill=cor)
        desenho.text((self.LARGURA / 2, 18), "sentinela — dados sintéticos", font=fonte("DejaVuSans.ttf", 13),
                     fill=APAGADO, anchor="mm")
        visiveis = (self.ALTURA - self.BARRA - 2 * self.MARGEM) // self.altura_linha
        for i, linha in enumerate(self.linhas[-visiveis:]):
            y = self.BARRA + self.MARGEM + i * self.altura_linha
            desenhar_segmentos(desenho, self.MARGEM, y, linha, self.letra, 17, JANELA)
        self.quadros.append(imagem)
        self.duracoes.append(duracao)

    def comentario(self, texto: str) -> None:
        self.linhas.append([(texto, APAGADO, None)])

    def digitar(self, comando: str) -> None:
        self.linhas.append([("$ ", PROMPT, None)])
        for fim in range(0, len(comando) + 1, 3):
            self.linhas[-1] = [("$ ", PROMPT, None), (comando[:fim], TEXTO, None)]
            self.quadro(35)
        self.linhas[-1] = [("$ ", PROMPT, None), (comando, TEXTO, None)]
        self.quadro(450)

    def mostrar(self, linhas: list[list[Segmento]], pausa: int) -> None:
        colunas = int((self.LARGURA - 2 * self.MARGEM) // self.letra.getlength("M"))
        for linha in linhas:
            self.linhas += quebrar(linha, colunas)
        self.quadro(pausa)

    def limpar(self) -> None:
        self.linhas = []

    def salvar(self, caminho: Path) -> None:
        self.quadros[0].save(caminho, save_all=True, append_images=self.quadros[1:], duration=self.duracoes,
                             loop=0, optimize=True, disposal=1)


def gerar_gif(execucao: Execucao, caminho: Path) -> None:
    t = Terminal()
    t.quadro(600)
    t.comentario("# Uma conversa de atendimento com dados pessoais")
    t.digitar("cat conversa.txt")
    t.mostrar(linhas_com_trechos(execucao.original, execucao.trechos, LARANJA), 2200)
    t.mostrar([[]], 0)
    t.comentario("# 1. scan: encontra e valida, sem exibir os dados")
    t.digitar("sentinela scan --model modelo.bin conversa.txt")
    t.mostrar([[(linha, TEXTO, None)] for linha in execucao.scan.rstrip("\n").split("\n")], 3200)

    t.limpar()
    t.comentario("# 2. redact: o LLM só recebe tokens; o mapa fica local e cifrado")
    t.digitar("export SENTINELA_MAP_PASSWORD='********'")
    t.digitar("sentinela redact --model modelo.bin --map mapa.snt conversa.txt")
    t.mostrar([segmentos(linha, trechos_de_tokens(linha), AZUL)
               for linha in execucao.anonimizado.rstrip("\n").split("\n")], 3200)

    t.mostrar([[]], 0)
    t.comentario("# 3. restore: a resposta do LLM volta com os dados reais")
    t.digitar("cat resposta.txt        # o LLM reescreveu um token: email_1")
    t.mostrar([segmentos(RESPOSTA_LLM, trechos_de_tokens(RESPOSTA_LLM), AZUL)], 1800)
    t.digitar("sentinela restore --map mapa.snt resposta.txt")
    resposta = execucao.restaurado.rstrip("\n")
    t.mostrar([segmentos(resposta, trechos_de_valores(resposta, execucao.valores), LARANJA)], 4500)
    t.salvar(caminho)


# --- imagem antes e depois ----------------------------------------------------------------------

def cartao(desenho, caixa, titulo: str, linhas: list[list[Segmento]], escala: int, cor_titulo) -> None:
    x0, y0, x1, y1 = caixa
    desenho.rounded_rectangle(caixa, radius=14 * escala, fill=JANELA, outline=BORDA, width=escala)
    desenho.text((x0 + 24 * escala, y0 + 18 * escala), titulo, font=fonte("DejaVuSans-Bold.ttf", 17 * escala),
                 fill=cor_titulo)
    letra = fonte("DejaVuSansMono.ttf", 15 * escala)
    for i, linha in enumerate(linhas):
        desenhar_segmentos(desenho, x0 + 24 * escala, y0 + (58 + i * 30) * escala, linha, letra, 17 * escala, JANELA)


def gerar_antes_depois(execucao: Execucao, caminho: Path, escala: int = 2) -> None:
    largura, altura = 860 * escala, 470 * escala
    imagem = Image.new("RGB", (largura, altura), FUNDO)
    desenho = ImageDraw.Draw(imagem)
    margem = 24 * escala
    antes = linhas_com_trechos(execucao.original, execucao.trechos, LARANJA)
    depois = [segmentos(l, trechos_de_tokens(l), AZUL) for l in execucao.anonimizado.rstrip("\n").split("\n")]
    cartao(desenho, (margem, margem, largura - margem, 175 * escala), "Antes: o que está na conversa", antes,
           escala, LARANJA)
    meio = 205 * escala
    desenho.text((largura / 2, meio), "↓  sentinela redact  (validação de dígitos + modelo de nomes e endereços)",
                 font=fonte("DejaVuSans.ttf", 14 * escala), fill=APAGADO, anchor="mm")
    cartao(desenho, (margem, 235 * escala, largura - margem, 386 * escala), "Depois: o que o LLM recebe", depois,
           escala, AZUL)
    rodape = "O mapa [NOME_1] → Helena Prado fica só na sua máquina, cifrado. sentinela restore devolve os dados."
    desenho.text((largura / 2, 420 * escala), rodape, font=fonte("DejaVuSans.ttf", 13 * escala), fill=APAGADO,
                 anchor="mm")
    desenho.text((largura / 2, 446 * escala), "Exemplo com dados sintéticos; saída real da CLI.",
                 font=fonte("DejaVuSans.ttf", 12 * escala), fill=APAGADO, anchor="mm")
    imagem.save(caminho, optimize=True)


# --- pré-visualização social --------------------------------------------------------------------

def gerar_social(execucao: Execucao, caminho: Path) -> None:
    imagem = Image.new("RGB", (1280, 640), FUNDO)
    desenho = ImageDraw.Draw(imagem)
    desenho.text((80, 92), "Sentinela LGPD", font=fonte("DejaVuSans-Bold.ttf", 68), fill=TEXTO)
    desenho.text((82, 190), "Dados pessoais fora do prompt.", font=fonte("DejaVuSans.ttf", 34), fill=TEXTO)
    desenho.text((82, 236), "De volta na resposta.", font=fonte("DejaVuSans.ttf", 34), fill=APAGADO)

    primeira = execucao.original.split("\n")[0].removeprefix("Cliente: ")
    deslocamento = len("Cliente: ")
    locais = [(a - deslocamento, b - deslocamento) for a, b in execucao.trechos if b <= len(primeira) + deslocamento]
    anonimizada = execucao.anonimizado.split("\n")[0].removeprefix("Cliente: ")
    letra = fonte("DejaVuSansMono.ttf", 24)
    desenho.rounded_rectangle([80, 318, 1200, 470], radius=16, fill=JANELA, outline=BORDA, width=2)
    desenhar_segmentos(desenho, 112, 346, segmentos(primeira, locais, LARANJA), letra, 28, JANELA)
    desenho.text((112, 392), "↓", font=fonte("DejaVuSans.ttf", 24), fill=APAGADO)
    desenhar_segmentos(desenho, 112, 424, segmentos(anonimizada, trechos_de_tokens(anonimizada), AZUL), letra, 28,
                       JANELA)

    detalhes = "C++20 · núcleo sem dependências · CLI, biblioteca e proxy para Anthropic e OpenAI"
    tipos = "CPF · CNPJ alfanumérico · nome · endereço · telefone · e-mail · cartão · CEP · placa"
    desenho.text((82, 512), tipos, font=fonte("DejaVuSans.ttf", 22), fill=TEXTO)
    desenho.text((82, 552), detalhes, font=fonte("DejaVuSans.ttf", 22), fill=APAGADO)
    imagem.save(caminho, optimize=True)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build", type=Path, default=RAIZ / "build")
    args = parser.parse_args()
    execucao = executar(args.build)
    gerar_gif(execucao, SAIDA / "demo.gif")
    gerar_antes_depois(execucao, SAIDA / "antes-depois.png")
    gerar_social(execucao, SAIDA / "social-preview.png")
    for nome in ("demo.gif", "antes-depois.png", "social-preview.png"):
        print(f"{nome}: {(SAIDA / nome).stat().st_size / 1024:.0f} KB")


if __name__ == "__main__":
    main()
