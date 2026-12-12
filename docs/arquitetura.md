# Arquitetura

## Mapa do código

```
include/sentinela/        API pública
  types.hpp               EntityType, Match, kPatternEntityTypes, kModelEntityTypes, requires_model()
  detector.hpp            interface Detector + make_detector / make_detectors
  scanner.hpp             ScanOptions, Scanner: executa detectores e resolve sobreposições
  vault.hpp               Vault: token <-> valor original, to_json / from_json
  map_cipher.hpp          MapCipher (seal/open), is_sealed_map, make_map_cipher, secure_wipe
  stream_restorer.hpp     StreamRestorer: restore de texto que chega em pedaços
  json.hpp                escape, parse_string_object e o DOM json::Value (parse / serialize)
  redactor.hpp            Replacement (TokenReplacement, MaskReplacement, LabelReplacement), redact()
  masking.hpp             máscaras que preservam formato
  validators.hpp          CPF, CNPJ (alfanumérico), Luhn
  ner/                    tokenizer, Model, train(), Example, evaluate(), NerDetector
src/
  detectors/              shape (CPF, CNPJ, CEP, placa), email, phone, credit_card, boundaries, factory
  ner/                    labels (BIO), features, model_data (pesos), decoder (Viterbi), trainer
  crypto/                 alvo sentinela_crypto, fora do núcleo: primitivas OpenSSL e OpenSslMapCipher
  map_format.cpp          detecção do cabeçalho SNTLMAP1 e apagamento seguro (no núcleo)
  utf8.hpp, ascii.hpp     utilitários sem locale
apps/sentinela/           CLI: cli_options, commands, scan_report, file_io, password, map_store, main
apps/sentinela-proxy/     proxy: proxy_options, proxy_server, api_dialect, sse, session_store, audit_log, upstream
third_party/cpp-httplib/  httplib.h v0.69.0 (MIT), só no proxy
tools/train/              sentinela-train e o gerador de corpus sintético
tests/                    harness próprio (testing.hpp), testes unitários e ponta a ponta (*.cmake)
examples/                 conversa_whatsapp.txt (dados sintéticos)
```

## Fluxo de dados

```
texto
  │
  ├─► Detectors de padrão (um por tipo) ──┐
  │                                        ├─► candidatos ─► filtro de confiança ─► resolve_overlaps ─► Matches
  └─► NerDetector (se --model) ───────────┘
                                                                                                    │
Matches + Replacement ─► redact() ─► texto anonimizado            Vault ◄── TokenReplacement ◄──────┘
                                                                    │
resposta do LLM ─► Vault::restore() ─► resposta com dados originais ◄┘
```

## Componentes

### Detectores de padrão

- `ShapeDetector` descreve formatos numa linguagem de formas: `d` é dígito, `L` letra maiúscula, `X` dígito ou maiúscula. Exemplos: CPF `ddd.ddd.ddd-dd`, CNPJ `XX.XXX.XXX/XXXX-dd`.
- Regras de fronteira (`left_boundary`, `right_boundary`) evitam achar um CPF no meio de um número maior. `next_candidate_start` pula palavras inteiras que não podem conter um identificador.
- Confiança:

  | Caso | Confiança |
  |---|---|
  | Dígito verificador válido | 0,99 |
  | Formatado com verificador inválido | 0,6 |
  | CEP | 0,7 |
  | Placa (conforme o formato) | 0,55 a 0,65 |

  Uma sequência solta de dígitos com verificador inválido é descartada.
- Telefone: valida o DDD pela tabela da Anatel e distingue celular de fixo. Cartão: valida Luhn, bandeira e agrupamento.

### Scanner

1. Roda todos os detectores injetados.
2. Descarta candidatos abaixo de `min_confidence` (padrão 0,5) **antes** de resolver sobreposições, para que um descartado não esconda um válido.
3. Agrupa candidatos sobrepostos e escolhe por prioridade:
   1. detector determinístico vence o modelo;
   2. depois, o trecho mais longo;
   3. depois, a maior confiança.

### Vault e substituição

