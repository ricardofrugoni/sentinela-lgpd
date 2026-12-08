# Experimentos e medições

O que foi medido em cada etapa do Sentinela, inclusive as variantes que pioraram e foram descartadas. Os números de comparação com o Presidio estão em [`bench/resultados.md`](../bench/resultados.md).

## Como as variantes são comparadas

- **Teste disjunto:** o conjunto de teste usa nomes, sobrenomes, ruas e construções de frase que não aparecem no treino. Assim, a métrica mede generalização, não memorização.
- **Casamento exato:** só conta como acerto a entidade com tipo e limites idênticos ao gabarito.
- **Várias sementes:** `uv run tools/train/ablation.py` treina com as sementes 1 a 4 e mostra a média e o desvio do F1. Uma variante só fica se melhora a média; diferenças dentro do desvio não contam.
- **Determinismo:** para uma semente fixa, o treino dá as mesmas métricas em Release e em Debug com sanitizers.

## Modelo de nomes e endereços: primeira versão

| Passo | F1 nome | F1 endereço | Observação |
|---|---|---|---|
| Primeira versão | 0,43 | 0,82 | decorava a lista de nomes do treino |
| Nomes inventados por sílabas (taxa 0,4) | 0,63 | — | força o uso de contexto e formato |
| Sequência capitalizada + dropout de identidade de 50% | 0,72 | 0,96 | o maior ganho |
| Varredura de hiperparâmetros (épocas, taxa, `hash_bits`) | ≈ | ≈ | efeito desprezível; mantidos os padrões |
| Corpus com ruído realista (horário, autor, CPF, valores, siglas) | 0,62 | 0,80 | o teste ficou mais difícil e mais realista |
| Distância até o logradouro + abreviações que não encerram frase | 0,63 | 0,89 | corrigiu "Av. Duque" cortado |
| Dropout só nos tokens de entidade | 0,55 | 0,90 | **descartada** |
| Mais contextos de nome ("Aqui é a…", "Atenciosamente,…") | **0,57** | **0,93** | versão publicada na 0.1 |

### O teste de realidade

No exemplo `examples/conversa_whatsapp.txt`, a primeira versão do modelo:

- marcava sequências com CPF, CNPJ, CEP e placa como endereço, porque no treino só números de casa tinham dígitos;
- marcava "todos os dados" e "CPF do responsável" como nome;
- não encontrava "Helena Prado".

Pela regra "o trecho mais longo vence", `CPF 52998224725` chegava a virar `[ENDERECO_7]`. Duas mudanças resolveram:

1. **Corpus realista:** horários, autores, CPFs, telefones, e-mails, valores, datas, protocolos e siglas entraram no treino rotulados como fora de entidade.
2. **Precedência:** detectores determinísticos passaram a vencer o modelo em sobreposições.

### Análise de erros

- **Endereço:** quase todos os erros eram cortes no fim (220 de 251), como `Avenida Duque` em vez de `Avenida Duque de Caxias`. A feature de distância até o logradouro reduziu bastante esse erro.
- **Nome:**

  | Erro | Ocorrências | Exemplo |
  |---|---|---|
  | Nome não encontrado | 623 | — |
  | Incluiu a palavra anterior | 184 | `Prezado Matheus…` |
  | Cortou o fim | 170 | `Fábio Matheus` em vez de `Fábio Matheus Monteiro` |

## Modelo de nomes: qualidade (0,57 → 0,81)

F1 médio em 4 sementes, teste disjunto, modelo int8.

| Variante | Nome | Endereço | Resultado |
|---|---|---|---|
| Base (versão 0.1, float32) | 0,594 | 0,946 | — |
| Sem o grupo de contextos de nome ("Aqui é a…", "Atenciosamente,…") | 0,586 | 0,914 | diagnóstico (abaixo) |
| + feature de tratamento ("Sr.", "Dra.", "Prezado" antes da palavra) | 0,696 | 0,947 | mantida |
| + léxico de prenomes do IBGE como feature de pertencimento | 0,773 | 0,937 | mantida |
| + média dos pesos nas últimas épocas (Polyak) | 0,772 | 0,935 | **descartada** |
| + média dos pesos com 8 épocas | 0,774 | 0,937 | **descartada** |
| + templates de treino com tratamentos variados ("Senhor", "Dona", "Prof.", "Doutora") | **0,807** | **0,924** | mantida |
| Identidade da palavra sem acento ("Joao" = "João") | 0,792 | 0,923 | **descartada** |

- **Uma queda que era ruído.** Com uma única semente, incluir contextos de nome parecia derrubar o F1 de 0,63 para 0,57. Em 4 sementes, remover esse grupo *piora* nome (0,594 → 0,586) e endereço (0,946 → 0,914). A queda vinha da semente e de mudanças feitas ao mesmo tempo.
- **Léxico de prenomes.** 144 prenomes da API de Nomes do IBGE (Censo 2010): a união dos 20 primeiros por sexo, por década de nascimento e por UF. O arquivo é `tools/train/data/prenomes-ibge.txt`, com fonte e licença no cabeçalho, e o léxico vai embutido no modelo. Ele cobre 100% dos prenomes do treino e 80% dos de teste. Os 40% de nomes inventados por sílabas no treino evitam que o modelo dependa do léxico.
- **Nomes fora do léxico.** Em frases de teste com nomes, sobrenomes e ruas inventados por sílabas, o F1 de nome é 0,907 com o léxico e 0,905 sem: o léxico não piora nomes desconhecidos. O número é otimista, porque o treino usa o mesmo gerador de sílabas.
- **Tratamentos.** A lista ("sr", "dra", "prezado", "titular"...) é conhecimento genérico de português e inclui palavras dos templates de teste. Os templates de treino usam outros tratamentos ("Senhor", "Dona", "Prof.", "Caro"), para que o modelo aprenda o pertencimento à lista, e não as palavras do teste.

