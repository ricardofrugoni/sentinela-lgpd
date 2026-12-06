from metrics import char_to_byte_offsets, evaluate


def test_casamento_exato_e_por_sobreposicao():
    gold = [[("NOME", 0, 10), ("CPF", 20, 34)], [("EMAIL", 5, 15)]]
    predicted = [[("NOME", 0, 6), ("CPF", 20, 34), ("CPF", 40, 51)], []]
    result = evaluate(gold, predicted, {"NOME", "CPF", "EMAIL"})

    assert result.exact["CPF"].true_positives == 1
    assert result.exact["CPF"].false_positives == 1
    assert result.exact["NOME"].true_positives == 0
    assert result.exact["NOME"].false_positives == 1
    assert result.exact["NOME"].false_negatives == 1
    assert result.overlap["NOME"].true_positives == 1
    assert result.exact["EMAIL"].recall == 0.0


def test_tipos_fora_do_conjunto_sao_ignorados():
    result = evaluate([[("PLACA", 0, 7)]], [[("PLACA", 0, 7), ("NOME", 8, 12)]], {"NOME"})
    assert "PLACA" not in result.exact
    assert result.exact["NOME"].false_positives == 1


def test_sobreposicao_conta_cada_gabarito_uma_vez():
    result = evaluate([[("NOME", 0, 10)]], [[("NOME", 0, 4), ("NOME", 5, 10)]], {"NOME"})
    assert result.overlap["NOME"].true_positives == 1
    assert result.overlap["NOME"].false_positives == 1


def test_offsets_em_bytes_com_acentos():
    assert char_to_byte_offsets("Olá, é") == [0, 1, 2, 4, 5, 6, 8]
