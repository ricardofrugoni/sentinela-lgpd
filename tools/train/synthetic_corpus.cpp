#include "synthetic_corpus.hpp"

#include <random>
#include <string>
#include <string_view>

#include "utf8.hpp"

namespace sentinela::training {
namespace {

using Words = std::vector<std::string_view>;

struct Vocabulary {
    Words first_names;
    Words surnames;
    Words street_names;
    Words templates;
    double synthetic_name_rate;
};

const Vocabulary kTrain{
    {"Maria",  "Ana",    "Francisca", "Antônia", "Adriana", "Juliana", "Márcia",  "Fernanda", "Patrícia", "Aline",
     "Sandra", "Camila", "Amanda",    "Bruna",   "Jéssica", "Letícia", "Júlia",   "Luciana",  "Vanessa",  "Mariana",
     "José",   "João",   "Antônio",   "Francisco", "Carlos", "Paulo",  "Pedro",   "Lucas",    "Luiz",     "Marcos",
     "Luís",   "Gabriel", "Rafael",   "Daniel",  "Marcelo", "Bruno",   "Eduardo", "Felipe",   "Raimundo", "Rodrigo"},
    {"Silva",   "Santos",  "Oliveira", "Souza",  "Rodrigues", "Ferreira", "Alves",      "Pereira", "Lima",
     "Gomes",   "Costa",   "Ribeiro",  "Martins", "Carvalho", "Almeida",  "Lopes",      "Soares",  "Fernandes",
     "Vieira",  "Barbosa", "Rocha",    "Dias",   "Nascimento", "Andrade", "Moreira",    "Nunes",   "Marques",
     "Machado", "Mendes",  "Freitas"},
    {"das Laranjeiras", "Sete de Setembro", "Barão de Mesquita", "Presidente Vargas", "Atlântica",
     "Brasil",          "do Ouvidor",       "Voluntários da Pátria", "Conde de Bonfim", "Paulista",
     "das Flores",      "XV de Novembro",   "Getúlio Vargas",    "Tiradentes",        "Dom Pedro II",
     "São João",        "das Américas",     "Nossa Senhora de Copacabana", "Visconde de Pirajá",
     "Marquês de São Vicente"},
    {"Bom dia, meu nome é {NOME} e gostaria de um orçamento.",
     "Olá, aqui é {NOME}, cliente desde 2019.",
     "{NOME} pediu para retornar a ligação amanhã.",
     "Falei com {NOME} sobre o {PLANO}.",
     "Pode entregar na {END}, {CIDADE}?",
     "O endereço de cobrança é {END}.",
     "Moro na {END}, perto do metrô.",
     "Cliente {NOME} mudou para {END}.",
     "Atendente: Obrigado, {NOME}! Já registrei.",
     "Encaminhar o boleto para {NOME}, que mora na {END}.",
     "Sou {NOME}, da {EMPRESA}.",
     "A {EMPRESA} confirmou a reunião de {DIA} em {CIDADE}.",
     "Bom dia! Quero cancelar o {PLANO}.",
     "Sr. {NOME} solicitou a segunda via.",
     "Responsável: {NOME}",
     "Entrega agendada para {DIA} na {END}.",
     "Oi {NOME}, tudo bem? Seu pedido saiu para entrega.",
     "O pagamento foi feito pelo {EMPRESA} em {CIDADE}.",
     "Nome completo: {NOME}. Endereço: {END}.",
     "{NOME} e {NOME} vão assinar o contrato.",
     "Cliente: Bom dia! Tudo certo com o {PLANO}?",
     "A filial de {CIDADE} fica na {END}.",
     "Quem assina é a Sra. {NOME}.",
     "Vou passar na {EMPRESA} na {DIA} de manhã.",
     "Caro {NOME}, seu cadastro foi aprovado.",
     "O Dr. {NOME} confirmou a consulta de {DIA}.",
     "Cobrança enviada para {END} em nome de {NOME}.",
     "Bom dia {NOME}, o técnico vai até a {END} hoje.",
     "{NOME} (gerente) aprovou o desconto.",
     "Endereço novo: {END}",
     "Vendedor responsável: {NOME}, unidade {CIDADE}.",
     "Meu CPF é {CPF} e o telefone {TELEFONE}.",
     "Segue a chave PIX: {EMAIL}",
     "O valor ficou {VALOR}, com vencimento em {DATA}.",
     "Protocolo {PROTOCOLO} aberto às {HORA}.",
     "Pode me passar o {SIGLA} do responsável?",
     "Obs: cliente pediu retorno depois das {HORA}.",
     "Assunto: segunda via da fatura de {DATA}.",
     "Confirmo o {SIGLA} {CPF} e envio o contrato para {EMAIL}.",
     "Pagamento de {VALOR} aprovado no cartão final 4821.",
     "Pedido nº {PROTOCOLO} entregue em {DATA}.",
     "Meu nome é {NOME}, CPF {CPF}.",
     "Entregar na {END}, CEP {CEP}.",
     "Ligar para {NOME} no {TELEFONE} depois das {HORA}.",
     "todos os dados foram conferidos e o cadastro está ok.",
     "Fatura: {VALOR}. Status: pago.",
     "Aqui é a {NOME}, tudo bem?",
     "Falo com {NOME}?",
     "Por favor, chame o {NOME} no balcão.",
     "Atenciosamente, {NOME}",
     "Abraço, {NOME}.",
     "Combinado, {NOME}. Até amanhã!",
     "A cliente {NOME} reclamou do atraso.",
     "Assinado: {NOME}",
     "Para: {NOME}",
     "Encaminho para {NOME} do financeiro.",
     "Quem pode ajudar é o {NOME}.",
     "Bom dia, {NOME}! Seu {SIGLA} foi validado."},
    0.4,
};

const Vocabulary kTest{
    {"Gabriela", "Larissa", "Beatriz", "Raquel", "Simone", "Débora", "Tatiane", "Renata", "Cláudia", "Viviane",
     "Thiago",   "Matheus", "André",   "Fábio",  "Gustavo", "Leonardo", "Ricardo", "Sérgio", "Vinícius", "Otávio"},
    {"Cardoso", "Ramos",  "Gonçalves", "Santana", "Teixeira",   "Moura",  "Batista", "Correia",
     "Cavalcanti", "Duarte", "Monteiro", "Pinto",  "Campos",    "Azevedo", "Brandão"},
    {"Rio Branco", "Santos Dumont", "Pinheiro Machado", "Haddock Lobo", "Augusta", "Jardim Botânico", "Ipiranga",
     "Afonso Pena", "Borges de Medeiros", "Duque de Caxias"},
    {"Boa tarde, quem fala é {NOME}.",
     "Pode mandar para {END}?",
     "Eu me chamo {NOME} e moro em {CIDADE}.",
     "A Dra. {NOME} vai atender {DIA}.",
     "Favor enviar o kit para a {END}, {CIDADE}.",
     "Contato: {NOME} ({EMPRESA}).",
     "Liguei para {NOME} mas ninguém atendeu.",
     "Na {END} o portão é azul.",
     "Prezado {NOME}, segue o contrato do {PLANO}.",
     "A loja da {EMPRESA} em {CIDADE} fecha {DIA}.",
     "Titular: {NOME} - endereço {END}",
     "Obrigada pelo retorno, {NOME}!",
     "Número do pedido: {PROTOCOLO}, total {VALOR}.",
     "Me passa seu {SIGLA}? O meu é {CPF}.",
     "{NOME}, seu boleto de {VALOR} vence {DATA}.",
     "Entrega na {END}, CEP {CEP}, às {HORA}.",
     "Contato do responsável: {TELEFONE} ou {EMAIL}."},
    0.0,
};

const Words kStreetTypes = {"Rua", "R.", "Avenida", "Av.", "Travessa", "Alameda", "Estrada", "Praça", "Rodovia",
                            "Largo"};
const Words kSurnameConnectors = {"da", "de", "dos", "das"};
const Words kCities = {"Rio de Janeiro", "São Paulo", "Niterói", "Belo Horizonte", "Curitiba",
                       "Salvador",       "Recife",    "Porto Alegre", "Brasília",   "Campinas"};
const Words kCompanies = {"Nubank", "Itaú", "Bradesco", "Magazine Luiza", "Mercado Livre", "Petrobras", "Vivo",
                          "Claro"};
const Words kDays = {"Segunda", "Terça", "Quarta", "Quinta", "Sexta-feira", "Sábado", "Domingo"};
const Words kPlans = {"Plano Empresarial", "Plano Premium", "Plano Família", "Pacote Básico"};
const Words kAcronyms = {"CPF", "CNPJ", "RG", "CEP", "PIX", "CNH", "NF", "boleto"};
const Words kSpeakers = {"Cliente", "Atendente", "Suporte", "Financeiro"};
const Words kEmailDomains = {"gmail.com", "empresa.com.br", "exemplo.com", "hotmail.com"};

const Words kSyllables = {"ma", "ri", "lu", "ca", "na", "ro", "ber", "to", "di", "go", "fer", "nan", "da", "pa",
                          "tri", "ci", "an", "ga", "bri", "le", "ti", "vi", "va", "ne", "sa", "jo", "el", "mi",
                          "ra", "li", "val", "dir", "cle", "son", "lo", "ze", "te", "rei", "mo", "be"};
const Words kFirstNameEndings = {"a", "o", "ana", "ino", "son", "el", "ice", "valdo", "ane", "ilda"};
const Words kSurnameEndings = {"es", "eira", "ado", "ana", "ino", "ais", "oso", "ares", "elo", "ias"};

constexpr double kLowercaseEntity = 0.06;
constexpr double kUppercaseEntity = 0.04;
constexpr double kLowercaseSentence = 0.05;
constexpr double kSpeakerPrefix = 0.5;
constexpr double kSecondFirstName = 0.15;
constexpr double kSurnameConnector = 0.15;
constexpr double kSecondSentence = 0.35;
constexpr int kMaxHouseNumber = 2999;

class ExampleBuilder {
public:
    void append(std::string_view text) { example_.text += text; }