- Mesmo valor recebe o mesmo token. A chave de identidade ignora formatação e caixa, com suporte a acentos Latin-1, então `529.982.247-25` e `52998224725` viram o mesmo `[CPF_1]`.
- O mapa é JSON gravado com permissão `600`, de forma atômica (`mkstemp` + `fsync` + `rename`). Ao reabrir, a numeração continua de onde parou (vários turnos de conversa).
- Máscaras:

  | Tipo | Máscara |
  |---|---|
  | CPF | mantém os dígitos do meio |
  | Telefone e cartão | mantêm os 4 finais |
  | E-mail | `j***@dominio` |
  | Nome | mantém as iniciais: `J*** d* S****` |
  | Endereço | mantém o tipo de logradouro: `Rua **** ********, ***` |

### Modelo de nomes e endereços (NER)

- **Tokenizador:** palavras UTF-8, com apóstrofo interno, e cada sinal de pontuação vira um token. Guarda offsets em bytes e marca início de linha.
- **Rótulos BIO** (5 classes): `O`, `B-NOME`, `I-NOME`, `B-END`, `I-END`.
- **Features** com hashing FNV-1a em 2^18 posições:

  | Grupo | Features |
  |---|---|
  | Identidade (podem ser escondidas no treino) | palavra, prefixos e sufixos de 1 a 3, bigramas com vizinhos |
  | Léxico | formato, capitalização, dígitos, pontuação, início de frase, tamanho da sequência de palavras capitalizadas antes e depois (com os conectores da/de/do/dos/das), distância até o último tipo de logradouro na oração |
  | Contexto | palavras e formatos a ±1 e ±2, trigramas de capitalização |

  "Av." e "Dra." não encerram a frase.
- **Classificador:** regressão logística multinomial treinada por SGD, com taxa `lr/(1+época)` e dropout de identidade de 50%.
- **Decodificação:** Viterbi com log-probabilidades de transição (suavização de Laplace). Transições que violam o BIO são proibidas. A confiança de uma entidade é a média da confiança dos seus tokens.
- **Formato do arquivo:** binário `SNTLNER2`, little-endian (pesos float32 ou int8 com escala por rótulo, mais o léxico de prenomes), com `hash_bits` validado entre 10 e 24 antes de alocar memória. `SNTLNER1` continua sendo lido.
- **Predição:** linha a linha, com offsets preservados.

### Mapa cifrado

- Formato `SNTLMAP1` (little-endian):

  | Campo | Bytes |
  |---|---|
  | magic `SNTLMAP1` | 8 |
  | versão (1) | 1 |
  | KDF (1 = scrypt) | 1 |
  | parâmetros do scrypt: log2 N, r, p (u32 cada) | 12 |
  | salt | 16 |
  | nonce | 12 |
  | JSON cifrado com AES-256-GCM | n |
  | tag | 16 |

  O cabeçalho inteiro (50 bytes) é o AAD do GCM: alterar versão, parâmetros, salt ou nonce invalida a tag.
- Parâmetros lidos do arquivo são limitados (log2 N entre 10 e 22, r ≤ 32, p ≤ 16) antes de derivar a chave, para que um arquivo malicioso não esgote a memória.
- Senha errada e arquivo adulterado dão o mesmo erro (`senha incorreta ou mapa corrompido`), sem saída parcial.
- `MapStore` (CLI) detecta o formato pelo cabeçalho. Cifra sempre que houver senha, e um mapa lido cifrado continua cifrado. A senha vem de `--password-file`, de `SENTINELA_MAP_PASSWORD` ou de `/dev/tty` sem eco, nesta ordem; nunca de um argumento.

### Proxy HTTP (`sentinela-proxy`)

```
cliente ─► httplib::Server ─► ApiDialect::anonymize_request ─► Upstream (httplib::Client, TLS) ─► provedor
                                  │  (Vault da sessão, sob lock)                                     │
                                  └─► cópia do Vault ─► restore_response / StreamRestoration ◄────────┘
```

