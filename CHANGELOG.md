# Changelog

## 0.3.0 (2026-12-11)

- **OpenSSL 3 obrigatório.** Existe um só build, sempre com o mapa cifrado e o `sentinela-proxy`. Sem o OpenSSL, a configuração do CMake para e diz o que instalar; antes, o build seguia sem criptografia e gravava o mapa em texto claro sem avisar. A biblioteca de detecção continua sem dependências.
- **Mudança de build:** saem as opções `SENTINELA_CRYPTO` e `SENTINELA_PROXY`. Quem compilava com `-DSENTINELA_CRYPTO=OFF` ou `-DSENTINELA_PROXY=OFF` precisa instalar o OpenSSL 3 e tirar a opção.
- Gravar o mapa sem senha sempre gera o aviso de texto claro no stderr.
- **Pacote da release sem versão no nome** (`sentinela-linux-x86_64.tar.gz`), para o link `releases/latest/download/...` valer para qualquer versão. A versão continua no título da release e em `sentinela --version`.
- README: atalhos para desenvolvedores abaixo dos selos e comandos para baixar, conferir e rodar o binário.

### Binários

`sentinela-linux-x86_64.tar.gz` traz `sentinela`, `sentinela-proxy` e o modelo treinado `sentinela-ner.bin`. Requer Linux x86_64 com glibc 2.39 ou mais nova (Ubuntu 24.04+, Debian 13+) e OpenSSL 3 (`libssl3`).

```console
$ curl -LO https://github.com/ricardofrugoni/sentinela-lgpd/releases/latest/download/sentinela-linux-x86_64.tar.gz
$ curl -LO https://github.com/ricardofrugoni/sentinela-lgpd/releases/latest/download/SHA256SUMS
$ sha256sum -c --ignore-missing SHA256SUMS
$ tar -xzf sentinela-linux-x86_64.tar.gz && cd sentinela-linux-x86_64
$ echo "CPF 529.982.247-25, falar com Helena Prado" | ./sentinela redact --model sentinela-ner.bin --map mapa.json
```

## 0.2.1 (2026-12-08)

- **CNPJ alfanumérico em minúsculas** (`12.abc.345/01de-35`) passa a ser detectado quando escrito com a pontuação. Sem pontuação, continua exigindo maiúsculas, para não confundir logins como `mariasouza1985`.
- `restore` recusa `--types` e `--min-confidence`, que antes eram aceitas e ignoradas em silêncio.
- README reorganizado: uma apresentação em linguagem simples, com uma animação de como funciona o cofre, antes da parte técnica.
- Imagens da documentação refeitas em SVG, com tema claro e escuro e a fonte Atkinson Hyperlegible: animação do cofre, terminal animado, diagrama do fluxo e gráficos do benchmark.
- Aviso de copyright preenchido no `LICENSE`, no lugar do apêndice genérico de instruções da Apache-2.0.

### Binários

`sentinela-0.2.1-linux-x86_64.tar.gz` traz `sentinela`, `sentinela-proxy` e o modelo treinado `sentinela-ner.bin`. Requer Linux x86_64 com glibc 2.39 ou mais nova (Ubuntu 24.04+, Debian 13+) e OpenSSL 3 (`libssl3`).

```console
$ tar -xzf sentinela-0.2.1-linux-x86_64.tar.gz && cd sentinela-0.2.1-linux-x86_64
$ echo "CPF 529.982.247-25, falar com Helena Prado" | ./sentinela redact --model sentinela-ner.bin --map mapa.json
```

## 0.2.0 (2026-12-06)

- **Proxy HTTP (`sentinela-proxy`)** compatível com as APIs da Anthropic (Messages) e da OpenAI (Chat Completions), com e sem streaming: basta trocar a `base_url` do SDK. Os tokens são restaurados mesmo quando chegam partidos entre eventos SSE.
- **Mapa cifrado** com AES-256-GCM e chave derivada da senha por scrypt; `sentinela map encrypt|decrypt`.
- **Restauração tolerante** a tokens reescritos pelo LLM (`CPF_1`, `[cpf 1]`, `[ CPF_1 ]`), com aviso e `restore --strict`.
- **Modelo de nomes** com F1 0,81 no teste disjunto (era 0,57), pesos int8 de 1,3 MB e inferência cerca de 3 vezes mais rápida.
- **Benchmark reproduzível** contra o Microsoft Presidio, com gráficos no README.
- **Licença Apache-2.0** (antes MIT).
- Compila com GCC 15.

### Binários

`sentinela-0.2.0-linux-x86_64.tar.gz` traz `sentinela`, `sentinela-proxy` e o modelo treinado `sentinela-ner.bin`. Requer Linux x86_64 com glibc 2.39 ou mais nova (Ubuntu 24.04+, Debian 13+) e OpenSSL 3 (`libssl3`).

```console
$ tar -xzf sentinela-0.2.0-linux-x86_64.tar.gz && cd sentinela-0.2.0-linux-x86_64
$ echo "CPF 529.982.247-25, falar com Helena Prado" | ./sentinela redact --model sentinela-ner.bin --map mapa.json
```

## 0.1.0 (2026-12-05)

- Detecção com validação de CPF, CNPJ (inclusive alfanumérico), telefone, e-mail, cartão, CEP e placa.
- Modelo próprio de nomes e endereços, treinado e executado em C++.
- CLI com `scan`, `redact` e `restore`, tokens reversíveis e mapa local com permissão 600.
