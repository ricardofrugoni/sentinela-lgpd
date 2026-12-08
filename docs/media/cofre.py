"""Animação do cofre para quem não é da área técnica: o caminho de uma mensagem até a IA e de volta.

Os textos (etiquetas, conteúdo do cofre e resposta restaurada) vêm da execução real da CLI.
"""

from __future__ import annotations

import json
import os
import subprocess
import tempfile
from dataclasses import dataclass
from pathlib import Path

from animacao import VAIVEM, Linha
from tema import MONO, PILHA_MONO, PILHA_SANS, SANS, TEMAS, Medidor, Tema, escapar, fontes_css

MENSAGEM = ["Oi, sou a Helena Prado", "CPF 529.982.247-25", "celular (21) 98765-4321"]
RESPOSTA = ["Pronto! Reembolso aprovado", "para [NOME_1]", "no CPF [CPF_1]"]

LEGENDAS = [
    (0.0, "Você escreve normalmente, com os dados da cliente."),
    (2.4, "Cada dado vai para o cofre e deixa uma etiqueta no lugar."),
    (4.8, "O cofre fica no seu computador, trancado com a sua senha."),
    (6.8, "Só a mensagem com etiquetas vai para a IA."),
    (8.8, "A IA responde usando as mesmas etiquetas."),
    (12.0, "Com a sua senha, o cofre devolve os dados reais."),
    (15.6, "A IA ajudou sem nunca saber quem é a cliente."),
]
DURACAO = 18.0
FINAL = 16.6  # quadro mostrado a quem prefere menos movimento

LARGURA, ALTURA = 960, 470
DESLOCAMENTO = 480  # distância entre o seu computador e a empresa da IA
TEXTO, LINHA_TEXTO, ETIQUETA, LINHA_COFRE = 19, 32, 16, 28
BALAO_X, BALAO_Y = 40, 92
COFRE = (40, 252, 440, 408)
CLARO_SOBRE_COFRE = "#eef1f5"


@dataclass
class Execucao:
    anonimizada: list[str]
    restaurada: list[str]
    cofre: list[tuple[str, str]]


def executar(build: Path) -> Execucao:
    sentinela, modelo = build / "sentinela", build / "models" / "sentinela-ner.bin"
    ambiente = {k: v for k, v in os.environ.items() if k != "SENTINELA_MAP_PASSWORD"}
    rodar = lambda *args, entrada: subprocess.run(
        [str(sentinela), *args], input=entrada, capture_output=True, text=True, check=True, env=ambiente).stdout
    with tempfile.TemporaryDirectory() as pasta:
        mapa = str(Path(pasta) / "mapa.json")  # em texto claro só para desenhar o conteúdo do cofre
        anonimizada = rodar("redact", "--model", str(modelo), "--map", mapa, entrada="\n".join(MENSAGEM) + "\n")
        restaurada = rodar("restore", "--map", mapa, entrada="\n".join(RESPOSTA) + "\n")
        cofre = list(json.loads(Path(mapa).read_text(encoding="utf-8")).items())
    linhas = lambda texto: texto.rstrip("\n").split("\n")
    return Execucao(linhas(anonimizada), linhas(restaurada), cofre)


