"""Linha do tempo de animações CSS para SVG: todas as peças compartilham a mesma duração e começam juntas.

Sem atrasos individuais, a animação inteira pode ser congelada em qualquer instante com um único
animation-delay negativo, o que serve para quem pede menos movimento e para conferir quadros.
"""

from __future__ import annotations

CHEGADA = "cubic-bezier(.16,1,.3,1)"
VAIVEM = "cubic-bezier(.65,0,.35,1)"


class Linha:
    def __init__(self, duracao: float) -> None:
        self.duracao = duracao
        self._regras: list[str] = []
        self._contador = 0

    def anima(self, quadros: list[tuple[float, str]], suavizacao: str = CHEGADA) -> str:
        """Registra uma animação e devolve a classe CSS que a aplica.

        quadros: (instante em segundos, declarações CSS). O primeiro instante vale também para o
        início do ciclo e o último se mantém até o fim, então a peça repousa entre os quadros.
        """
        self._contador += 1
        nome = f"a{self._contador}"
        quadros = sorted(quadros)
        if quadros[0][0] > 0:
            quadros.insert(0, (0.0, quadros[0][1]))
        if quadros[-1][0] < self.duracao:
            quadros.append((self.duracao, quadros[-1][1]))
        corpo = "".join(
            f"{100 * t / self.duracao:.3f}%{{{css};animation-timing-function:{suavizacao}}}" for t, css in quadros)
        self._regras.append(f"@keyframes {nome}{{{corpo}}}")
        self._regras.append(f".{nome}{{animation:{nome} {self.duracao}s linear infinite}}")
        return nome

    def visivel(self, entra: float, sai: float | None = None, transicao: float = 0.35) -> str:
        quadros = [(0.0, "opacity:0"), (entra, "opacity:0"), (entra + transicao, "opacity:1")]
        if sai is not None:
            quadros += [(sai, "opacity:1"), (sai + transicao, "opacity:0")]
        return self.anima(quadros)

    def css(self, congelar_em: float) -> str:
        """Regras da animação e o quadro fixo para quem prefere menos movimento."""
        congelado = (f"@media (prefers-reduced-motion:reduce){{*{{animation-delay:-{congelar_em}s!important;"
                     f"animation-play-state:paused!important}}}}")
        return "\n".join(self._regras + [congelado])