    void append_entity(EntityType type, const std::string& text) {
        const std::size_t begin = example_.text.size();
        example_.text += text;
        example_.entities.push_back({type, begin, example_.text.size(), 1.0f});
    }

    ner::Example take() { return std::move(example_); }

private:
    ner::Example example_;
};

class Generator {
public:
    Generator(const Vocabulary& vocabulary, std::uint64_t seed) : vocabulary_(vocabulary), random_(seed) {}

    ner::Example next() {
        ExampleBuilder builder;
        if (chance(kSpeakerPrefix)) builder.append(speaker_prefix());
        fill(pick(vocabulary_.templates), builder);
        if (chance(kSecondSentence)) {
            builder.append(" ");
            fill(pick(vocabulary_.templates), builder);
        }
        ner::Example example = builder.take();
        // Mantém os offsets: a troca de caixa do Latin-1 preserva o tamanho em bytes.
        if (chance(kLowercaseSentence)) example.text = utf8::to_lower(example.text);
        return example;
    }

private:
    std::string_view pick(const Words& words) {
        std::uniform_int_distribution<std::size_t> index(0, words.size() - 1);
        return words[index(random_)];
    }

    bool chance(double probability) { return std::bernoulli_distribution(probability)(random_); }

    int number(int min, int max) { return std::uniform_int_distribution<int>(min, max)(random_); }