class Desenho:
    def __init__(self, tema: Tema, execucao: Execucao) -> None:
        self.t = tema
        self.e = execucao
        self.sans = Medidor(SANS, 400)
        self.mono = Medidor(MONO, 400)
        self.linha = Linha(DURACAO)
        self.partes: list[str] = []

    # --- peças ---

    def pastilha(self, x: float, y: float, texto: str, dado: bool, tamanho: float, classe: str = "") -> str:
        """Texto realçado com a base em (x, y): laranja para o dado real, azul e monoespaçado para a etiqueta."""
        medida = self.sans if dado else self.mono
        largura = medida.largura(texto, tamanho)
        borda, fundo, cor = ((self.t.dado_borda, self.t.dado_fundo, self.t.dado_texto) if dado else
                             (self.t.etiqueta_borda, self.t.etiqueta_fundo, self.t.etiqueta_texto))
        familia = "sans" if dado else "mono"
        alto = tamanho * 1.34
        # Dois grupos: o de fora posiciona; o de dentro anima (o transform do CSS substituiria o do atributo).
        return (f'<g transform="translate({x:.1f} {y:.1f})"><g class="{classe}">'
                f'<rect x="-6" y="{-tamanho * 0.98:.1f}" width="{largura + 12:.1f}" height="{alto:.1f}" rx="7" '
                f'fill="{fundo}" stroke="{borda}" stroke-width="1.5"/>'
                f'<text class="{familia}" font-size="{tamanho}" fill="{cor}">{escapar(texto)}</text></g></g>')

    def balao(self, x: float, y: float, largura: float, altura: float, voce: bool) -> str:
        """Balão de conversa: o canto mais fechado aponta para quem fala."""
        r, q = 18, 5
        cantos = (r, r, q, r) if voce else (r, r, r, q)  # sup. esq., sup. dir., inf. dir., inf. esq.
        a, b, c, d = cantos
        caminho = (f"M{x + a},{y} H{x + largura - b} Q{x + largura},{y} {x + largura},{y + b} "
                   f"V{y + altura - c} Q{x + largura},{y + altura} {x + largura - c},{y + altura} "
                   f"H{x + d} Q{x},{y + altura} {x},{y + altura - d} V{y + a} Q{x},{y} {x + a},{y} Z")
        return (f'<path d="{caminho}" fill="{self.t.superficie}" stroke="{self.t.linha}" stroke-width="1.5" '
                f'filter="url(#sombra)"/>')

    def cadeado(self, x: float, y: float, cor: str, aberto_em: list[tuple[float, bool]]) -> str:
        quadros = [(t, f"transform:translateY({-5 if aberto else 0}px)") for t, aberto in aberto_em]
        alca = self.linha.anima(quadros, VAIVEM)
        return (f'<g transform="translate({x} {y})">'
                f'<path class="{alca}" d="M3.5,8 V4.5 a4.5,4.5 0 0 1 9,0 V8" fill="none" stroke="{cor}" '
                f'stroke-width="2.2" stroke-linecap="round"/>'
                f'<rect x="0" y="8" width="16" height="12" rx="3" fill="{cor}"/></g>')

    def legenda(self, texto: str, entra: float, sai: float | None) -> str:
        classe = self.linha.visivel(entra, sai, 0.3)
        return (f'<text class="sans {classe}" x="40" y="{ALTURA - 26}" font-size="20" font-weight="650" '
                f'fill="{self.t.tinta}">{escapar(texto)}</text>')

    # --- cena ---

    def largura_balao(self, pares: list[tuple[str, str, bool]]) -> float:
        """pares: (texto antes, trecho realçado, é dado). A maior linha, em qualquer dos estados, define o balão."""
        maior = 0.0
        for antes, trecho, dado in pares:
            base = self.sans.largura(antes, TEXTO)
            realce = (self.sans.largura(trecho, TEXTO) if dado else self.mono.largura(trecho, ETIQUETA)) + 14
            maior = max(maior, base + (realce if trecho else 0))
        return maior + 40

    def montar(self) -> str:
        t, e, L = self.t, self.e, self.linha
        etiquetas = [etiqueta for etiqueta, _ in e.cofre]
        valores = dict(e.cofre)
        p = self.partes

        # Zonas: o seu computador à esquerda, a empresa da IA à direita.
        p.append(f'<text class="sans rotulo" x="40" y="44" fill="{t.seguro}">NO SEU COMPUTADOR</text>')
        p.append(f'<text class="sans rotulo" x="{40 + DESLOCAMENTO}" y="44" fill="{t.apagado}">'
                 f'NA EMPRESA DA IA</text>')
        p.append(f'<line x1="480" y1="30" x2="480" y2="{ALTURA - 70}" stroke="{t.linha}" stroke-width="1.5" '
                 f'stroke-dasharray="2 7" stroke-linecap="round"/>')
        p.append(f'<rect x="446" y="226" width="68" height="22" rx="11" fill="{t.fundo}"/>'
                 f'<text class="sans" x="480" y="241" font-size="12" text-anchor="middle" fill="{t.apagado}">'
                 f'internet</text>')

        # O cofre, com a persiana que tranca.
        x0, y0, x1, y1 = COFRE
        ix0, iy0, ix1, iy1 = x0 + 12, y0 + 40, x1 - 12, y1 - 12
        p.append(f'<rect x="{x0}" y="{y0}" width="{x1 - x0}" height="{y1 - y0}" rx="16" fill="{t.cofre}" '
                 f'stroke="{t.cofre_aresta}" stroke-width="1.5" filter="url(#sombra)"/>')
        p.append(f'<text class="sans" x="{x0 + 18}" y="{y0 + 26}" font-size="15" font-weight="700" '
                 f'fill="{CLARO_SOBRE_COFRE}">Cofre</text>')
        p.append(f'<text class="sans" x="{x0 + 70}" y="{y0 + 26}" font-size="13" fill="{CLARO_SOBRE_COFRE}" '
                 f'fill-opacity=".7">só no seu computador</text>')
        aberto = [(0.0, True), (5.5, True), (5.9, False), (12.0, False), (12.4, True)]
        p.append(self.cadeado(x1 - 34, y0 + 10, t.seguro, aberto))
        p.append(f'<rect x="{ix0}" y="{iy0}" width="{ix1 - ix0}" height="{iy1 - iy0}" rx="10" '
                 f'fill="{t.cofre_interior}"/>')

        coluna_valor = ix0 + 16 + max(self.mono.largura(et, 14) for et in etiquetas) + 44
        linha_cofre = {et: iy0 + 28 + i * LINHA_COFRE for i, et in enumerate(etiquetas)}
        for i, etiqueta in enumerate(etiquetas):
            y = linha_cofre[etiqueta]
            chega = 3.0 + i * 0.28 + 0.75
            p.append(self.pastilha(ix0 + 16, y, etiqueta, False, 14, L.visivel(chega - 0.15)))
            seta = L.visivel(chega - 0.15)
            p.append(f'<path class="{seta}" d="M{coluna_valor - 34},{y - 5} h18 m-5,-4 l5,4 l-5,4" fill="none" '
                     f'stroke="{t.apagado}" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"/>')

        # Balão da mensagem: começa no seu computador e vai para a IA só com as etiquetas.
        pares = []
        for original, anonima in zip(MENSAGEM, e.anonimizada):
            etiqueta = next((et for et in etiquetas if anonima.endswith(et)), "")
            antes = anonima[: len(anonima) - len(etiqueta)]
            pares.append((antes, original[len(antes):], True))
            pares.append((antes, etiqueta, False))
        largura = self.largura_balao(pares)
        altura = 24 + len(MENSAGEM) * LINHA_TEXTO
        indo = L.anima([(0.0, "transform:translateY(8px);opacity:0"), (0.5, "transform:none;opacity:1"),
                        (6.9, "transform:none;opacity:1"), (7.9, f"transform:translateX({DESLOCAMENTO}px);opacity:1")])
        mensagem = [f'<g class="{indo}">', self.balao(BALAO_X, BALAO_Y, largura, altura, voce=True)]
        rotulo_voce = L.visivel(0.0, 6.8, 0.3)
        rotulo_ia = L.visivel(7.4)
        mensagem.append(f'<text class="sans {rotulo_voce}" x="{BALAO_X + 2}" y="{BALAO_Y - 12}" font-size="13" '
                        f'fill="{t.apagado}">Você</text>')
        mensagem.append(f'<text class="sans {rotulo_ia}" x="{BALAO_X + 2}" y="{BALAO_Y - 12}" font-size="13" '
                        f'fill="{t.apagado}">O que a IA recebe</text>')
        voos = []
        for i, (original, anonima) in enumerate(zip(MENSAGEM, e.anonimizada)):
            etiqueta = next((et for et in etiquetas if anonima.endswith(et)), "")
            antes = anonima[: len(anonima) - len(etiqueta)]
            x = BALAO_X + 20
            y = BALAO_Y + 20 + TEXTO * 0.98 + i * LINHA_TEXTO
            mensagem.append(f'<text class="sans" x="{x}" y="{y:.1f}" font-size="{TEXTO}" fill="{t.tinta}">'
                            f'{escapar(antes)}</text>')
            if not etiqueta:
                continue
            xr = x + self.sans.largura(antes, TEXTO) + 6
            parte = 3.0 + list(etiquetas).index(etiqueta) * 0.28
            mensagem.append(self.pastilha(xr, y, etiqueta, False, ETIQUETA, L.visivel(parte + 0.2)))
            # O dado sai do balão e desce para a sua linha no cofre, onde fica.
            dx, dy = coluna_valor - xr, linha_cofre[etiqueta] - y
            escala = 15 / TEXTO
            voo = L.anima([(0.0, "transform:none;opacity:0"), (0.5, "transform:none;opacity:1"),
                           (parte, "transform:none;opacity:1"),
                           (parte + 0.9, f"transform:translate({dx:.1f}px,{dy:.1f}px) scale({escala:.3f});opacity:1")])
            voos.append(self.pastilha(xr, y, original[len(antes):], True, TEXTO, voo))
        mensagem.append("</g>")
        p.extend(mensagem)
        p.extend(voos)

        # A persiana desce sobre o conteúdo e tranca; sobe de novo para a restauração.
        persiana = L.anima([(0.0, "transform:scaleY(0)"), (4.9, "transform:scaleY(0)"),
                            (5.6, "transform:scaleY(1)"), (12.4, "transform:scaleY(1)"),
                            (13.1, "transform:scaleY(0)")], VAIVEM)
        frisos = "".join(f'<line x1="0" y1="{k}" x2="{ix1 - ix0}" y2="{k}" stroke="{t.cofre_aresta}" '
                         f'stroke-width="1"/>' for k in range(10, int(iy1 - iy0), 10))
        trancado = L.visivel(5.5, 12.2, 0.3)
        p.append(f'<g transform="translate({ix0} {iy0})"><g class="{persiana}">'
                 f'<rect width="{ix1 - ix0}" height="{iy1 - iy0}" rx="10" fill="{t.cofre}"/>{frisos}</g></g>')
        p.append(f'<g class="{trancado}"><rect x="{(ix0 + ix1) / 2 - 118}" y="{(iy0 + iy1) / 2 - 17}" '
                 f'width="236" height="34" rx="17" fill="{t.cofre}" stroke="{t.cofre_aresta}"/>'
                 f'<text class="sans" x="{(ix0 + ix1) / 2 + 12}" y="{(iy0 + iy1) / 2 + 5}" font-size="14" '
                 f'font-weight="650" text-anchor="middle" fill="{CLARO_SOBRE_COFRE}">trancado com a sua senha</text>'
                 f'</g>')
        p.append(self.cadeado((ix0 + ix1) / 2 - 104, (iy0 + iy1) / 2 - 11, t.seguro,
                              [(0.0, False)]).replace("<g ", f'<g class="{trancado}" ', 1))

        # A IA "digita" e responde com as mesmas etiquetas.
        rx, ry = BALAO_X + DESLOCAMENTO, COFRE[1]
        digitando = L.visivel(8.9, 9.9, 0.25)
        pontos = []
        for k in range(3):
            quadros = [(0.0, "opacity:.25")]
            for ciclo in range(4):
                inicio = 9.0 + ciclo * 0.3 + k * 0.1
                quadros += [(inicio, "opacity:.25"), (inicio + 0.1, "opacity:1"), (inicio + 0.2, "opacity:.25")]
            pontos.append(f'<circle class="{L.anima(quadros)}" cx="{rx + 22 + k * 16}" cy="{ry + 22}" r="4" '
                          f'fill="{t.apagado}"/>')
        p.append(f'<g class="{digitando}">{self.balao(rx, ry, 76, 44, voce=False)}{"".join(pontos)}</g>')

        pares = []
        for resposta, restaurada in zip(RESPOSTA, e.restaurada):
            etiqueta = next((et for et in etiquetas if resposta.endswith(et)), "")
            antes = resposta[: len(resposta) - len(etiqueta)]
            pares.append((antes, etiqueta, False))
            pares.append((antes, restaurada[len(antes):] if etiqueta else "", True))
        largura_resposta = self.largura_balao(pares)
        altura_resposta = 24 + len(RESPOSTA) * LINHA_TEXTO
        dx, dy = DESLOCAMENTO, ry - BALAO_Y
        volta = L.anima([(0.0, f"transform:translate({dx}px,{dy}px);opacity:0"),
                         (9.9, f"transform:translate({dx}px,{dy + 8}px);opacity:0"),
                         (10.3, f"transform:translate({dx}px,{dy}px);opacity:1"),
                         (10.9, f"transform:translate({dx}px,{dy}px);opacity:1"),
                         (11.9, "transform:none;opacity:1")])
        resposta_g = [f'<g class="{volta}">', self.balao(BALAO_X, BALAO_Y, largura_resposta, altura_resposta, False)]
        resposta_g.append(f'<text class="sans {L.visivel(0.0, 14.0, 0.3)}" x="{BALAO_X + 2}" y="{BALAO_Y - 12}" '
                          f'font-size="13" fill="{t.apagado}">Resposta da IA</text>')
        resposta_g.append(f'<text class="sans {L.visivel(14.2)}" x="{BALAO_X + 2}" y="{BALAO_Y - 12}" '
                          f'font-size="13" fill="{t.apagado}">Resposta pronta para usar</text>')
        retornos = []
        for i, resposta in enumerate(RESPOSTA):
            etiqueta = next((et for et in etiquetas if resposta.endswith(et)), "")
            antes = resposta[: len(resposta) - len(etiqueta)]
            x = BALAO_X + 20
            y = BALAO_Y + 20 + TEXTO * 0.98 + i * LINHA_TEXTO
            resposta_g.append(f'<text class="sans" x="{x}" y="{y:.1f}" font-size="{TEXTO}" fill="{t.tinta}">'
                              f'{escapar(antes)}</text>')
            if not etiqueta:
                continue
            xr = x + self.sans.largura(antes, TEXTO) + 6
            ordem = len(retornos)
            chega = 13.2 + ordem * 0.3 + 0.85
            resposta_g.append(self.pastilha(xr, y, etiqueta, False, ETIQUETA, L.visivel(0.0, chega - 0.2, 0.25)))
            # O valor sai do cofre (que continua com ele) e assume o lugar da etiqueta.
            ox, oy = coluna_valor - xr, linha_cofre[etiqueta] - y
            escala = 15 / TEXTO
            no_cofre = f"transform:translate({ox:.1f}px,{oy:.1f}px) scale({escala:.3f})"
            retorno = L.anima([(0.0, f"{no_cofre};opacity:0"), (13.1 + ordem * 0.3, f"{no_cofre};opacity:0"),
                               (13.2 + ordem * 0.3, f"{no_cofre};opacity:1"), (chega, "transform:none;opacity:1")])
            retornos.append(self.pastilha(xr, y, valores[etiqueta], True, TEXTO, retorno))
        resposta_g.append("</g>")
        p.extend(resposta_g)
        p.extend(retornos)

        # Legendas e progresso.
        for k, (entra, texto) in enumerate(LEGENDAS):
            sai = LEGENDAS[k + 1][0] - 0.3 if k + 1 < len(LEGENDAS) else None
            p.append(self.legenda(texto, entra, sai))
        for k in range(6):
            inicio = LEGENDAS[k][0]
            cor = L.anima([(0.0, f"fill:{t.linha}"), (inicio, f"fill:{t.linha}"), (inicio + 0.3, f"fill:{t.tinta}")])
            p.append(f'<rect class="{cor}" x="{LARGURA - 40 - (6 - k) * 30 + 6}" y="{ALTURA - 34}" width="24" '
                     f'height="4" rx="2" fill="{t.linha}"/>')
        return self.documento()

    def documento(self) -> str:
        t = self.t
        textos = "".join(self.partes)
        sans = "".join(set(" ".join(texto for _, texto in LEGENDAS) + "".join(MENSAGEM) + "".join(self.e.restaurada)
                           + "".join(RESPOSTA) + "NOSEUCOMPUTADORNAEMPRESADAIA internet Cofre só no seu computador "
                           "Você O que a IA recebe Resposta da IA Resposta pronta para usar trancado com a sua senha"
                           + "".join(v for _, v in self.e.cofre)))
        mono = "".join(set("".join(et for et, _ in self.e.cofre) + "[]_0123456789"))
        geral = L = self.linha
        fundo = L.anima([(0.0, "opacity:0"), (0.4, "opacity:1"), (DURACAO - 0.6, "opacity:1"),
                         (DURACAO - 0.1, "opacity:0")])
        estilo = "\n".join([
            fontes_css(sans, mono),
            f".sans{{font-family:{PILHA_SANS}}}",
            f".mono{{font-family:{PILHA_MONO};font-weight:500}}",
            ".rotulo{font-size:12px;font-weight:700;letter-spacing:.12em}",
            geral.css(FINAL),
        ])
        descricao = ("Animação em seis passos. Uma mensagem com o nome, o CPF e o celular de uma cliente; cada "
                     "dado vai para um cofre e deixa uma etiqueta como [NOME_1] no lugar; o cofre fica no seu "
                     "computador, trancado com a sua senha; só a mensagem com etiquetas vai para a IA; a IA "
                     "responde com as etiquetas; com a senha, o cofre devolve os dados reais na resposta.")
        return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {LARGURA} {ALTURA}" width="{LARGURA}" '
                f'height="{ALTURA}" role="img" aria-labelledby="titulo descricao">'
                f'<title id="titulo">Como funciona o cofre do Sentinela</title>'
                f'<desc id="descricao">{escapar(descricao)}</desc>'
                f'<style>{estilo}</style>'
                f'<defs><filter id="sombra" x="-10%" y="-10%" width="120%" height="140%">'
                f'<feDropShadow dx="0" dy="6" stdDeviation="8" flood-color="{t.sombra}" flood-opacity=".10"/>'
                f'</filter></defs>'
                f'<rect width="{LARGURA}" height="{ALTURA}" rx="18" fill="{t.fundo}"/>'
                f'<g class="{fundo}">{textos}</g></svg>\n')


def gerar(build: Path, saida: Path) -> list[Path]:
    execucao = executar(build)
    caminhos = []
    for tema_ in TEMAS:
        caminho = saida / f"cofre-{tema_.nome}.svg"
        caminho.write_text(Desenho(tema_, execucao).montar(), encoding="utf-8")
        caminhos.append(caminho)
    return caminhos
