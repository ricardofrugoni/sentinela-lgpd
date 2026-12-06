# Teste ponta a ponta do modelo: nome e endereço de um texto real somem após o redact.
# Uso: cmake -DSENTINELA=<exe> -DMODEL=<modelo> -DINPUT=<file> -DWORK=<dir> -P cli_ner.cmake

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

function(run expected_rc)
  execute_process(COMMAND ${ARGN} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT rc EQUAL expected_rc)
    message(FATAL_ERROR "esperado código ${expected_rc}, obtido ${rc}: ${ARGN}\n${out}${err}")
  endif()
  set(out "${out}" PARENT_SCOPE)
endfunction()

run(0 "${SENTINELA}" scan --model "${MODEL}" --types nome,endereco "${INPUT}")
if(NOT out MATCHES "NOME" OR NOT out MATCHES "ENDERECO")
  message(FATAL_ERROR "o modelo não encontrou nome e endereço:\n${out}")
endif()

run(0 "${SENTINELA}" redact --model "${MODEL}" --map "${WORK}/mapa.json" "${INPUT}")
if(out MATCHES "Helena Prado" OR out MATCHES "Real Grandeza")
  message(FATAL_ERROR "nome ou endereço continuam no texto anonimizado:\n${out}")
endif()

# O LLM costuma reescrever tokens de nome: "[ NOME_1 ]" e "Nome_1" voltam ao original.
file(WRITE "${WORK}/resposta.txt" "Olá, [ NOME_1 ]! Confirmo o cadastro de Nome_1.\n")
run(0 "${SENTINELA}" restore --map "${WORK}/mapa.json" "${WORK}/resposta.txt")
if(NOT out MATCHES "Olá, Helena Prado! Confirmo o cadastro de Helena Prado\\.")
  message(FATAL_ERROR "restore não recuperou o nome a partir de tokens alterados:\n${out}")
endif()

run(2 "${SENTINELA}" scan --types nome "${INPUT}")
