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

# O original precisa reprovar no --check.
run(1 "${SENTINELA}" scan --check "${INPUT}")