- `ApiDialect` sabe quais campos do JSON são texto livre. `AnthropicDialect` cobre `system`, `messages[].content` (string, blocos `text` e `tool_result`) e as respostas `content[].text`. `OpenAiDialect` cobre `messages[].content` (string ou partes `text`) e `choices[].message.content`. Um provedor novo é uma classe nova, sem mexer no servidor.
- Blocos `thinking` não são tocados nem na ida nem na volta: são assinados pelo provedor, e o cliente os reenvia na conversa.
- Streaming: `UpstreamStream` faz a requisição numa thread própria, para que status e cabeçalhos do provedor cheguem ao cliente antes do corpo. `SseParser` remonta eventos partidos entre pacotes, e a `StreamRestoration` do dialeto passa o texto de cada bloco (Anthropic) ou escolha (OpenAI) por um `StreamRestorer`. O texto retido sai num delta extra antes de `content_block_stop`, junto do `finish_reason` ou antes do `[DONE]`.
- `StreamRestorer` só corta o texto depois de um caractere que não pode fazer parte de um token (fora letras, dígitos, `_`, `-`, `[` e `]`; o espaço vale fora de colchetes abertos). Assim, restaurar os pedaços dá o mesmo resultado que restaurar o texto inteiro, e o teste verifica isso cortando em todas as posições.
- Sessões: `SessionStore` guarda um `Vault` por `x-sentinela-session`, até 1.000 sessões (descarta a mais antiga). A resposta é restaurada com uma cópia do `Vault`, tirada depois da anonimização.
- Cabeçalhos: tudo é repassado, exceto os de conexão (`host`, `content-length`, `accept-encoding`...) e `x-sentinela-session`. Nada de cabeçalho ou corpo vai para log.
- Rotas literais: o httplib só usa `std::regex` em rotas com metacaracteres, e as do proxy não têm.

### CLI

- Tratamento de opções:
  - `--model` sem `--types` ativa todos os tipos, inclusive nome e endereço;
  - `--types nome` sem `--model` é erro (código 2).
- Códigos de saída: 0 sucesso, 1 dados encontrados (`scan --check`), 2 erro.

## Decisões de projeto

| # | Decisão | Motivo |
|---|---|---|
| D1 | Scanners manuais, sem `std::regex` | ~60 MB/s, validação de dígitos durante a varredura, sem retrocesso exponencial |
| D2 | Núcleo sem dependências | auditoria fácil e compila em qualquer lugar; JSON e harness de teste são próprios |
| D3 | Relatório nunca mostra o dado | o `scan` pode ir para logs e tickets sem virar um vazamento |
| D4 | CNPJ alfanumérico desde o início | IN RFB 2.229/2024 (valor do caractere = ASCII − 48); diferencial em relação às ferramentas existentes |
| D5 | Determinístico prevalece sobre o modelo | o modelo marcava sequências de CPF como endereço; validação matemática é mais confiável que estatística |
| D6 | NER linear + Viterbi, não rede neural | treina em ~2 s, roda em CPU com 23 MB, totalmente explicável; suficiente para endereço (F1 0,93) |
| D7 | Corpus sintético com divisão disjunta | não há corpus brasileiro de conversas anotado e livre; a divisão mede generalização, não memorização |
| D8 | Modelo treinado no build (`SENTINELA_TRAIN_MODEL`) | não versionar binários; o build é reprodutível e determinístico |
| D9 | OpenSSL 3 obrigatório para os programas, fora do núcleo, atrás de `MapCipher` | criptografia não se escreve à mão; o núcleo segue sem dependências; um só build, sempre com mapa cifrado e proxy, porque um build sem criptografia gravaria mapas em texto claro sem que ninguém percebesse |
| D10 | scrypt (N = 2¹⁶, r = 8, p = 1) em vez de PBKDF2 | resistente a GPU por exigir 64 MiB por tentativa; disponível no OpenSSL 3 sem outra biblioteca |
| D11 | Proxy como binário separado, com cpp-httplib vendorizado | a CLI segue sem dependências; um único header MIT, fixado numa versão e atualizado de forma explícita |
| D12 | DOM JSON próprio em vez de uma biblioteca | mantém o núcleo sem dependências; preserva ordem das chaves e o texto dos números, para o provedor receber o mesmo JSON com só o texto trocado |
| D13 | Rotas sem suporte dão 404 em vez de repasse | repassar uma rota desconhecida enviaria dados sem anonimizar |

## Desempenho medido

Medido em 2026-12-06 pelo benchmark (`bench/`), Release, um núcleo, `redact` de 32 MB.

| Cenário | Vazão | Memória |
|---|---|---|
| Só detectores de padrão | ~45 MB/s | 22 MB |
| Padrões + modelo | ~15 MB/s | 24 MB |
| Treino (60 mil frases, 6 épocas) | ~1,5 s | — |
| scrypt por abertura do mapa | ~0,1 a 0,2 s | 64 MiB |
| Build Debug + ASan com treino | ~51 s | — |
