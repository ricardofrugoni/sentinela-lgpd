# Teste ponta a ponta do mapa cifrado.
# Uso: cmake -DSENTINELA=<exe> -DHAS_CRYPTO=<ON|OFF> -DINPUT=<file> -DWORK=<dir> -P cli_map_crypto.cmake

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
unset(ENV{SENTINELA_MAP_PASSWORD})

function(run expected_rc)
  execute_process(COMMAND ${ARGN} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT rc EQUAL expected_rc)
    message(FATAL_ERROR "esperado código ${expected_rc}, obtido ${rc}: ${ARGN}\n${out}${err}")
  endif()
  set(out "${out}" PARENT_SCOPE)
  set(err "${err}" PARENT_SCOPE)
endfunction()

# Lido em hexadecimal: em modo texto, o CMake não respeita o limite em arquivos binários.
function(expect_sealed path message)
  file(READ "${path}" head LIMIT 8 HEX)
  string(HEX "SNTLMAP1" magic)
  if(NOT head STREQUAL magic)
    message(FATAL_ERROR "${message}")
  endif()
endfunction()

file(WRITE "${WORK}/senha.txt" "correta\n")
file(WRITE "${WORK}/errada.txt" "errada\n")
set(map "${WORK}/mapa.snt")

if(NOT HAS_CRYPTO)
  # Sem OpenSSL: pedir cifra é erro claro, nunca gravação silenciosa em texto claro.
  run(2 "${SENTINELA}" redact --map "${map}" --password-file "${WORK}/senha.txt" "${INPUT}")
  if(NOT err MATCHES "não tem criptografia")
    message(FATAL_ERROR "mensagem de erro sem criptografia inesperada:\n${err}")
  endif()
  return()
endif()

# Com senha, redact grava cifrado e restore devolve os originais.
run(0 "${SENTINELA}" redact --map "${map}" --password-file "${WORK}/senha.txt" "${INPUT}")
file(WRITE "${WORK}/anon.txt" "${out}")
run(0 "${SENTINELA}" restore --map "${map}" --password-file "${WORK}/senha.txt" "${WORK}/anon.txt")
if(NOT out MATCHES "maria\\.souza@exemplo\\.com\\.br")
  message(FATAL_ERROR "restore com mapa cifrado não recuperou os originais:\n${out}")
endif()

# O arquivo cifrado não contém nenhum valor original.
file(READ "${map}" sealed HEX)
foreach(value "maria.souza@exemplo.com.br" "529.982.247-25" "99876-5432" "CPF_1")
  string(HEX "${value}" needle)
  string(FIND "${sealed}" "${needle}" position)
  if(NOT position EQUAL -1)
    message(FATAL_ERROR "o mapa cifrado contém ${value}")
  endif()
endforeach()

# Senha errada: código 2 e nenhuma saída.
run(2 "${SENTINELA}" restore --map "${map}" --password-file "${WORK}/errada.txt" "${WORK}/anon.txt")
if(NOT out STREQUAL "" OR NOT err MATCHES "senha incorreta ou mapa corrompido")
  message(FATAL_ERROR "senha errada deveria falhar sem saída:\n${out}${err}")
endif()

# A senha também vem da variável de ambiente; o mapa cifrado continua cifrado em vários turnos.
set(ENV{SENTINELA_MAP_PASSWORD} "correta")
run(0 "${SENTINELA}" redact --map "${map}" "${INPUT}")
expect_sealed("${map}" "o segundo turno regravou o mapa sem cifra")
unset(ENV{SENTINELA_MAP_PASSWORD})

# Mapa JSON antigo: continua funcionando, com aviso; map encrypt/decrypt convertem os formatos.
set(plain "${WORK}/antigo.json")
run(0 "${SENTINELA}" redact --map "${plain}" "${INPUT}")
run(0 "${SENTINELA}" restore --map "${plain}" "${WORK}/anon.txt")
if(NOT err MATCHES "texto claro")
  message(FATAL_ERROR "mapa em texto claro deveria gerar aviso:\n${err}")
endif()
run(0 "${SENTINELA}" map encrypt "${plain}" --password-file "${WORK}/senha.txt")
expect_sealed("${plain}" "map encrypt não cifrou o mapa")
run(2 "${SENTINELA}" map encrypt "${plain}" --password-file "${WORK}/senha.txt")
run(0 "${SENTINELA}" map decrypt "${plain}" --password-file "${WORK}/senha.txt")
file(READ "${plain}" json)
if(NOT json MATCHES "\\[CPF_1\\]")
  message(FATAL_ERROR "map decrypt não devolveu o JSON:\n${json}")
endif()

# Sem senha e sem terminal, um mapa cifrado dá erro claro em vez de travar.
run(2 "${SENTINELA}" restore --map "${map}" "${WORK}/anon.txt")
