# Sentinela LGPD

**Anonimize dados pessoais antes de enviá-los a um LLM e restaure-os na resposta.** Feito em C++20, sem dependências.

Empresas colam conversas de WhatsApp, tickets e registros de CRM em APIs de LLM todos os dias, e junto vão CPFs, telefones, e-mails e cartões dos clientes. Sob a LGPD (art. 46) e a ISO/IEC 42001, isso é um risco de transferência de dados pessoais a terceiros. O Sentinela fica entre o texto e o modelo:

```
texto original ──► sentinela redact ──► LLM ──► sentinela restore ──► resposta com os dados reais
                         │                                ▲
                         └──── mapa.json (fica local) ────┘
```

```console
$ sentinela redact --map mapa.json conversa.txt
[09:15] Cliente: CPF [CPF_1], CNPJ [CNPJ_1] (o novo, alfanumérico).
[09:15] Cliente: Meu e-mail é [EMAIL_1] e o celular [TELEFONE_1].
[09:20] Atendente: Confirmo o CPF [CPF_1] e envio o contrato para [EMAIL_1].

$ echo "Enviarei o contrato para [EMAIL_1] e ligarei em [TELEFONE_1]." | sentinela restore --map mapa.json
Enviarei o contrato para maria.souza@exemplo.com.br e ligarei em (21) 99876-5432.
```

O mesmo valor recebe sempre o mesmo token, mesmo escrito de formas diferentes (`529.982.247-25` e `52998224725` viram ambos `[CPF_1]`). Assim o LLM continua entendendo quem é quem, sem ver quem é.

## O que detecta

| Tipo | Exemplos | Validação |
|---|---|---|
| CPF | `529.982.247-25`, `52998224725` | dígitos verificadores (módulo 11) |
| CNPJ | `11.222.333/0001-81`, `12.ABC.345/01DE-35` | módulo 11, **inclusive o CNPJ alfanumérico** (IN RFB 2.229/2024) |
| Telefone | `+55 21 96808-8030`, `(21) 3333-4444`, `98765-4321` | DDDs válidos da Anatel, celular × fixo |
| E-mail | `joao.silva+crm@empresa.com.br` | estrutura e domínio de topo |
| Cartão | `4111 1111 1111 1111` | Luhn, bandeira e agrupamento |
| CEP | `20040-002` | formato |
| Placa | `BRA2E19`, `ABC-1234` | padrões Mercosul e antigo |

Cada detecção tem uma **confiança**. Um CPF formatado com dígito errado ainda é marcado (provável erro de digitação em um dado real), mas com confiança menor. Já uma sequência solta de 11 dígitos inválida é ignorada. Quando detecções se sobrepõem, vence a mais longa: `52998224725@gmail.com` é um e-mail inteiro, não um CPF seguido de `@gmail.com`.

## Uso

```console
$ sentinela scan conversa.txt                 # relatório sem expor os valores
4:22     CPF       0.99  ***.982.247-**
5:31     EMAIL     0.95  m**********@exemplo.com.br
5:70     TELEFONE  0.95  (**) *****-5432
Total: 3 (CPF: 1, EMAIL: 1, TELEFONE: 1)

$ sentinela scan --json --types cpf,email dump.csv
$ sentinela scan --check fixture.txt          # código 1 se houver dados pessoais (CI / pre-commit)
$ sentinela redact --mode mask conversa.txt   # ***.982.247-**  (irreversível)
$ sentinela redact --mode remove conversa.txt # [CPF]           (irreversível)
$ cat prompt.txt | sentinela redact --map mapa.json | seu-cliente-llm | sentinela restore --map mapa.json
```

O mapa é gravado com permissão `600`, porque contém os dados originais. Um mesmo mapa pode ser reutilizado em vários turnos de uma conversa: a numeração dos tokens continua de onde parou.

## Como biblioteca

```cpp
#include <sentinela/sentinela.hpp>

sentinela::Scanner scanner;
sentinela::Vault vault;
sentinela::TokenReplacement tokens(vault);

const std::string prompt = sentinela::redact(texto, scanner.scan(texto), tokens);
const std::string resposta = vault.restore(chamar_llm(prompt));
```

Novos detectores entram pela interface `Detector` e podem ser injetados no `Scanner`. Novas formas de substituição entram pela interface `Replacement`.

## Compilação

Requer um compilador C++20 (GCC 11+, Clang 14+) e CMake 3.20+. Se não tiver o CMake, use `uvx cmake` no lugar de `cmake`.

```console
$ cmake -S . -B build
$ cmake --build build -j
$ ctest --test-dir build --output-on-failure
$ ./build/sentinela --help
```

Para compilar com AddressSanitizer e UBSan: `cmake -S . -B build-asan -DSENTINELA_SANITIZE=ON -DCMAKE_BUILD_TYPE=Debug`.

## Arquitetura

```
include/sentinela/     API pública
  detector.hpp         interface Detector + fábrica
  scanner.hpp          executa os detectores e resolve sobreposições
  vault.hpp            mapa reversível token <-> valor
  redactor.hpp         estratégias de substituição (token, máscara, rótulo)
  masking.hpp          máscaras que preservam o formato
  validators.hpp       CPF, CNPJ, Luhn
src/detectors/         um arquivo por detector
apps/sentinela/        CLI: opções, comandos, relatórios, E/S
tests/                 testes unitários e teste ponta a ponta da CLI
```

Decisões de projeto:

- **Sem `std::regex`.** Os detectores são scanners de uma passada, que validam dígitos verificadores na hora e pulam palavras inteiras que não podem conter um identificador. Desempenho preliminar: ~60 MB/s em um núcleo, anonimizando 43 MB de conversas sintéticas.
- **Sem dependências.** Inclui JSON e um harness de testes mínimos, para facilitar a auditoria e a compilação em qualquer ambiente.
- **O relatório nunca contém os dados.** O `scan` mostra só tipo, posição, confiança e uma prévia mascarada, para poder ir a logs e tickets.

## Licença

MIT
