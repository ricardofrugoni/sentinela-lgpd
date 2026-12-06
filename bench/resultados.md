# Resultados do benchmark

Gerado por `bench/run.py` em 2026-12-06. Metodologia em [`bench/README.md`](README.md).

## F1 por tipo (casamento exato de tipo e limites)

| Tipo | Sentinela (padrões) | Sentinela (+ modelo) | Presidio |
|---|---|---|---|
| CPF | 1,00 | 1,00 | não suportado |
| CNPJ | 1,00 | 1,00 | não suportado |
| TELEFONE | 0,99 | 0,99 | 0,92 |
| EMAIL | 1,00 | 1,00 | 1,00 |
| CARTAO | 1,00 | 1,00 | 0,99 |
| CEP | 1,00 | 1,00 | não suportado |
| PLACA | 0,98 | 0,98 | não suportado |
| NOME | não suportado | 0,81 | 0,85 |
| ENDERECO | não suportado | 0,93 | 0,12 |

## F1 por tipo (sobreposição: basta o trecho se sobrepor com o mesmo tipo)

| Tipo | Sentinela (padrões) | Sentinela (+ modelo) | Presidio |
|---|---|---|---|
| CPF | 1,00 | 1,00 | não suportado |
| CNPJ | 1,00 | 1,00 | não suportado |
| TELEFONE | 0,99 | 0,99 | 0,92 |
| EMAIL | 1,00 | 1,00 | 1,00 |
| CARTAO | 1,00 | 1,00 | 0,99 |
| CEP | 1,00 | 1,00 | não suportado |
| PLACA | 0,98 | 0,98 | não suportado |
| NOME | não suportado | 0,94 | 0,87 |
| ENDERECO | não suportado | 1,00 | 0,52 |

## Precisão / revocação (casamento exato)

| Tipo | Sentinela (padrões) | Sentinela (+ modelo) | Presidio |
|---|---|---|---|
| CPF | 1,00 / 1,00 | 1,00 / 1,00 | — |
| CNPJ | 1,00 / 0,99 | 1,00 / 0,99 | — |
| TELEFONE | 0,98 / 1,00 | 0,98 / 1,00 | 0,85 / 1,00 |
| EMAIL | 1,00 / 1,00 | 1,00 / 1,00 | 1,00 / 1,00 |
| CARTAO | 1,00 / 1,00 | 1,00 / 1,00 | 0,99 / 1,00 |
| CEP | 1,00 / 1,00 | 1,00 / 1,00 | — |
| PLACA | 1,00 / 0,96 | 1,00 / 0,96 | — |
| NOME | — | 0,86 / 0,77 | 0,85 / 0,86 |
| ENDERECO | — | 0,93 / 0,93 | 0,09 / 0,21 |

## Desempenho

| Ferramenta | MB/s no conjunto | MB/s em arquivo de 32 MB (`redact`) | Memória (pico) |
|---|---|---|---|
| Sentinela (padrões) | 19,78 | 44,9 | 22 MB |
| Sentinela (+ modelo) | 10,44 | 14,8 | 24 MB |
| Presidio | 0,02 | — | 924 MB |

## Ambiente

- Conjunto: 3000 frases (238 KB), semente 42
- CPU: 12th Gen Intel(R) Core(TM) i5-1235U
- Sentinela 0.1.0; Presidio 2.2.366; spaCy 3.8.18 com `pt_core_news_lg` 3.8.0
- Reconhecedores do Presidio: SpacyRecognizer, EmailRecognizer, CreditCardRecognizer, PhoneRecognizer
- Python 3.12.3; mediana de 5 execuções após aquecimento
