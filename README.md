# Sentinela LGPD

**Proteja os dados pessoais dos seus clientes antes de enviar textos a um LLM, e receba a resposta com os dados de volta.**

![C++20](https://img.shields.io/badge/C%2B%2B-20-blue) ![sem dependências](https://img.shields.io/badge/depend%C3%AAncias-nenhuma-brightgreen) ![licença MIT](https://img.shields.io/badge/licen%C3%A7a-MIT-green)

O Sentinela é uma ferramenta de linha de comando e uma biblioteca C++ que encontra dados pessoais brasileiros em texto livre, como CPF, CNPJ, telefone, e-mail, cartão, CEP, placa, nome e endereço. Ele troca esses dados por tokens antes do envio ao modelo e devolve os valores reais na resposta. Tudo roda na sua máquina, sem dependências e sem enviar nada a terceiros.

```
texto original ──► sentinela redact ──► LLM ──► sentinela restore ──► resposta com os dados reais
                         │                                 ▲
                         └───── mapa.json (fica local) ─────┘
```

**Sumário:** [Por que existe](#por-que-existe) · [O conceito](#o-conceito) · [Como funciona](#como-funciona) · [Início rápido](#início-rápido) · [Como usar](#como-usar) · [Metodologia e resultados](#metodologia-e-resultados) · [Segurança](#segurança-e-limites) · [Arquitetura](#arquitetura)

## Por que existe

Empresas colam conversas de WhatsApp, tickets de suporte e registros de CRM em APIs de LLM todos os dias. Junto vão os CPFs, telefones, e-mails e cartões dos clientes.

Pela LGPD, enviar dados pessoais a um provedor externo é compartilhamento com um operador. Isso exige base legal, contrato e medidas de segurança (art. 46). Em muitos casos, o modelo nem precisa saber *quem* é o cliente para resumir a conversa, classificar o ticket ou redigir a resposta. Ele só precisa saber que existe *um* cliente, com *um* CPF e *um* e-mail.

O Sentinela aplica o princípio da **necessidade** (art. 6º, III): o LLM recebe só o que precisa para a tarefa.

## O conceito

A ideia central é a **pseudonimização reversível com consistência de referência**:

1. Cada dado pessoal vira um token com tipo e número: `[CPF_1]`, `[EMAIL_1]`, `[NOME_1]`.
2. **O mesmo valor sempre recebe o mesmo token**, mesmo escrito de formas diferentes. `529.982.247-25` e `52998224725` viram ambos `[CPF_1]`. Assim o LLM continua entendendo quem é quem, sem ver quem é.
3. O **mapa** token → valor original fica só na sua máquina, com permissão `600`.
4. Quando a resposta volta, o `restore` troca os tokens pelos valores reais, **mesmo que o LLM os tenha reescrito** (`cpf_1`, `[ CPF 1 ]`, `PHONE-1`).

```console
$ sentinela redact --model modelo.bin --map mapa.json conversa.txt
[09:12] Cliente: Bom dia! Aqui é a [NOME_1], quero fechar o plano empresarial.
[09:15] Cliente: CPF [CPF_1], CNPJ [CNPJ_1] (o novo, alfanumérico).
[09:15] Cliente: Meu e-mail é [EMAIL_1] e o celular [TELEFONE_1].
[09:17] Cliente: [ENDERECO_1], CEP [CEP_1]. Pago no cartão [CARTAO_1].
[09:20] Atendente: Perfeito. Confirmo o CPF [CPF_1] e envio o contrato para [EMAIL_1].

$ echo "Olá, [ NOME_1 ]! Enviarei o contrato para email_1 e ligarei em [TELEFONE 1]." | sentinela restore --map mapa.json
Olá, Helena Prado! Enviarei o contrato para maria.souza@exemplo.com.br e ligarei em (21) 99876-5432.
```

> **Pseudonimização ou anonimização?** No modo padrão (`tag`), quem tem o mapa consegue reverter os tokens. Pela LGPD (art. 13, §4º), isso é **pseudonimização**: o dado continua pessoal, mas o provedor do LLM não o recebe. Os modos `mask` e `remove` são irreversíveis e servem quando a resposta não precisa dos dados de volta.

## Como funciona

O processamento tem cinco etapas. Todas rodam em memória, em uma passada sobre o texto.

```
            ┌──────────────────────────── detecção ────────────────────────────┐
texto ──►   │ detectores determinísticos      modelo de NER (opcional)         │ ──► resolução de ──► substituição ──► texto protegido
            │ CPF, CNPJ, telefone, e-mail,    nome e endereço, treinado        │     sobreposições    token / máscara
            │ cartão, CEP, placa              e executado em C++               │                      / rótulo
            └──────────────────────────────────────────────────────────────────┘                          │
                                                                                                         mapa (600)
                                                                                                          │
resposta do LLM ──► restore tolerante (aceita tokens reescritos, avisa os desconhecidos) ──► resposta com os dados reais
```

**1. Detectores determinísticos.** Cada tipo estruturado tem um scanner próprio que *valida* o que encontra, em vez de só casar um formato:

| Tipo | Exemplos | Validação |
|---|---|---|
| CPF | `529.982.247-25`, `52998224725` | dígitos verificadores (módulo 11) |
| CNPJ | `11.222.333/0001-81`, `12.ABC.345/01DE-35` | módulo 11, **inclusive o CNPJ alfanumérico** (IN RFB 2.229/2024) |
| Telefone | `+55 21 96808-8030`, `(21) 3333-4444`, `98765-4321` | DDDs válidos da Anatel, celular × fixo |
| E-mail | `joao.silva+crm@empresa.com.br` | estrutura e domínio de topo |
| Cartão | `4111 1111 1111 1111` | Luhn, bandeira e agrupamento |
| CEP | `20040-002` | formato |
| Placa | `BRA2E19`, `ABC-1234` | padrões Mercosul e antigo |

**2. Modelo de NER (opcional).** Nome e endereço não têm dígito verificador: só o contexto diz que "Helena Prado" é uma pessoa. Para isso, o Sentinela tem um modelo de reconhecimento de entidades **treinado e executado em C++, sem bibliotecas de ML** (detalhes em [Metodologia](#metodologia-e-resultados)).

| Tipo | Exemplos |
|---|---|
| Nome | `Helena Prado`, `joão da silva` |
| Endereço | `Rua Real Grandeza, 100`, `Av. Brasil 500` |

**3. Confiança.** Cada detecção tem uma confiança entre 0 e 1. Um CPF formatado com dígito errado ainda é marcado, porque provavelmente é um erro de digitação em um dado real, mas com confiança menor. Já uma sequência solta de 11 dígitos inválida é ignorada. O limite padrão é 0,5 (`--min-confidence`).

**4. Resolução de sobreposições.** Quando duas detecções disputam o mesmo trecho:

- detectores com validação determinística vencem o modelo estatístico;
- entre detectores do mesmo tipo, vence a detecção mais longa. Assim, `52998224725@gmail.com` é um e-mail inteiro, não um CPF seguido de `@gmail.com`.

**5. Substituição e restauração.**

| Modo | Resultado | Reversível |
|---|---|---|
| `tag` (padrão) | `[CPF_1]` | sim, com o mapa |
| `mask` | `***.982.247-**` (preserva o formato) | não |
| `remove` | `[CPF]` | não |

O `restore` aceita as variações que LLMs costumam produzir: qualquer caixa, colchetes e espaços opcionais, separador `_`, `-` ou espaço, e apelidos em inglês (`PHONE_1` → `TELEFONE_1`). Sem colchetes, o token precisa ser uma palavra inteira: `XCPF_12` e `CPF_10` não casam com `CPF_1`. Um token que não está no mapa fica como está, e o `restore` avisa no stderr:

```console
$ echo "Ref.: [CPF_7]" | sentinela restore --map mapa.json
Ref.: [CPF_7]
aviso: 1 token não restaurado: [CPF_7]
```

## Início rápido

Requer um compilador C++20 (GCC 11+ ou Clang 14+) e CMake 3.20+. Sem CMake instalado, use `uvx cmake` no lugar de `cmake`.

```console
$ git clone <url-do-repositório> sentinela-lgpd && cd sentinela-lgpd
$ cmake -S . -B build && cmake --build build -j     # também treina build/models/sentinela-ner.bin (~2 s)
$ ctest --test-dir build --output-on-failure
$ ./build/sentinela scan examples/conversa_whatsapp.txt
```

Para instalar os binários no sistema: `cmake --install build` (use `--prefix ~/.local` para não precisar de root).

## Como usar

### 1. Ver o que há no texto, sem expor os dados

O `scan` gera um relatório com tipo, posição (linha:coluna), confiança e uma prévia mascarada. Ele **nunca** mostra o valor, então o relatório pode ir para logs e tickets.

```console
$ sentinela scan --model modelo.bin conversa.txt
2:36     NOME      0.65  H***** P****
4:22     CPF       0.99  ***.982.247-**
5:31     EMAIL     0.95  m**********@exemplo.com.br
5:70     TELEFONE  0.95  (**) *****-5432
7:18     ENDERECO  0.81  Rua **** ********, ***
...
Total: 11 (CARTAO: 1, CEP: 1, CNPJ: 1, CPF: 2, EMAIL: 2, ENDERECO: 1, NOME: 1, PLACA: 1, TELEFONE: 1)

$ sentinela scan --json --types cpf,email dump.csv     # relatório em JSON, só alguns tipos
```

### 2. Usar um LLM sem enviar os dados

```console
$ sentinela redact --model modelo.bin --map mapa.json conversa.txt > prompt.txt
$ # envie prompt.txt ao LLM e salve a resposta em resposta.txt
$ sentinela restore --map mapa.json resposta.txt
```

Ou tudo em um pipeline, com qualquer cliente de linha de comando:

```console
$ cat conversa.txt | sentinela redact --map mapa.json | seu-cliente-llm | sentinela restore --map mapa.json
```

**Conversas com vários turnos:** reutilize o mesmo mapa. A numeração continua de onde parou, e o mesmo cliente segue como `[NOME_1]` em todos os turnos.

Use `restore --strict` para tratar como erro qualquer token que não possa ser restaurado. É útil em automações que não podem entregar uma resposta com `[CPF_7]` solto.

### 3. Bloquear dados pessoais em CI ou pre-commit

```console
$ sentinela scan --check fixtures/clientes.csv    # sai com 1 se encontrar dados pessoais
```

Exemplo de hook em `.git/hooks/pre-commit`:

```sh
#!/bin/sh
git diff --cached --name-only --diff-filter=ACM -- '*.txt' '*.csv' '*.json' |
  while read -r f; do sentinela scan --check "$f" > /dev/null || { echo "dados pessoais em $f"; exit 1; }; done
```

### 4. Mascarar de forma irreversível

```console
$ sentinela redact --mode mask conversa.txt     # CPF ***.982.247-**, e-mail m**********@exemplo.com.br
$ sentinela redact --mode remove conversa.txt   # CPF [CPF], e-mail [EMAIL]
```

### 5. Como biblioteca C++

```cpp
#include <sentinela/sentinela.hpp>

sentinela::Scanner scanner;                         // todos os detectores determinísticos
sentinela::Vault vault;
sentinela::TokenReplacement tokens(vault);

const std::string prompt = sentinela::redact(texto, scanner.scan(texto), tokens);

sentinela::RestoreReport report;
const std::string resposta = vault.restore(chamar_llm(prompt), &report);
// report.unknown_tokens lista tokens que o LLM inventou ou alterou demais
```

Para estender:

- novos detectores entram pela interface `Detector` e são injetados no `Scanner`;
- novas formas de substituição entram pela interface `Replacement`.

### Referência da CLI

| Opção | Comandos | Efeito |
|---|---|---|
| `--types LISTA` | scan, redact | tipos a detectar: `cpf,cnpj,email,telefone,cep,cartao,placa,nome,endereco` |
| `--model MODELO` | scan, redact | ativa nome e endereço com o modelo treinado |
| `--min-confidence N` | scan, redact | ignora detecções abaixo de N (padrão 0,5) |
| `--mode MODO` | redact | `tag` (padrão), `mask` ou `remove` |
| `--map MAPA` | redact, restore | cria, atualiza ou lê o mapa token → valor |
| `--json` | scan | relatório em JSON |
| `--check` | scan | sai com 1 se encontrar dados pessoais |
| `--strict` | restore | sai com 1 se algum token não for restaurado |

Sem arquivo, ou com `-`, os comandos leem da entrada padrão.

| Código de saída | Significado |
|---|---|
| 0 | sucesso |
| 1 | dados pessoais encontrados (`scan --check`) ou token não restaurado (`restore --strict`) |
| 2 | erro de uso ou de execução |

## Metodologia e resultados

### Detecção determinística: validar, não só casar

Expressões regulares acham "11 dígitos", mas não sabem se são um CPF. Os detectores do Sentinela são scanners de uma passada, sem `std::regex`, que:

- verificam dígitos verificadores, DDDs e bandeiras no momento da leitura;
- pulam palavras inteiras que não podem conter um identificador.

O resultado são poucos falsos positivos e cerca de 60 MB/s em um núcleo, medidos anonimizando 43 MB de conversas sintéticas (número preliminar).

### O modelo de nomes e endereços

```
texto ─► tokenizador ─► features hasheadas ─► regressão logística ─► Viterbi (BIO) ─► entidades
          (UTF-8)        (palavra, formato,     multinomial (SGD)     transições
                          afixos, vizinhos,                           aprendidas
                          distância até "Rua")
```

- **Rótulos BIO:** cada token é início, continuação ou fora de uma entidade. O Viterbi garante sequências válidas e usa probabilidades de transição estimadas no treino.
- **Feature hashing:** as features textuais viram índices em 2¹⁸ posições, sem vocabulário. O modelo é um vetor de pesos em formato binário próprio, com cabeçalho versionado.
- **Dropout de identidade:** no treino, metade das vezes as features que dizem *qual* é a palavra são escondidas. Isso obriga o modelo a reconhecer pelo contexto nomes que nunca viu.
- **Corpus sintético:** o gerador cria frases de atendimento com nomes, ruas e ruído realista (horários, CPFs, valores, siglas). Inclui aumento de dados com nomes inventados por sílabas.

**Como avaliamos:** o conjunto de teste usa nomes, sobrenomes, ruas e **construções de frase que não aparecem no treino**. Assim, mede generalização, não memorização. Só conta como acerto a entidade com tipo e limites exatos. O treino é determinístico para uma semente fixa.

| Entidade | Precisão | Revocação | F1 |
|---|---|---|---|
| Endereço | 0,93 | 0,93 | **0,93** |
| Nome | 0,71 | 0,48 | **0,57** |

O treino leva cerca de 2 s (60 mil frases, 6 épocas, um núcleo). A inferência processa cerca de 8 MB/s, com 23 MB de RAM.

**Limitações:**

- Endereços têm estrutura forte ("Rua", "Av.", número) e generalizam bem.
- Nomes dependem do contexto da frase, e a revocação cai quando a construção é muito diferente das vistas no treino.
- Por isso o modelo é **opcional** e complementa, sem substituir, os detectores determinísticos.

Para treinar o seu modelo e ver as métricas:

```console
$ ./build/sentinela-train --out modelo.bin --seed 1
```

### Qualidade

As métricas publicadas são as medidas, mesmo quando ruins. Toda mudança passa por:

- 0 warnings com `-Wall -Wextra -Wpedantic -Wshadow -Wconversion` (a CI usa `-Werror`);
- testes unitários e ponta a ponta em Release e em Debug com AddressSanitizer e UBSan;
- medição de desempenho antes e depois, quando a mudança afeta a vazão.

## Segurança e limites

**O que o Sentinela garante:**

- o relatório do `scan` e as mensagens de erro **nunca** contêm os dados pessoais;
- o mapa é criado com permissão `600` antes de qualquer escrita;
- nada sai da máquina: sem telemetria e sem download de modelo em tempo de execução.

**O que ele não garante:**

- **O mapa é tão sensível quanto o texto original.** Hoje ele é JSON em texto claro: mantenha-o fora de backups, tickets e repositórios (o `.gitignore` do projeto já ignora `mapa*.json`).
- **Detecção não é perfeita.** Dados sem padrão (apelidos, descrições físicas, datas de nascimento soltas) e nomes em construções incomuns podem passar. Use o Sentinela como camada de redução de risco, não como garantia de conformidade.
- **Contexto ainda identifica.** "O diretor financeiro da empresa X" identifica uma pessoa sem conter nenhum dado da tabela acima.

## Arquitetura

```
include/sentinela/     API pública
  detector.hpp         interface Detector + fábrica
  scanner.hpp          executa os detectores e resolve sobreposições
  vault.hpp            mapa reversível token <-> valor e restore tolerante
  redactor.hpp         estratégias de substituição (token, máscara, rótulo)
  masking.hpp          máscaras que preservam o formato
  validators.hpp       CPF, CNPJ, Luhn
  ner/                 tokenizador, modelo, treino, avaliação e NerDetector
src/detectors/         um arquivo por detector
src/ner/               features, pesos, Viterbi e serialização do modelo
src/token_syntax.*     reconhecimento de tokens e de suas variações
apps/sentinela/        CLI: opções, comandos, relatórios, E/S
tools/train/           sentinela-train e o gerador de corpus sintético
tests/                 testes unitários e testes ponta a ponta da CLI
```

Decisões de projeto:

- **Sem dependências.** Inclui JSON e um harness de testes mínimos, para facilitar a auditoria e a compilação em qualquer ambiente.
- **Sem `std::regex`.** Scanners de uma passada são mais rápidos e validam enquanto leem.
- **Extensão por interfaces.** Detectores, substituições e relatórios são injetados, sem editar quem os usa.

Opções do CMake:

- `-DSENTINELA_TRAIN_MODEL=OFF` desativa o treino do modelo na compilação;
- `-DSENTINELA_SANITIZE=ON -DCMAKE_BUILD_TYPE=Debug` compila com AddressSanitizer e UBSan.

## Licença

[MIT](LICENSE)