    std::string digits(std::size_t count) {
        std::string out;
        for (std::size_t k = 0; k < count; ++k) out.push_back(static_cast<char>('0' + number(0, 9)));
        return out;
    }

    std::string two_digits(int value) { return (value < 10 ? "0" : "") + std::to_string(value); }

    std::string speaker_prefix() {
        return "[" + two_digits(number(7, 22)) + ":" + two_digits(number(0, 59)) + "] " + std::string(pick(kSpeakers)) +
               ": ";
    }

    std::string cpf() {
        const std::string d = digits(11);
        if (chance(0.5)) return d;
        return d.substr(0, 3) + "." + d.substr(3, 3) + "." + d.substr(6, 3) + "-" + d.substr(9);
    }

    std::string phone() { return "(" + two_digits(number(11, 99)) + ") 9" + digits(4) + "-" + digits(4); }

    std::string email() {
        std::string user = utf8::to_lower(invented_word(kFirstNameEndings));
        return user + "." + utf8::to_lower(invented_word(kSurnameEndings)) + "@" + std::string(pick(kEmailDomains));
    }

    std::string money() { return "R$ " + std::to_string(number(10, 9999)) + "," + two_digits(number(0, 99)); }
    std::string date() { return two_digits(number(1, 28)) + "/" + two_digits(number(1, 12)) + "/2025"; }
    std::string time_of_day() { return std::to_string(number(8, 20)) + (chance(0.5) ? "h" : ":") + two_digits(number(0, 59)); }
    std::string cep() { return digits(5) + "-" + digits(3); }

