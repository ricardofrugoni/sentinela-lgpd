# Produto

## O problema

Empresas brasileiras querem usar LLMs (ChatGPT, Claude, Gemini) em atendimento, jurídico, RH e suporte. Os textos que alimentam esses modelos (conversas de WhatsApp, e-mails, tickets, contratos) estão cheios de dados pessoais: CPF, telefone, endereço, nome, cartão.

A LGPD exige minimizar o tratamento desses dados e controlar o compartilhamento com terceiros. Enviar o texto bruto para uma API de LLM no exterior é exatamente o que um DPO quer evitar.

As ferramentas existentes (como o Microsoft Presidio) são pesadas, em Python e pensadas para o inglês. Elas não validam dígitos verificadores brasileiros nem conhecem o CNPJ alfanumérico, que entra em vigor em 2026.

## A solução

O **Sentinela** é uma ferramenta e biblioteca em C++, rápida e sem dependências, que:

1. **detecta** dados pessoais brasileiros, validando dígitos verificadores;
2. **anonimiza** o texto antes do envio ao LLM com tokens reversíveis (`[CPF_1]`, `[NOME_1]`);
3. **restaura** os valores originais na resposta do LLM, localmente.

```
texto com dados ─► sentinela redact ─► LLM externo ─► sentinela restore ─► resposta com dados
                        │                                    ▲
                        └──────── mapa local (600) ──────────┘
```

## Usuários

| Quem | Uso |
|---|---|
| Engenheiro de ML / backend | biblioteca C++, CLI ou proxy no caminho até a API do LLM |
| Time de dados | `scan --check` em CI e pre-commit para barrar dados pessoais em fixtures e dumps |
| DPO / segurança | relatório de onde há dados pessoais, sem expor os dados |

## Escopo

- Tipos estruturados com validação: CPF, CNPJ (inclusive alfanumérico), telefone, e-mail, cartão, CEP, placa.
- Nomes e endereços por um modelo próprio, treinado e executado em C++.
- Modos de substituição: token reversível, máscara que preserva o formato, rótulo.
- CLI com `scan`, `redact` e `restore`, e uma biblioteca com API estável.
- Mapa de tokens cifrado com senha (AES-256-GCM).
- Proxy HTTP compatível com as APIs da Anthropic e da OpenAI, inclusive em streaming.

## Fora de escopo

- Ser um DLP corporativo completo, com políticas, painel e gestão de incidentes.
- Detectar dados sensíveis por inferência (saúde, religião, opinião política).
- Processar imagens, PDFs ou áudio: a entrada é sempre texto.
- Garantir anonimização no sentido jurídico estrito. O Sentinela reduz a exposição, e o README deixa claro que nomes e endereços são detectados por um modelo estatístico com erro.