### Quantização int8

- Pesos em int8 com uma escala por rótulo: de 5,2 MB para **1,3 MB**.
- Perda média de F1: 0,005 em nome e nula em endereço (meta: até 0,01).
- O formato `SNTLNER2` guarda o tipo de peso (float32 ou int8) e o léxico; o carregador continua lendo o `SNTLNER1`.

### Vazão da inferência

`scan --types nome,endereco` sobre 16,8 MB de frases de atendimento, um núcleo:

| Passo | MB/s |
|---|---|
| Base | 6,2 |
| FNV-1a incremental, sem montar strings | 8,7 |
| Nomes de feature com hash em tempo de compilação | 9,3 |
| Hash de cada palavra uma vez por token, combinado por splitmix64 | ~10 |
| Pesos int8 | 11,2 |
| Features da frase em um único buffer (antes: um vetor por token) | 13,7 |
| `ModelData::transition` inline | 14,8 |
| Prefetch das linhas de peso | 13,8 (**descartado**) |
| Buffers reaproveitados entre linhas | 16,5 |
| Viterbi sobre logits (a normalização é constante por token) e softmax só nos tokens de entidade | 22,4 |
| Features de léxico e de tratamento | 18,0 |
| Chave de léxico sem segunda passada para palavras ASCII e filtro de bits | **20,3** |

O treino leva cerca de 1,5 s (60 mil frases, 6 épocas).

**Um bug que a ablação pegou:** ao reaproveitar buffers, uma versão lia o hash da palavra antes de atribuí-lo e usava o valor da frase anterior. O F1 de nome caiu para 0,62, e a comparação entre sementes acusou o erro na hora.

## Detecção por padrões e restauração

- **Refatoração e desempenho:** separar os detectores em classes (SOLID) deixou o código cerca de 30% mais lento. A vazão voltou a superar a original com dois ajustes: pular palavras inteiras que não podem conter um identificador e resolver sobreposições por grupo.
- **Restauração tolerante** (`restore` em 64 MB sem tokens): 751 MB/s com a forma exata; 360 MB/s na primeira versão tolerante; **421 MB/s** depois de pular a palavra inteira quando ela não começa um token.

## Benchmark contra o Presidio

- O conjunto tem frases do vocabulário de teste com identificadores válidos e chamarizes inválidos (protocolos de 11 dígitos com dígito verificador errado e códigos de barras sem Luhn). Os dígitos verificadores do gabarito são calculados no gerador, sem usar os validadores do Sentinela.
- O Presidio 2.2.366 não tem reconhecedores brasileiros (CPF, CNPJ, CEP ou placa). Ele foi configurado com spaCy `pt_core_news_lg` e os reconhecedores de e-mail, cartão, telefone (região BR) e entidades do spaCy.
- **O Presidio ganha em nome** no casamento exato (0,85 contra 0,81). Por sobreposição, o Sentinela fica com 0,94 e o Presidio com 0,87: parte da diferença é convenção de limites.
- **Erros do Sentinela encontrados:**
  - placas e CNPJs alfanuméricos em minúsculas (`abc-6420`, `32.gjg.z55/0001-55`) não são detectados. O CNPJ foi corrigido depois: em minúsculas, é aceito quando formatado, porque sem pontuação um login como `mariasouza1985` passaria no dígito verificador cerca de 1 vez em 100;
  - protocolos de 11 dígitos que começam com DDD válido seguido de 9 são marcados como celular, uma ambiguidade real do dado.

## Mapa cifrado

- Testado com os vetores do NIST para AES-256-GCM (com e sem AAD) e o vetor da RFC 7914 para o scrypt.
- Um byte alterado em cada região do arquivo (versão, parâmetros, salt, nonce, texto cifrado e tag) faz a abertura falhar, e uma senha errada falha sem nenhuma saída.
- Os parâmetros do scrypt lidos do arquivo são validados antes da derivação, para que um mapa malicioso não peça gigabytes de memória.
- O `file(READ ... LIMIT 8)` do CMake devolve bytes a mais em arquivo binário; o teste ponta a ponta compara o cabeçalho em hexadecimal.

## Proxy HTTP

- **Latência:** cerca de 4 ms a mais por requisição de 10 KB, com o modelo de nomes e o salto HTTP extra (meta: 5 ms).
- **Streaming:** tokens partidos em 2 e 3 eventos SSE são restaurados. O teste de unidade do `StreamRestorer` corta o texto em todas as posições possíveis e compara com a restauração do texto inteiro.
- **SDKs oficiais:** `anthropic` 2.17 e `openai` 3.65 funcionam com a `base_url` no proxy, com e sem streaming (verificado com um provedor falso).
- **TLS:** verificado contra `api.anthropic.com` (401 com chave falsa); um certificado autoassinado é recusado com 502.
- **Concorrência:** os testes passam com ThreadSanitizer, sem avisos em 3 execuções.
- **Um erro de API que virou erro de compilação:** testes guardavam `string_view` de documentos JSON temporários, o que gerava lixo na comparação e use-after-free no ASan. `json::Value::find` e `string_at` passaram a ser proibidos em temporários (`&& = delete`).
