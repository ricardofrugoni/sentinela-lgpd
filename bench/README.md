# Benchmark: Sentinela × Microsoft Presidio

Comparação reproduzível de detecção de dados pessoais brasileiros. Os resultados estão em [`resultados.md`](resultados.md).

## Como rodar

Na raiz do projeto, depois de compilar (o benchmark usa `build/sentinela`, `build/sentinela-train` e o modelo treinado):

```console
$ uvx cmake -S . -B build && uvx cmake --build build -j
$ uv run --project bench bench/run.py
```

A primeira execução baixa o Presidio, o spaCy e o modelo `pt_core_news_lg` (cerca de 550 MB). As versões estão fixadas no `uv.lock`. Para testar as métricas: `uv run --project bench pytest bench`.

## Metodologia

**Conjunto de avaliação.** O `sentinela-train --export-test` gera frases de atendimento com o vocabulário do conjunto de **teste**: nomes, ruas e construções de frase que o modelo do Sentinela nunca viu no treino. Ele acrescenta:

- identificadores estruturados **válidos**: CPF e CNPJ (inclusive alfanumérico) com dígitos verificadores corretos, celulares e fixos com DDD válido, cartões que passam no Luhn, CEPs e placas Mercosul e antigas;
- **chamarizes** que não devem ser marcados: protocolos de 11 dígitos com dígito verificador errado e códigos de barras que não passam no Luhn.

Os dígitos verificadores do gabarito são calculados no próprio gerador, sem usar os validadores do Sentinela, para que um erro neles não contamine o gabarito. Semente fixa: o mesmo comando gera sempre o mesmo conjunto.

**Critério de acerto.** Há duas métricas:

- **exato** (o principal): só conta a entidade com tipo e limites idênticos ao gabarito, o mesmo critério do `ner::evaluate`;
- **sobreposição**: basta o trecho detectado se sobrepor ao do gabarito com o mesmo tipo. Ela existe porque ferramentas diferentes têm convenções de limite diferentes (incluir ou não "Rua", o número da casa, um tratamento como "Sr."), e o casamento exato puniria essas diferenças como erros.

**Mapeamento de tipos** ([`mapping.json`](mapping.json)): `PERSON` → NOME, `LOCATION` → ENDERECO, `EMAIL_ADDRESS` → EMAIL, `PHONE_NUMBER` → TELEFONE, `CREDIT_CARD` → CARTAO.

**Justiça com o Presidio:**

- configuração para português: spaCy `pt_core_news_lg`, reconhecedores de e-mail, cartão, telefone (região BR) e entidades do spaCy, com palavras de contexto em português;
- limite de confiança padrão do Presidio (sem corte);
- tipos que o Presidio não reconhece nativamente aparecem como "não suportado", não como erro dele. Na versão 2.2.366, ele não tem nenhum reconhecedor brasileiro (CPF, CNPJ, CEP ou placa);
- `LOCATION` do spaCy marca cidades, bairros e ruas, enquanto o gabarito só anota endereços. Cidades marcadas contam como falsos positivos de ENDERECO. A métrica por sobreposição ajuda a separar isso de erro de limite.

**Desempenho.** Mediana de 5 execuções após um aquecimento:

- no conjunto de avaliação, com as duas ferramentas sobre o mesmo arquivo. No Sentinela, o tempo inclui iniciar o processo e carregar o modelo; no Presidio, só a análise, com o motor já carregado;
- em um arquivo de 32 MB (o conjunto repetido), com `sentinela redact`, para medir a vazão sustentada.

A memória é o pico de RSS do processo: o `sentinela` em si, e o processo Python inteiro no caso do Presidio.

## Arquivos

| Arquivo | Conteúdo |
|---|---|
| `run.py` | orquestra a geração do conjunto, as execuções e o relatório |
| `metrics.py` | precisão, revocação e F1 por casamento exato e por sobreposição |
| `mapping.json` | mapeamento dos tipos de cada ferramenta |
| `test_metrics.py` | testes das métricas |
| `resultados.md`, `resultados.json` | última execução |
