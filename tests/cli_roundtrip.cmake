# Teste ponta a ponta: redact -> nenhum dado pessoal restante -> restore -> nenhum token restante.
# Uso: cmake -DSENTINELA=<exe> -DINPUT=<file> -DWORK=<dir> -P cli_roundtrip.cmake

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

function(run expected_rc)
  execute_process(COMMAND ${ARGN} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT rc EQUAL expected_rc)
    message(FATAL_ERROR "esperado código ${expected_rc}, obtido ${rc}: ${ARGN}\n${out}${err}")
  endif()
  set(out "${out}" PARENT_SCOPE)
  set(err "${err}" PARENT_SCOPE)
endfunction()

run(0 "${SENTINELA}" redact --map "${WORK}/mapa.json" "${INPUT}")
file(WRITE "${WORK}/anon.txt" "${out}")

# O texto anonimizado não pode conter nada que o scan detecte.
run(0 "${SENTINELA}" scan --check "${WORK}/anon.txt")

run(0 "${SENTINELA}" restore --map "${WORK}/mapa.json" "${WORK}/anon.txt")
if(out MATCHES "\\[[A-Z]+_[0-9]+\\]")
  message(FATAL_ERROR "restore deixou tokens no texto:\n${out}")
endif()
if(NOT out MATCHES "maria\\.souza@exemplo\\.com\\.br")
  message(FATAL_ERROR "restore não recuperou os valores originais:\n${out}")
endif()

# Resposta de LLM que reescreveu os tokens: as variações voltam aos originais.
file(WRITE "${WORK}/resposta.txt" "Enviarei para [ email_1 ] o contrato do cpf_1 e ligarei em Telefone-1.\n")
run(0 "${SENTINELA}" restore --map "${WORK}/mapa.json" "${WORK}/resposta.txt")
if(NOT out MATCHES "para maria\\.souza@exemplo\\.com\\.br o contrato do 529\\.982\\.247-25 e ligarei em \\(21\\) 99876-5432\\.")
  message(FATAL_ERROR "restore não tolerou tokens alterados:\n${out}")
endif()

# Token ausente do mapa: avisa e sai com 0; com --strict, sai com 1.
file(WRITE "${WORK}/desconhecido.txt" "Ligar para [TELEFONE_9].\n")
run(0 "${SENTINELA}" restore --map "${WORK}/mapa.json" "${WORK}/desconhecido.txt")
if(NOT err MATCHES "aviso: 1 token não restaurado: \\[TELEFONE_9\\]")
  message(FATAL_ERROR "restore não avisou o token desconhecido:\n${err}")
endif()
run(1 "${SENTINELA}" restore --strict --map "${WORK}/mapa.json" "${WORK}/desconhecido.txt")
run(2 "${SENTINELA}" scan --strict "${INPUT}")
run(2 "${SENTINELA}" restore --types cpf --map "${WORK}/mapa.json" "${WORK}/desconhecido.txt")
run(2 "${SENTINELA}" restore --min-confidence 0.3 --map "${WORK}/mapa.json" "${WORK}/desconhecido.txt")

# O original precisa reprovar no --check.
run(1 "${SENTINELA}" scan --check "${INPUT}")