    std::string with_random_casing(std::string text) {
        if (chance(kLowercaseEntity)) return utf8::to_lower(text);
        if (chance(kUppercaseEntity)) return utf8::to_upper(text);
        return text;
    }

    // Nomes inventados por sílabas obrigam o modelo a aprender contexto e formato, não uma lista de nomes.
    std::string invented_word(const Words& endings) {
        std::string word;
        const int syllables = std::uniform_int_distribution<int>(1, 2)(random_);
        for (int k = 0; k < syllables; ++k) word += pick(kSyllables);
        word += pick(endings);
        word[0] = ascii::to_upper(word[0]);
        return word;
    }

    std::string first_name() {
        if (chance(vocabulary_.synthetic_name_rate)) return invented_word(kFirstNameEndings);
        return std::string(pick(vocabulary_.first_names));
    }

    std::string surname() {
        if (chance(vocabulary_.synthetic_name_rate)) return invented_word(kSurnameEndings);
        return std::string(pick(vocabulary_.surnames));
    }

    std::string full_name() {
        std::string name = first_name();
        if (chance(kSecondFirstName)) name += " " + first_name();
        const int surnames = std::discrete_distribution<int>({20, 55, 25})(random_);
        for (int k = 0; k < surnames; ++k) {
            if (chance(kSurnameConnector)) name += " " + std::string(pick(kSurnameConnectors));
            name += " " + surname();
        }
        return name;
    }

    std::string person() { return with_random_casing(full_name()); }

    std::string street_name() {
        if (chance(vocabulary_.synthetic_name_rate)) return first_name() + " " + surname();
        return std::string(pick(vocabulary_.street_names));
    }

    std::string house_number() {
        const std::string number = std::to_string(std::uniform_int_distribution<int>(1, kMaxHouseNumber)(random_));
        switch (std::uniform_int_distribution<int>(0, 3)(random_)) {
            case 0: return ", " + number;
            case 1: return " " + number;
            case 2: return ", nº " + number;
            default: return "";
        }
    }

    std::string address() {
        std::string street = std::string(pick(kStreetTypes)) + " " + street_name();
        return with_random_casing(street + house_number());
    }

    void fill_slot(std::string_view slot, ExampleBuilder& builder) {
        if (slot == "NOME") return builder.append_entity(EntityType::Person, person());
        if (slot == "END") return builder.append_entity(EntityType::Address, address());
        if (slot == "CIDADE") return builder.append(pick(kCities));
        if (slot == "EMPRESA") return builder.append(pick(kCompanies));
        if (slot == "DIA") return builder.append(pick(kDays));
        if (slot == "PLANO") return builder.append(pick(kPlans));
        if (slot == "SIGLA") return builder.append(pick(kAcronyms));
        if (slot == "CPF") return builder.append(cpf());
        if (slot == "TELEFONE") return builder.append(phone());
        if (slot == "EMAIL") return builder.append(email());
        if (slot == "VALOR") return builder.append(money());
        if (slot == "DATA") return builder.append(date());
        if (slot == "HORA") return builder.append(time_of_day());
        if (slot == "PROTOCOLO") return builder.append(digits(static_cast<std::size_t>(number(6, 10))));
        if (slot == "CEP") return builder.append(cep());
    }

    void fill(std::string_view text, ExampleBuilder& builder) {
        std::size_t cursor = 0;
        for (std::size_t open = text.find('{'); open != std::string_view::npos; open = text.find('{', cursor)) {
            const std::size_t close = text.find('}', open);
            builder.append(text.substr(cursor, open - cursor));
            fill_slot(text.substr(open + 1, close - open - 1), builder);
            cursor = close + 1;
        }
        builder.append(text.substr(cursor));
    }

    const Vocabulary& vocabulary_;
    std::mt19937_64 random_;
};

}  // namespace

std::vector<ner::Example> generate_corpus(Split split, std::size_t count, std::uint64_t seed) {
    Generator generator(split == Split::Train ? kTrain : kTest, seed);
    std::vector<ner::Example> corpus;
    corpus.reserve(count);
    for (std::size_t i = 0; i < count; ++i) corpus.push_back(generator.next());
    return corpus;
}

}  // namespace sentinela::training
