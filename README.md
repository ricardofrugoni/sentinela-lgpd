# Sentinela LGPD

**Proteja os dados pessoais dos seus clientes antes de enviar textos a um assistente de IA (LLM), e receba a resposta com os dados de volta.**

![C++20](https://img.shields.io/badge/C%2B%2B-20-blue) ![núcleo sem dependências](https://img.shields.io/badge/n%C3%BAcleo-sem%20depend%C3%AAncias-brightgreen) ![licença Apache-2.0](https://img.shields.io/badge/licen%C3%A7a-Apache--2.0-blue)

## Em poucas palavras: para quem nunca lidou com tecnologia

**O problema.** Assistentes de inteligência artificial, como o ChatGPT e o Claude, ajudam muito a resumir conversas, responder clientes e redigir documentos. Mas, para isso, o texto sai da sua empresa e vai para os computadores de outra empresa. Se nele houver o nome, o CPF ou o telefone de um cliente, esses dados vão junto. A LGPD, a lei de proteção de dados, pede que você não compartilhe dados pessoais além do necessário.

**Uma analogia.** Imagine que você precisa da opinião de um consultor de fora sobre uma pilha de fichas de clientes. Antes de entregar as fichas, um assistente de confiança passa uma **tarja preta** sobre cada nome, CPF e telefone e escreve por cima "Cliente 1", "CPF 1", "Telefone 1". Ele anota numa **caderneta que fica trancada na sua gaveta** quem é quem. O consultor lê as fichas com as tarjas e dá a resposta: "o Cliente 1 tem direito a reembolso". O assistente abre a caderneta e devolve para você: "a Helena Prado tem direito a reembolso".

O Sentinela é esse assistente, só que automático:

| Na analogia | No Sentinela |
|---|---|
| O consultor de fora | o assistente de IA (ChatGPT, Claude e outros) |
| A tarja com "Cliente 1" | os códigos como `[NOME_1]` e `[CPF_1]` que substituem os dados |
| A caderneta com quem é quem | o "mapa", que fica só no seu computador |
| O cadeado da gaveta | a senha que embaralha o mapa (criptografia), para que só quem a tem consiga lê-lo |

O consultor nunca vê os dados reais, mas continua entendendo a situação: sabe que o "Cliente 1" é a mesma pessoa do começo ao fim, e por isso a resposta continua útil.

**O que ele reconhece:** CPF, CNPJ, telefone, e-mail, cartão de crédito, CEP, placa de carro, nomes de pessoas e endereços. Nos números, ele confere os dígitos, como faz um caixa de banco ao checar um CPF, e por isso quase não confunde um número qualquer com um CPF.

**Onde pode ser usado:**

- **Atendimento ao cliente:** resumir conversas de WhatsApp ou classificar reclamações com IA, sem enviar os contatos dos clientes.
- **Clínicas e consultórios:** pedir ajuda para organizar relatos e mensagens de pacientes sem identificar o paciente.
- **Escritórios de advocacia e de contabilidade:** usar IA para revisar e redigir documentos que citam pessoas, CPFs e CNPJs.
- **Recursos humanos:** triar currículos e mensagens de candidatos protegendo os dados pessoais.
- **Equipes de tecnologia:** impedir que planilhas e arquivos com dados reais de clientes vão parar em lugares indevidos (ele avisa antes).

**Os benefícios:**

- **Usar IA sem expor quem confia em você.** Os dados dos clientes ficam dentro de casa.
- **Ajuda a cumprir a LGPD.** Segue o princípio de compartilhar só o necessário e reduz o risco caso o texto vaze do outro lado.
- **A resposta volta completa.** Você recebe o texto final com os nomes e números verdadeiros, pronto para usar.
- **Nada é enviado a terceiros** além do texto já tarjado. O programa roda no seu computador ou no servidor da empresa.
- **É rápido e gratuito.** Processa milhares de páginas por segundo, e o código é aberto.

**Como ele entra no dia a dia.** Hoje, alguém da área de tecnologia instala o Sentinela uma vez. Ele pode funcionar como um **porteiro**: todo texto que os sistemas da empresa enviariam ao assistente de IA passa por ele primeiro, é tarjado na saída e destarjado na volta, sem que as pessoas mudem a forma de trabalhar. Ele protege os sistemas da empresa que se conectam à IA. Não funciona quando alguém cola um texto direto no site do ChatGPT pelo navegador.

**O que ele não faz.** Nenhum filtro é perfeito: um dado escrito de um jeito muito incomum pode passar, e um texto como "o diretor financeiro da empresa X" identifica alguém sem conter nenhum dado da lista. Por isso, o Sentinela **reduz muito o risco, mas não substitui** o cuidado da empresa nem a orientação jurídica. E, como a caderneta permite desfazer a tarja, para a lei os dados continuam sendo pessoais: eles só deixam de ser entregues a quem não precisa deles.

---

Para quem é da área técnica, o resto deste documento mostra o funcionamento em detalhe:

<p align="center">
  <img src="docs/media/demo.gif" alt="Terminal: o scan encontra nome, CPF, e-mail, telefone, endereço e CEP sem exibi-los; o redact troca cada um por um token como [NOME_1]; o restore devolve os valores reais na resposta do LLM, inclusive o token reescrito email_1." width="820">
</p>

O Sentinela é uma ferramenta de linha de comando, um proxy HTTP e uma biblioteca C++ que encontra dados pessoais brasileiros em texto livre, como CPF, CNPJ, telefone, e-mail, cartão, CEP, placa, nome e endereço. Ele troca esses dados por tokens antes do envio ao modelo e devolve os valores reais na resposta. Tudo roda na sua máquina, sem enviar nada a terceiros além do texto já anonimizado.

Pela linha de comando, `sentinela redact` protege o texto e `sentinela restore` devolve os dados. Pela aplicação, sem mudar o código, basta apontar a `base_url` do SDK da Anthropic ou da OpenAI para o `sentinela-proxy`:

```mermaid
sequenceDiagram
    participant App as Sua aplicação (SDK)
    participant P as sentinela-proxy (local)
    participant LLM as API do LLM
    App->>P: "Resuma: a cliente Helena Prado, CPF 529.982.247-25..."
    Note over P: detecta e troca por tokens<br/>o mapa fica em memória
    P->>LLM: "Resuma: a cliente [NOME_1], CPF [CPF_1]..."
    LLM-->>P: "[NOME_1] pediu reembolso, confirmar o CPF [CPF_1]."
    Note over P: restaura, inclusive em streaming
    P-->>App: "Helena Prado pediu reembolso, confirmar o CPF 529.982.247-25."
```

**Sumário:** [Em poucas palavras](#em-poucas-palavras-para-quem-nunca-lidou-com-tecnologia) · [Por que existe](#por-que-existe) · [O conceito](#o-conceito) · [Como funciona](#como-funciona) · [Início rápido](#início-rápido) · [Como usar](#como-usar) · [Metodologia e resultados](#metodologia-e-resultados) · [Comparação com o Presidio](#comparação-com-o-microsoft-presidio) · [Segurança](#segurança-e-limites) · [Arquitetura](#arquitetura)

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

<p align="center">
  <img src="docs/media/antes-depois.png" alt="Antes: a conversa com nome, CPF, e-mail, telefone, endereço e CEP destacados em laranja. Depois: a mesma conversa com os tokens [NOME_1], [CPF_1], [EMAIL_1], [TELEFONE_1], [ENDERECO_1] e [CEP_1] destacados em azul." width="760">
</p>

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

```mermaid
flowchart LR
    T[Texto] --> D1["1. Detectores determinísticos<br/>CPF, CNPJ, telefone, e-mail,<br/>cartão, CEP, placa"]
    T --> D2["2. Modelo de NER (opcional)<br/>nome e endereço,<br/>treinado e executado em C++"]
    D1 --> R["3. Resolução de sobreposições<br/>determinístico vence o modelo"]
    D2 --> R
    R --> S["4. Substituição<br/>token, máscara ou rótulo"]
    S --> P[Texto protegido]
    S -.->|token → valor| M[("Mapa local<br/>600, cifrado com senha")]
    L[Resposta do LLM] --> RS["5. Restore tolerante<br/>aceita tokens reescritos"]
    M -.-> RS
    RS --> F[Resposta com os dados reais]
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

**Binários prontos:** cada [release](https://github.com/ricardofrugoni/sentinela-lgpd/releases) traz `sentinela`, `sentinela-proxy` e o modelo treinado para Linux x86_64 (glibc 2.39+, como Ubuntu 24.04, e OpenSSL 3). Basta descompactar e usar `--model sentinela-ner.bin`.

**A partir do código:** requer um compilador C++20 (GCC 11+ ou Clang 14+) e CMake 3.20+. Sem CMake instalado, use `uvx cmake` no lugar de `cmake`. Para cifrar o mapa e compilar o `sentinela-proxy`, instale também o OpenSSL 3 (`sudo apt install libssl-dev`); sem ele, a CLI compila do mesmo jeito, com o mapa só em texto claro e sem o proxy.

```console
$ git clone https://github.com/ricardofrugoni/sentinela-lgpd.git && cd sentinela-lgpd
$ cmake -S . -B build && cmake --build build -j     # também treina build/models/sentinela-ner.bin (~1,5 s)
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

**Mapa cifrado:** o mapa guarda os dados originais, então cifre-o. Com uma senha disponível, `redact` grava o mapa com AES-256-GCM, e `restore` o decifra:

```console
$ export SENTINELA_MAP_PASSWORD='uma senha longa'      # ou --password-file senha.txt
$ sentinela redact --map mapa.snt conversa.txt > prompt.txt
$ sentinela restore --map mapa.snt resposta.txt
$ sentinela map encrypt mapa.json                      # cifra um mapa antigo, no lugar
$ sentinela map decrypt mapa.snt                       # volta para JSON, se precisar inspecionar
```

Sem senha configurada, um mapa cifrado pede a senha no terminal, sem eco. A senha nunca é aceita como argumento, porque ficaria visível no `ps` e no histórico do shell. Mapas JSON antigos continuam funcionando, com um aviso.

### 3. Usar o SDK do provedor sem mudar o código

O `sentinela-proxy` fala o mesmo protocolo da API do provedor. Ele anonimiza o texto das mensagens, repassa a requisição e restaura os tokens na resposta, inclusive em streaming, mesmo quando um token chega partido entre eventos (`[CP` + `F_1]`).

```console
$ sentinela-proxy --upstream https://api.anthropic.com --model modelo.bin
sentinela-proxy ouvindo em http://127.0.0.1:8787 -> https://api.anthropic.com
```

Na aplicação, só a `base_url` muda:

```python
import anthropic

client = anthropic.Anthropic(base_url="http://127.0.0.1:8787")   # a chave de API segue igual
resposta = client.messages.create(
    model="claude-opus-5-5", max_tokens=500,
    messages=[{"role": "user", "content": "Resuma: a cliente Maria Souza, CPF 529.982.247-25, pediu reembolso."}],
)
# A Anthropic recebeu "a cliente [NOME_1], CPF [CPF_1], ..."; a resposta já volta com os dados reais.
```

Com a OpenAI, use `--upstream https://api.openai.com` e `base_url="http://127.0.0.1:8787/v1"`. Para testar sem chave, sem custo e sem o modelo de nomes, rode `uv run --with anthropic python` contra o proxy apontado para um provedor falso, como fazem os testes em `tests/test_proxy.cpp`.

| Aspecto | Comportamento |
|---|---|
| Rotas | `POST /v1/messages` (e `/count_tokens`) da Anthropic e `POST /v1/chat/completions` da OpenAI. Outras rotas dão 404: o proxy não repassa o que não sabe anonimizar |
| O que é anonimizado | `system`, o texto de todas as mensagens (inclusive as do assistente) e os resultados de ferramentas. Imagens, argumentos de ferramentas e blocos de raciocínio (`thinking`) passam intactos |
| Conversas | requisições com o mesmo cabeçalho `x-sentinela-session` compartilham o mapa, que fica só em memória. Sem ele, cada requisição tem um mapa próprio |
| Chaves de API | `x-api-key` e `authorization` seguem para o provedor sem alteração e nunca vão para log |
| Auditoria | `--audit-log ARQ` grava uma linha JSON por requisição, com tipos e contagens, nunca valores |
| Rede | escuta só em `127.0.0.1` (`--allow-remote` para mudar, com aviso); TLS com verificação de certificado sempre ligada |
| Limites | corpo de até 10 MB (`--max-body-mb`), espera pelo provedor de até 600 s (`--timeout`) |
| Latência | cerca de 4 ms a mais por requisição de 10 KB, com o modelo de nomes |

### 4. Bloquear dados pessoais em CI ou pre-commit

```console
$ sentinela scan --check fixtures/clientes.csv    # sai com 1 se encontrar dados pessoais
```

Exemplo de hook em `.git/hooks/pre-commit`:

```sh
#!/bin/sh
git diff --cached --name-only --diff-filter=ACM -- '*.txt' '*.csv' '*.json' |
  while read -r f; do sentinela scan --check "$f" > /dev/null || { echo "dados pessoais em $f"; exit 1; }; done
```

### 5. Mascarar de forma irreversível

```console
$ sentinela redact --mode mask conversa.txt     # CPF ***.982.247-**, e-mail m**********@exemplo.com.br
$ sentinela redact --mode remove conversa.txt   # CPF [CPF], e-mail [EMAIL]
```

### 6. Como biblioteca C++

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

Para respostas em streaming, `sentinela::StreamRestorer` recebe o texto em pedaços e emite o texto restaurado. Ele segura só a cauda que ainda pode virar um token, e o resultado é igual ao de restaurar o texto inteiro de uma vez.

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
| `--password-file ARQ` | redact, restore, map | senha do mapa (primeira linha do arquivo); alternativa: `SENTINELA_MAP_PASSWORD` |
| `--json` | scan | relatório em JSON |
| `--check` | scan | sai com 1 se encontrar dados pessoais |
| `--strict` | restore | sai com 1 se algum token não for restaurado |

`sentinela map encrypt|decrypt MAPA` cifra ou decifra um mapa existente. Sem arquivo, ou com `-`, os comandos leem da entrada padrão. As opções do proxy estão em `sentinela-proxy --help`.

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

O resultado são poucos falsos positivos e cerca de **45 MB/s** em um núcleo, anonimizando um arquivo de 32 MB com `redact` (medido pelo [benchmark](bench/resultados.md)).

### O modelo de nomes e endereços

```
texto ─► tokenizador ─► features hasheadas ─► regressão logística ─► Viterbi (BIO) ─► entidades
          (UTF-8)        (palavra, formato,     multinomial (SGD),    transições
                          afixos, vizinhos,     pesos int8            aprendidas
                          distância até "Rua",
                          prenome conhecido,
                          tratamento antes)
```

- **Rótulos BIO:** cada token é início, continuação ou fora de uma entidade. O Viterbi garante sequências válidas e usa probabilidades de transição estimadas no treino.
- **Feature hashing:** as features textuais viram índices em 2¹⁸ posições, sem vocabulário. O hash de cada palavra é calculado uma vez e combinado com o nome da feature, sem alocar memória.
- **Dropout de identidade:** no treino, metade das vezes as features que dizem *qual* é a palavra são escondidas. Isso obriga o modelo a reconhecer pelo contexto nomes que nunca viu.
- **Léxico de prenomes do IBGE:** 144 prenomes frequentes no Censo 2010 entram como feature de *pertencimento* ("é um prenome conhecido"), não de identidade. O léxico vai embutido no modelo e não impede o reconhecimento de nomes fora dele.
- **Tratamentos:** "Sr.", "Dra.", "Prezado" e semelhantes indicam que um nome vem a seguir, mas ficam fora da entidade.
- **Quantização int8:** os pesos são treinados em float32 e gravados em int8 com uma escala por rótulo. O modelo cai de 5,2 MB para 1,3 MB, com perda de F1 de 0,005.
- **Corpus sintético:** o gerador cria frases de atendimento com nomes, ruas e ruído realista (horários, CPFs, valores, siglas). Inclui aumento de dados com nomes inventados por sílabas.

**Como avaliamos:** o conjunto de teste usa nomes, sobrenomes, ruas e **construções de frase que não aparecem no treino**. Assim, mede generalização, não memorização. Só conta como acerto a entidade com tipo e limites exatos. O treino é determinístico para uma semente fixa. Toda mudança no modelo é comparada pela média de 4 sementes (`uv run tools/train/ablation.py`), e só fica o que melhora a média; as variantes descartadas estão em [experimentos](docs/experimentos.md).

| Entidade | Precisão | Revocação | F1 |
|---|---|---|---|
| Nome | 0,85 | 0,77 | **0,81** |
| Endereço | 0,93 | 0,92 | **0,92** |
| Nome inventado, fora do léxico | 0,97 | 0,85 | 0,91 |

Média de 4 sementes, modelo int8. A última linha usa nomes inventados por sílabas: mostra que o léxico não atrapalha nomes desconhecidos, mas é otimista, porque o treino usa o mesmo gerador. Na versão anterior, o F1 de nome era 0,57.

O treino leva cerca de 1,5 s (60 mil frases, 6 épocas, um núcleo). Só o modelo processa cerca de **20 MB/s**; com todos os detectores, `redact` processa cerca de 15 MB/s, com 24 MB de RAM.

**Limitações:**

- Endereços têm estrutura forte ("Rua", "Av.", número) e generalizam bem.
- Nomes dependem do contexto da frase, e a revocação cai quando a construção é muito diferente das vistas no treino.
- O treino é 100% sintético; ainda não há avaliação em um corpus real anotado.
- Por isso o modelo é **opcional** e complementa, sem substituir, os detectores determinísticos.

Para treinar o seu modelo e ver as métricas:

```console
$ ./build/sentinela-train --out modelo.bin --seed 1
```

### Qualidade

As métricas publicadas são as medidas, mesmo quando ruins, e as variantes testadas e descartadas estão em [experimentos](docs/experimentos.md). Toda mudança passa por:

- 0 warnings com `-Wall -Wextra -Wpedantic -Wshadow -Wconversion` (a CI usa `-Werror`);
- testes unitários e ponta a ponta em Release e em Debug com AddressSanitizer e UBSan;
- medição de desempenho antes e depois, quando a mudança afeta a vazão.

## Comparação com o Microsoft Presidio

O [Presidio](https://github.com/microsoft/presidio) é a referência open source para detecção de dados pessoais. O benchmark em [`bench/`](bench/README.md) gera 3 mil frases de atendimento com o vocabulário de teste, CPFs, CNPJs, cartões e telefones válidos, e chamarizes inválidos que não devem ser marcados. Depois roda as duas ferramentas:

```console
$ uv run --project bench bench/run.py
```

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/media/f1-por-tipo-escuro.svg">
  <img src="docs/media/f1-por-tipo-claro.svg" alt="Gráfico de barras do F1 por tipo. Sentinela: 1,00 em CPF, CNPJ, CEP, e-mail e cartão, 0,98 em placa, 0,99 em telefone, 0,81 em nome e 0,93 em endereço. Presidio: não suporta CPF, CNPJ, CEP nem placa; 0,92 em telefone, 1,00 em e-mail, 0,99 em cartão, 0,85 em nome e 0,12 em endereço." width="760">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/media/desempenho-escuro.svg">
  <img src="docs/media/desempenho-claro.svg" alt="Desempenho no mesmo conjunto: Sentinela processa 10,4 MB/s com 24 MB de memória; Presidio, 0,018 MB/s com 924 MB." width="760">
</picture>

Os mesmos números em tabela, por casamento exato (tipo e limites idênticos ao gabarito):

| Tipo | Sentinela | Presidio 2.2 + spaCy `pt_core_news_lg` |
|---|---|---|
| CPF, CNPJ, CEP, placa | 0,98 a 1,00 | não suportado |
| Telefone | 0,99 | 0,92 |
| E-mail | 1,00 | 1,00 |
| Cartão | 1,00 | 0,99 |
| Nome | 0,81 | **0,85** |
| Endereço | **0,93** | 0,12 |

| | Sentinela (padrões + modelo) | Presidio |
|---|---|---|
| Vazão | 10 a 15 MB/s | 0,02 MB/s |
| Memória (pico) | 24 MB | 924 MB |

Como ler esses números:

- **Nomes:** o modelo grande do spaCy, com 550 MB de vetores de palavras, acerta mais nomes que o modelo de 1,3 MB do Sentinela. Por sobreposição, sem exigir limites exatos, a ordem se inverte: 0,94 contra 0,87.
- **Endereços:** o `LOCATION` do spaCy marca cidades e bairros, não endereços completos. O Presidio não tem um reconhecedor de endereço.
- **Tipos brasileiros:** a versão testada do Presidio não tem reconhecedores de CPF, CNPJ, CEP nem placa.

Os gráficos são gerados a partir de `bench/resultados.json` por `uv run bench/graficos.py`; o GIF e as imagens, a partir da saída real da CLI, por `uv run docs/media/gerar_midia.py`.

Erros do Sentinela que o benchmark revelou: placas e CNPJs alfanuméricos escritos em minúsculas não são detectados, e protocolos de 11 dígitos com DDD válido seguido de 9 são marcados como celular. A metodologia completa e as tabelas detalhadas estão em [`bench/resultados.md`](bench/resultados.md).

## Segurança e limites

**O que o Sentinela garante:**

- o relatório do `scan` e as mensagens de erro **nunca** contêm os dados pessoais;
- o mapa é criado com permissão `600` e gravado de forma atômica (arquivo temporário + `rename`): uma falha no meio não corrompe o mapa anterior;
- com senha, o mapa é cifrado com **AES-256-GCM**, chave derivada por **scrypt** (N = 2¹⁶, r = 8, p = 1; 64 MiB por tentativa), salt e nonce aleatórios a cada gravação. O cabeçalho inteiro é autenticado: qualquer byte alterado, ou uma senha errada, faz o `restore` falhar sem imprimir nada;
- chaves, senhas e o JSON decifrado são apagados da memória depois do uso;
- nada sai da máquina: sem telemetria e sem download de modelo em tempo de execução.

**O que ele não garante:**

- **Sem senha, o mapa é tão sensível quanto o texto original.** Ele fica em JSON em texto claro, e o Sentinela avisa no stderr. Mantenha-o fora de backups, tickets e repositórios (o `.gitignore` do projeto já ignora `mapa*.json` e `*.snt`).
- **O proxy não autentica clientes.** Quem alcança a porta usa a sua chave de API, por isso ele só escuta no loopback por padrão. Os mapas das sessões ficam em memória enquanto o processo roda.
- **A cifra vale o que vale a senha.** O scrypt encarece a força bruta, mas não salva uma senha curta. Também não protege contra quem já controla a máquina enquanto o mapa está decifrado em memória.
- **Detecção não é perfeita.** Dados sem padrão (apelidos, descrições físicas, datas de nascimento soltas) e nomes em construções incomuns podem passar. Use o Sentinela como camada de redução de risco, não como garantia de conformidade.
- **Contexto ainda identifica.** "O diretor financeiro da empresa X" identifica uma pessoa sem conter nenhum dado da tabela acima.

## Arquitetura

```
include/sentinela/     API pública
  detector.hpp         interface Detector + fábrica
  scanner.hpp          executa os detectores e resolve sobreposições
  vault.hpp            mapa reversível token <-> valor e restore tolerante
  map_cipher.hpp       interface de cifra do mapa (formato SNTLMAP1)
  redactor.hpp         estratégias de substituição (token, máscara, rótulo)
  masking.hpp          máscaras que preservam o formato
  validators.hpp       CPF, CNPJ, Luhn
  ner/                 tokenizador, modelo, treino, avaliação e NerDetector
src/detectors/         um arquivo por detector
src/ner/               features, pesos, Viterbi e serialização do modelo
src/token_syntax.*     reconhecimento de tokens e de suas variações
src/crypto/            AES-256-GCM e scrypt com OpenSSL 3, isolados num alvo opcional
src/stream_restorer.*  restauração de texto que chega em pedaços
apps/sentinela/        CLI: opções, comandos, relatórios, E/S, mapa cifrado
apps/sentinela-proxy/  proxy HTTP: dialetos de API, SSE, sessões, auditoria
third_party/           cpp-httplib (MIT), usado só pelo proxy
tools/train/           sentinela-train, gerador de corpus sintético, léxico do IBGE e ablação
bench/                 benchmark contra o Presidio (Python via uv)
tests/                 testes unitários e testes ponta a ponta da CLI
docs/media/            GIF, imagens e gráficos do README, gerados por scripts
docs/                  produto, arquitetura e experimentos
```

Decisões de projeto:

- **Sem dependências no núcleo.** Inclui JSON e um harness de testes mínimos, para facilitar a auditoria e a compilação em qualquer ambiente. As exceções ficam fora do núcleo e são opcionais: o OpenSSL, no alvo `sentinela_crypto` (criptografia não se escreve à mão), e o cpp-httplib, só no `sentinela-proxy`.
- **Sem `std::regex`.** Scanners de uma passada são mais rápidos e validam enquanto leem.
- **Extensão por interfaces.** Detectores, substituições e relatórios são injetados, sem editar quem os usa.

Opções do CMake:

- `-DSENTINELA_TRAIN_MODEL=OFF` desativa o treino do modelo na compilação;
- `-DSENTINELA_CRYPTO=AUTO|ON|OFF` controla a cifra do mapa (padrão `AUTO`: ativa se encontrar o OpenSSL 3);
- `-DSENTINELA_PROXY=OFF` deixa de compilar o `sentinela-proxy` (ele também exige o OpenSSL 3);
- `-DSENTINELA_SANITIZE=ON -DCMAKE_BUILD_TYPE=Debug` compila com AddressSanitizer e UBSan.

## Licença

[Apache-2.0](LICENSE): uso livre, inclusive comercial, com concessão explícita de patentes. Autoria e componentes de terceiros em [NOTICE](NOTICE). O `third_party/cpp-httplib` mantém a licença MIT original do autor.
