# Sentinela LGPD

**Use assistentes de IA, como o ChatGPT e o Claude, sem entregar a eles os dados pessoais dos seus clientes.**

![C++20](https://img.shields.io/badge/C%2B%2B-20-blue) ![núcleo sem dependências](https://img.shields.io/badge/n%C3%BAcleo-sem%20depend%C3%AAncias-brightgreen) ![licença Apache-2.0](https://img.shields.io/badge/licen%C3%A7a-Apache--2.0-blue)

**Para desenvolvedores:** [Início rápido](#início-rápido) · [Como usar](#como-usar) · [Parte técnica](#parte-técnica)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/media/cofre-escuro.svg">
  <img src="docs/media/cofre-claro.svg" alt="Animação em 6 passos. 1: você escreve uma mensagem com o nome, o CPF e o celular de uma cliente. 2: cada dado vai para um cofre e deixa no lugar uma etiqueta, como [NOME_1]. 3: o cofre fica no seu computador, trancado com a sua senha. 4: só a mensagem com etiquetas vai para a IA. 5: a IA responde usando as mesmas etiquetas. 6: com a senha, o cofre devolve os dados reais na resposta." width="100%">
</picture>

## Em um minuto

Assistentes de IA ajudam a resumir conversas, responder clientes e redigir documentos. Mas o texto que você entrega a eles sai da sua empresa e vai para os computadores de outra empresa, com os nomes, CPFs e telefones dos clientes junto. A LGPD, a lei de proteção de dados, pede que você não compartilhe dados pessoais além do necessário.

O Sentinela resolve isso em três passos:

1. **Antes de enviar**, ele troca cada dado pessoal por uma **etiqueta**, como `[NOME_1]` ou `[CPF_1]`.
2. **Os dados verdadeiros vão para um cofre**, que fica no seu computador, trancado com a sua senha.
3. **Quando a resposta volta**, o cofre troca as etiquetas pelos dados reais.

| O que você escreve | O que a IA recebe | O que fica no cofre |
|---|---|---|
| Oi, sou a **Helena Prado**. | Oi, sou a `[NOME_1]`. | `[NOME_1]` → Helena Prado |
| Meu CPF é **529.982.247-25**. | Meu CPF é `[CPF_1]`. | `[CPF_1]` → 529.982.247-25 |

A IA continua entendendo a conversa: sabe que `[NOME_1]` é a mesma pessoa do começo ao fim, e por isso a resposta continua útil. Ela só não sabe *quem* é essa pessoa.

## O cofre, em perguntas simples

**O que é o cofre?** Uma lista com duas colunas: a etiqueta e o dado verdadeiro. A etiqueta sozinha não revela nada, como o número de um armário de guarda-volumes: só quem abre o armário vê o que está dentro. No programa, o cofre se chama **mapa**.

**O que entra nele?** Só os dados que o Sentinela encontrou na mensagem. Se o mesmo CPF aparece de novo, mesmo escrito de outro jeito (com ou sem pontos), ele recebe a mesma etiqueta.

**Onde ele fica?** No seu computador, ou no servidor da sua empresa. Ele nunca é enviado para a IA nem para ninguém.

**Quem tem a chave?** Quem sabe a senha. Com senha, o cofre é guardado embaralhado (criptografado): quem copiar o arquivo sem a senha vê só caracteres sem sentido. Nem quem criou o Sentinela consegue abri-lo.

**E se eu esquecer a senha?** O cofre não abre mais, e as etiquetas da resposta não voltam a ser dados. Guarde a senha como guarda a do banco.

**E se eu usar sem senha?** Funciona, mas o cofre fica legível para quem tiver acesso ao arquivo, e o Sentinela avisa toda vez. Use senha.

**A IA consegue descobrir o dado pela etiqueta?** Não. A etiqueta não é calculada a partir do dado: é só um número em sequência. `[CPF_1]` quer dizer apenas "o primeiro CPF desta conversa".

**Quanto tempo o cofre dura?** O tempo que você quiser. Numa conversa com várias mensagens, use o mesmo cofre, e a cliente continua sendo `[NOME_1]` do começo ao fim. Terminada a conversa, você pode apagá-lo. No modo "porteiro" (abaixo), o cofre fica só na memória e some quando o programa é fechado.

## O que ele reconhece e onde usar

**Reconhece:** CPF, CNPJ (inclusive o novo, com letras), telefone, e-mail, cartão de crédito, CEP, placa de carro, nomes de pessoas e endereços. Nos números, ele confere os dígitos, como o caixa de um banco confere um CPF, e por isso quase não confunde um número qualquer com um CPF.

**Serve para:**

- **Atendimento:** resumir conversas de WhatsApp ou classificar reclamações sem enviar os contatos dos clientes.
- **Clínicas e consultórios:** organizar relatos de pacientes sem identificá-los.
- **Advocacia e contabilidade:** revisar e redigir documentos que citam pessoas, CPFs e CNPJs.
- **Recursos humanos:** triar currículos protegendo os dados dos candidatos.
- **Equipes de tecnologia:** impedir que arquivos com dados reais de clientes vão parar onde não devem (ele avisa antes).

**Há dois jeitos de usar:**

- **Pela linha de comando:** você troca os dados por etiquetas, cola o texto na IA e devolve os dados na resposta. Serve também para quem usa o ChatGPT ou o Claude pelo navegador.
- **Como porteiro:** alguém da área de tecnologia instala o Sentinela uma vez, e todo texto que os sistemas da empresa enviam à IA passa por ele, na ida e na volta. Ninguém muda a forma de trabalhar.

Tudo roda na sua máquina. É gratuito e de código aberto.

## O que ele não faz

- **Nenhum filtro é perfeito.** Um dado escrito de um jeito muito incomum pode passar, e o reconhecimento de nomes às vezes erra: marca uma palavra comum como nome ou deixa um sobrenome de fora.
- **O contexto ainda identifica.** "O diretor financeiro da empresa X" aponta para uma pessoa sem conter nenhum dado da lista.
- **Não substitui o cuidado da empresa nem a orientação jurídica.** Como o cofre permite desfazer as etiquetas, para a LGPD os dados continuam sendo pessoais. O Sentinela reduz o risco porque eles deixam de ser entregues a quem não precisa deles.

---

## Parte técnica

<img src="docs/media/terminal.svg" alt="Terminal: o scan encontra nome, CPF, e-mail, telefone, endereço e CEP sem exibi-los; o redact troca cada um por uma etiqueta como [NOME_1]; o restore devolve os valores reais na resposta do LLM, inclusive a etiqueta reescrita email_1." width="100%">

O Sentinela é uma ferramenta de linha de comando, um proxy HTTP e uma biblioteca C++ que encontram dados pessoais brasileiros em texto livre e os trocam por tokens antes do envio a um LLM. Na resposta, os tokens voltam a ser os valores reais. Nada sai da máquina além do texto já anonimizado.

**Sumário:** [O conceito](#o-conceito) · [Como funciona](#como-funciona) · [Início rápido](#início-rápido) · [Como usar](#como-usar) · [Metodologia e resultados](#metodologia-e-resultados) · [Comparação com o Presidio](#comparação-com-o-microsoft-presidio) · [Segurança](#segurança-e-limites) · [Arquitetura](#arquitetura)

## O conceito

Pela LGPD, enviar dados pessoais a um provedor externo é compartilhamento com um operador, o que exige base legal, contrato e medidas de segurança (art. 46). Em muitas tarefas, o modelo nem precisa saber *quem* é o cliente: basta saber que existe *um* cliente, com *um* CPF e *um* e-mail. O Sentinela aplica o princípio da **necessidade** (art. 6º, III) com **pseudonimização reversível com consistência de referência**:

1. Cada dado pessoal vira um token com tipo e número: `[CPF_1]`, `[EMAIL_1]`, `[NOME_1]`.
2. **O mesmo valor sempre recebe o mesmo token**, mesmo escrito de formas diferentes: `529.982.247-25` e `52998224725` viram ambos `[CPF_1]`.
3. O **mapa** token → valor original (o cofre) fica só na sua máquina, com permissão `600` e, com senha, cifrado.
4. Na volta, o `restore` troca os tokens pelos valores reais, **mesmo que o LLM os tenha reescrito** (`cpf_1`, `[ CPF 1 ]`, `PHONE-1`).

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

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/media/fluxo-escuro.svg">
  <img src="docs/media/fluxo-claro.svg" alt="Na sua máquina, sentinela redact troca os dados do texto por etiquetas e grava o mapa (o cofre). O LLM, fora da máquina, recebe e responde só com etiquetas. sentinela restore usa o mapa para devolver os dados reais na resposta." width="100%">
</picture>

Pela linha de comando, `sentinela redact` faz a ida e `sentinela restore` a volta. Pela aplicação, o `sentinela-proxy` faz as duas no caminho entre o SDK e a API do provedor, com o mapa em memória: basta apontar a `base_url` para ele. Por dentro, são cinco etapas, todas em memória e em uma passada sobre o texto.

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

**2. Modelo de NER (opcional).** Nome e endereço não têm dígito verificador: só o contexto diz que "Helena Prado" é uma pessoa. Para isso, o Sentinela tem um modelo de reconhecimento de entidades **treinado e executado em C++, sem bibliotecas de ML** (detalhes em [Metodologia](#metodologia-e-resultados)). Ele reconhece nomes como `Helena Prado` e `joão da silva` e endereços como `Rua Real Grandeza, 100` e `Av. Brasil 500`.

**3. Confiança.** Cada detecção tem uma confiança entre 0 e 1. Um CPF formatado com dígito errado ainda é marcado, porque provavelmente é um erro de digitação em um dado real, mas com confiança menor; uma sequência solta de 11 dígitos inválida é ignorada. O limite padrão é 0,5 (`--min-confidence`).

**4. Resolução de sobreposições.** Detectores com validação determinística vencem o modelo estatístico. Entre detectores do mesmo tipo, vence a detecção mais longa: `52998224725@gmail.com` é um e-mail inteiro, não um CPF seguido de `@gmail.com`.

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

**Binários prontos:** a [release](https://github.com/ricardofrugoni/sentinela-lgpd/releases) mais recente traz `sentinela`, `sentinela-proxy` e o modelo treinado para Linux x86_64 (glibc 2.39+, como Ubuntu 24.04, e OpenSSL 3). Baixe, confira o hash e rode o primeiro `scan`:

```console
$ curl -LO https://github.com/ricardofrugoni/sentinela-lgpd/releases/latest/download/sentinela-linux-x86_64.tar.gz
$ curl -LO https://github.com/ricardofrugoni/sentinela-lgpd/releases/latest/download/SHA256SUMS
$ sha256sum -c --ignore-missing SHA256SUMS
sentinela-linux-x86_64.tar.gz: OK
$ tar -xzf sentinela-linux-x86_64.tar.gz && cd sentinela-linux-x86_64
$ echo "Sou a Helena Prado, CPF 529.982.247-25." | ./sentinela scan --model sentinela-ner.bin
1:7      NOME      0.99  H***** P****
1:25     CPF       0.99  ***.982.247-**

Total: 2 (CPF: 1, NOME: 1)
```

**A partir do código:** requer um compilador C++20 (GCC 11+ ou Clang 14+), CMake 3.20+ e o OpenSSL 3 com os arquivos de desenvolvimento. Sem o OpenSSL, a configuração para e diz o que instalar (Fedora: `openssl-devel`; macOS: `brew install openssl@3`).

```console
$ sudo apt install g++ cmake libssl-dev            # Debian e Ubuntu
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
$ export SENTINELA_MAP_PASSWORD='uma senha longa'      # ou --password-file senha.txt
$ sentinela redact --model modelo.bin --map mapa.snt conversa.txt > prompt.txt
$ # envie prompt.txt ao LLM e salve a resposta em resposta.txt
$ sentinela restore --map mapa.snt resposta.txt
```

Ou tudo em um pipeline, com qualquer cliente de linha de comando:

```console
$ cat conversa.txt | sentinela redact --map mapa.snt | seu-cliente-llm | sentinela restore --map mapa.snt
```

- **Mapa cifrado:** com uma senha disponível, `redact` grava o mapa com AES-256-GCM e `restore` o decifra. Sem senha configurada, um mapa cifrado pede a senha no terminal, sem eco. A senha nunca é aceita como argumento, porque ficaria visível no `ps` e no histórico do shell. Sem senha nenhuma, o mapa é gravado em JSON, com um aviso.
- **Conversas com vários turnos:** reutilize o mesmo mapa. A numeração continua de onde parou, e o mesmo cliente segue como `[NOME_1]` em todos os turnos.
- **Automação:** `restore --strict` trata como erro qualquer token que não possa ser restaurado, para nunca entregar uma resposta com `[CPF_7]` solto.
- **Mapas antigos:** `sentinela map encrypt mapa.json` cifra um mapa em JSON, no lugar; `sentinela map decrypt mapa.snt` volta para JSON, se precisar inspecioná-lo.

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

Para respostas em streaming, `sentinela::StreamRestorer` recebe o texto em pedaços e emite o texto restaurado. Ele segura só a cauda que ainda pode virar um token, e o resultado é igual ao de restaurar o texto inteiro de uma vez. Novos detectores entram pela interface `Detector`, injetados no `Scanner`; novas formas de substituição, pela interface `Replacement`.

<details>
<summary><strong>Referência da CLI</strong></summary>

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

</details>

## Metodologia e resultados

### Detecção determinística: validar, não só casar

Expressões regulares acham "11 dígitos", mas não sabem se são um CPF. Os detectores do Sentinela são scanners de uma passada, sem `std::regex`, que verificam dígitos verificadores, DDDs e bandeiras no momento da leitura e pulam palavras inteiras que não podem conter um identificador. O resultado são poucos falsos positivos e cerca de **45 MB/s** em um núcleo, anonimizando um arquivo de 32 MB com `redact` (medido pelo [benchmark](bench/resultados.md)).

### O modelo de nomes e endereços

```
texto ─► tokenizador ─► features hasheadas ─► regressão logística ─► Viterbi (BIO) ─► entidades
          (UTF-8)        (palavra, formato,     multinomial (SGD),    transições
                          afixos, vizinhos,     pesos int8            aprendidas
                          distância até "Rua",
                          prenome conhecido,
                          tratamento antes)
```

| Entidade | Precisão | Revocação | F1 |
|---|---|---|---|
| Nome | 0,85 | 0,77 | **0,81** |
| Endereço | 0,93 | 0,92 | **0,92** |
| Nome inventado, fora do léxico | 0,97 | 0,85 | 0,91 |

Média de 4 sementes, modelo int8, em um conjunto de teste com nomes, sobrenomes, ruas e **construções de frase que não aparecem no treino**: mede generalização, não memorização. Só conta como acerto a entidade com tipo e limites exatos. A última linha usa nomes inventados por sílabas: mostra que o léxico não atrapalha nomes desconhecidos, mas é otimista, porque o treino usa o mesmo gerador. Na versão anterior, o F1 de nome era 0,57.

O treino leva cerca de 1,5 s (60 mil frases, 6 épocas, um núcleo). Só o modelo processa cerca de **20 MB/s**; com todos os detectores, `redact` processa cerca de 15 MB/s, com 24 MB de RAM.

<details>
<summary><strong>Como o modelo foi construído</strong></summary>

- **Rótulos BIO:** cada token é início, continuação ou fora de uma entidade. O Viterbi garante sequências válidas e usa probabilidades de transição estimadas no treino.
- **Feature hashing:** as features textuais viram índices em 2¹⁸ posições, sem vocabulário. O hash de cada palavra é calculado uma vez e combinado com o nome da feature, sem alocar memória.
- **Dropout de identidade:** no treino, metade das vezes as features que dizem *qual* é a palavra são escondidas. Isso obriga o modelo a reconhecer pelo contexto nomes que nunca viu.
- **Léxico de prenomes do IBGE:** 144 prenomes frequentes no Censo 2010 entram como feature de *pertencimento* ("é um prenome conhecido"), não de identidade. O léxico vai embutido no modelo e não impede o reconhecimento de nomes fora dele.
- **Tratamentos:** "Sr.", "Dra.", "Prezado" e semelhantes indicam que um nome vem a seguir, mas ficam fora da entidade.
- **Quantização int8:** os pesos são treinados em float32 e gravados em int8 com uma escala por rótulo. O modelo cai de 5,2 MB para 1,3 MB, com perda de F1 de 0,005.
- **Corpus sintético:** o gerador cria frases de atendimento com nomes, ruas e ruído realista (horários, CPFs, valores, siglas). Inclui aumento de dados com nomes inventados por sílabas.
- **Comparação de variantes:** o treino é determinístico para uma semente fixa. Toda mudança no modelo é comparada pela média de 4 sementes (`uv run tools/train/ablation.py`), e só fica o que melhora a média; as variantes descartadas estão em [experimentos](docs/experimentos.md).

Para treinar o seu modelo e ver as métricas: `./build/sentinela-train --out modelo.bin --seed 1`.

</details>

**Limitações:** endereços têm estrutura forte ("Rua", "Av.", número) e generalizam bem. Nomes dependem do contexto da frase: a revocação cai quando a construção é muito diferente das vistas no treino, e palavras comuns em posição de nome (um pronome no início da frase, "uma geladeira") às vezes são marcadas. O treino é 100% sintético e ainda não há avaliação em um corpus real anotado. Por isso o modelo é **opcional** e complementa, sem substituir, os detectores determinísticos.

### Qualidade

As métricas publicadas são as medidas, mesmo quando ruins, e as variantes testadas e descartadas estão em [experimentos](docs/experimentos.md). Toda mudança passa por 0 warnings com `-Wall -Wextra -Wpedantic -Wshadow -Wconversion` (a CI usa `-Werror`), testes unitários e ponta a ponta em Release e em Debug com AddressSanitizer e UBSan, e medição de desempenho antes e depois, quando a mudança afeta a vazão.

## Comparação com o Microsoft Presidio

O [Presidio](https://github.com/microsoft/presidio) é a referência open source para detecção de dados pessoais. O benchmark em [`bench/`](bench/README.md) gera 3 mil frases de atendimento com o vocabulário de teste, CPFs, CNPJs, cartões e telefones válidos, e chamarizes inválidos que não devem ser marcados. Depois roda as duas ferramentas (`uv run --project bench bench/run.py`).

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/media/f1-por-tipo-escuro.svg">
  <img src="docs/media/f1-por-tipo-claro.svg" alt="Gráfico de barras do F1 por tipo. Sentinela: 1,00 em CPF, CNPJ, CEP, e-mail e cartão, 0,98 em placa, 0,99 em telefone, 0,81 em nome e 0,93 em endereço. Presidio: não suporta CPF, CNPJ, CEP nem placa; 0,92 em telefone, 1,00 em e-mail, 0,99 em cartão, 0,85 em nome e 0,12 em endereço." width="760">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/media/desempenho-escuro.svg">
  <img src="docs/media/desempenho-claro.svg" alt="Desempenho no mesmo conjunto: Sentinela processa 10,4 MB/s com 24 MB de memória; Presidio, 0,018 MB/s com 924 MB." width="760">
</picture>

Como ler esses números:

- **Nomes:** o modelo grande do spaCy, com 550 MB de vetores de palavras, acerta mais nomes que o modelo de 1,3 MB do Sentinela (0,85 contra 0,81). Por sobreposição, sem exigir limites exatos, a ordem se inverte: 0,94 contra 0,87.
- **Endereços:** o `LOCATION` do spaCy marca cidades e bairros, não endereços completos. O Presidio não tem um reconhecedor de endereço.
- **Tipos brasileiros:** a versão testada do Presidio não tem reconhecedores de CPF, CNPJ, CEP nem placa.
- **Erros do Sentinela que o benchmark revelou:** placas escritas em minúsculas não são detectadas, e protocolos de 11 dígitos com DDD válido seguido de 9 são marcados como celular. CNPJs alfanuméricos em minúsculas também escapavam; desde então são detectados quando escritos com a pontuação.

<details>
<summary><strong>Os mesmos números em tabela</strong></summary>

Casamento exato (tipo e limites idênticos ao gabarito):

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

A metodologia completa e as tabelas detalhadas estão em [`bench/resultados.md`](bench/resultados.md). Os gráficos são gerados a partir de `bench/resultados.json` por `uv run bench/graficos.py`; as animações e o diagrama, a partir da saída real da CLI, por `uv run docs/media/gerar_midia.py`. Todas usam a fonte Atkinson Hyperlegible (SIL Open Font License), embutida nos SVGs.

</details>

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

Decisões de projeto:

- **Sem dependências no núcleo.** Inclui JSON e um harness de testes mínimos, para facilitar a auditoria e a compilação em qualquer ambiente. As exceções ficam fora do núcleo: o OpenSSL 3, obrigatório para os programas e isolado no alvo `sentinela_crypto` e no proxy (criptografia não se escreve à mão), e o cpp-httplib, só no `sentinela-proxy`. Não existe build sem criptografia: sem o OpenSSL, a configuração para.
- **Sem `std::regex`.** Scanners de uma passada são mais rápidos e validam enquanto leem.
- **Extensão por interfaces.** Detectores, substituições e relatórios são injetados, sem editar quem os usa.

Mais detalhes em [docs/arquitetura.md](docs/arquitetura.md).

<details>
<summary><strong>Estrutura do código e opções do CMake</strong></summary>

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
src/crypto/            AES-256-GCM e scrypt com OpenSSL 3, isolados fora do núcleo
src/stream_restorer.*  restauração de texto que chega em pedaços
apps/sentinela/        CLI: opções, comandos, relatórios, E/S, mapa cifrado
apps/sentinela-proxy/  proxy HTTP: dialetos de API, SSE, sessões, auditoria
third_party/           cpp-httplib (MIT), usado só pelo proxy
tools/train/           sentinela-train, gerador de corpus sintético, léxico do IBGE e ablação
bench/                 benchmark contra o Presidio (Python via uv)
tests/                 testes unitários e testes ponta a ponta da CLI
docs/media/            animações, diagramas e gráficos do README, gerados por scripts
docs/                  produto, arquitetura e experimentos
```

- `-DSENTINELA_TRAIN_MODEL=OFF` desativa o treino do modelo na compilação;
- `-DSENTINELA_SANITIZE=ON -DCMAKE_BUILD_TYPE=Debug` compila com AddressSanitizer e UBSan.

</details>

## Licença

[Apache-2.0](LICENSE): uso livre, inclusive comercial, com concessão explícita de patentes. Autoria e componentes de terceiros em [NOTICE](NOTICE). O `third_party/cpp-httplib` mantém a licença MIT original do autor.
