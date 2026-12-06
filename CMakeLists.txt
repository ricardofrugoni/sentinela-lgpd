cmake_minimum_required(VERSION 3.20)

project(sentinela
  VERSION 0.2.0
  DESCRIPTION "Detecção e anonimização de dados pessoais (LGPD) antes do envio a LLMs"
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de build" FORCE)
endif()

option(SENTINELA_BUILD_TESTS "Compila os testes" ON)
option(SENTINELA_SANITIZE "Compila com AddressSanitizer e UBSan" OFF)
option(SENTINELA_TRAIN_MODEL "Treina o modelo de nomes e endereços durante a compilação" ON)
set(SENTINELA_CRYPTO AUTO CACHE STRING "Criptografia do mapa com OpenSSL 3: AUTO (se encontrado), ON ou OFF")
set_property(CACHE SENTINELA_CRYPTO PROPERTY STRINGS AUTO ON OFF)
option(SENTINELA_PROXY "Compila o sentinela-proxy (exige OpenSSL 3 com TLS)" ON)

add_library(sentinela_warnings INTERFACE)
if(MSVC)
  target_compile_options(sentinela_warnings INTERFACE /W4 /permissive-)
else()
  target_compile_options(sentinela_warnings INTERFACE
    -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wnon-virtual-dtor -Wold-style-cast)
endif()

if(SENTINELA_SANITIZE AND NOT MSVC)
  target_compile_options(sentinela_warnings INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(sentinela_warnings INTERFACE -fsanitize=address,undefined)
endif()

add_library(sentinela_core
  src/types.cpp
  src/validators.cpp
  src/detectors/shape_detector.cpp
  src/detectors/email_detector.cpp
  src/detectors/phone_detector.cpp
  src/detectors/credit_card_detector.cpp
  src/detectors/detector_factory.cpp
  src/scanner.cpp
  src/token_syntax.cpp
  src/map_format.cpp
  src/vault.cpp
  src/stream_restorer.cpp
  src/masking.cpp
  src/redactor.cpp
  src/json.cpp
  src/ner/tokenizer.cpp
  src/ner/features.cpp
  src/ner/model_data.cpp
  src/ner/decoder.cpp
  src/ner/model.cpp
  src/ner/trainer.cpp
  src/ner/evaluation.cpp
  src/ner/ner_detector.cpp)
add_library(sentinela::core ALIAS sentinela_core)

target_include_directories(sentinela_core
  PUBLIC  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_compile_definitions(sentinela_core PUBLIC SENTINELA_VERSION="${PROJECT_VERSION}")
target_link_libraries(sentinela_core PRIVATE sentinela_warnings)

# Única exceção à regra de "sem dependências": o OpenSSL fica isolado neste alvo, atrás de MapCipher.
if(SENTINELA_CRYPTO STREQUAL "ON")
  find_package(OpenSSL 3.0 REQUIRED COMPONENTS Crypto)
elseif(SENTINELA_CRYPTO STREQUAL "AUTO")
  find_package(OpenSSL 3.0 COMPONENTS Crypto)
endif()
if(OpenSSL_FOUND AND NOT SENTINELA_CRYPTO STREQUAL "OFF")
  set(SENTINELA_HAS_CRYPTO ON)
  add_library(sentinela_crypto src/crypto/openssl_primitives.cpp src/crypto/openssl_map_cipher.cpp)
  target_link_libraries(sentinela_crypto PRIVATE OpenSSL::Crypto)
  message(STATUS "Sentinela: mapa criptografado com OpenSSL ${OPENSSL_VERSION}")
else()
  set(SENTINELA_HAS_CRYPTO OFF)
  add_library(sentinela_crypto src/crypto/no_map_cipher.cpp)
  message(STATUS "Sentinela: sem criptografia do mapa (OpenSSL 3 não encontrado ou SENTINELA_CRYPTO=OFF)")
endif()
add_library(sentinela::crypto ALIAS sentinela_crypto)
target_include_directories(sentinela_crypto PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(sentinela_crypto PUBLIC sentinela::core PRIVATE sentinela_warnings)

add_executable(sentinela
  apps/sentinela/main.cpp
  apps/sentinela/map_store.cpp
  apps/sentinela/password.cpp
  apps/sentinela/cli_options.cpp
  apps/sentinela/commands.cpp
  apps/sentinela/file_io.cpp
  apps/sentinela/scan_report.cpp)
target_link_libraries(sentinela PRIVATE sentinela::core sentinela::crypto sentinela_warnings)

add_executable(sentinela-train
  tools/train/main.cpp
  tools/train/synthetic_corpus.cpp)
target_include_directories(sentinela-train PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_compile_definitions(sentinela-train PRIVATE SENTINELA_DATA_DIR="${PROJECT_SOURCE_DIR}/tools/train/data")
target_link_libraries(sentinela-train PRIVATE sentinela::core sentinela_warnings)

install(TARGETS sentinela sentinela-train RUNTIME DESTINATION bin)

# Proxy HTTP: cpp-httplib vendorizado e TLS do OpenSSL, só neste alvo.
if(SENTINELA_PROXY AND SENTINELA_HAS_CRYPTO AND TARGET OpenSSL::SSL)
  set(SENTINELA_HAS_PROXY ON)
  find_package(Threads REQUIRED)
  add_library(sentinela_proxy_lib STATIC
    apps/sentinela-proxy/sse.cpp
    apps/sentinela-proxy/api_dialect.cpp
    apps/sentinela-proxy/session_store.cpp
    apps/sentinela-proxy/audit_log.cpp
    apps/sentinela-proxy/upstream.cpp
    apps/sentinela-proxy/proxy_server.cpp
    apps/sentinela-proxy/proxy_options.cpp)
  target_include_directories(sentinela_proxy_lib PUBLIC ${PROJECT_SOURCE_DIR}/apps/sentinela-proxy)
  target_include_directories(sentinela_proxy_lib SYSTEM PUBLIC ${PROJECT_SOURCE_DIR}/third_party/cpp-httplib)
  target_compile_definitions(sentinela_proxy_lib PUBLIC CPPHTTPLIB_OPENSSL_SUPPORT)
  target_link_libraries(sentinela_proxy_lib
    PUBLIC sentinela::core OpenSSL::SSL OpenSSL::Crypto Threads::Threads
    PRIVATE sentinela_warnings)

  add_executable(sentinela-proxy apps/sentinela-proxy/main.cpp)
  target_link_libraries(sentinela-proxy PRIVATE sentinela_proxy_lib sentinela_warnings)
  install(TARGETS sentinela-proxy RUNTIME DESTINATION bin)
  message(STATUS "Sentinela: sentinela-proxy habilitado")
else()
  set(SENTINELA_HAS_PROXY OFF)
  message(STATUS "Sentinela: sentinela-proxy desabilitado (exige SENTINELA_PROXY=ON e OpenSSL 3 com TLS)")
endif()

if(SENTINELA_TRAIN_MODEL)
  set(SENTINELA_MODEL ${CMAKE_BINARY_DIR}/models/sentinela-ner.bin)
  add_custom_command(
    OUTPUT ${SENTINELA_MODEL}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/models
    COMMAND sentinela-train --out ${SENTINELA_MODEL}
    DEPENDS sentinela-train ${PROJECT_SOURCE_DIR}/tools/train/data/prenomes-ibge.txt
    COMMENT "Treinando o modelo de nomes e endereços"
    VERBATIM)
  add_custom_target(sentinela_model ALL DEPENDS ${SENTINELA_MODEL})
endif()

if(SENTINELA_BUILD_TESTS)
  enable_testing()
  add_executable(sentinela_tests
    tests/test_main.cpp
    tests/test_validators.cpp
    tests/test_detectors.cpp
    tests/test_token_syntax.cpp
    tests/test_vault.cpp
    tests/test_masking.cpp
    tests/test_redactor.cpp
    tests/test_json.cpp
    tests/test_stream_restorer.cpp
    tests/test_ner.cpp)
  target_include_directories(sentinela_tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
  target_link_libraries(sentinela_tests PRIVATE sentinela::core sentinela_warnings)
  if(SENTINELA_HAS_CRYPTO)
    target_sources(sentinela_tests PRIVATE tests/test_crypto.cpp)
    target_link_libraries(sentinela_tests PRIVATE sentinela::crypto OpenSSL::Crypto)
  endif()
  add_test(NAME unit COMMAND sentinela_tests)
  if(SENTINELA_HAS_PROXY)
    add_executable(sentinela_proxy_tests tests/test_main.cpp tests/test_proxy.cpp)
    target_link_libraries(sentinela_proxy_tests PRIVATE sentinela_proxy_lib sentinela_warnings)
    add_test(NAME proxy COMMAND sentinela_proxy_tests)
    if(SENTINELA_TRAIN_MODEL)
      set_tests_properties(proxy PROPERTIES ENVIRONMENT "SENTINELA_TEST_MODEL=${SENTINELA_MODEL}")
    endif()
  endif()
  add_test(NAME cli_roundtrip
    COMMAND ${CMAKE_COMMAND}
      -DSENTINELA=$<TARGET_FILE:sentinela>
      -DINPUT=${PROJECT_SOURCE_DIR}/examples/conversa_whatsapp.txt
      -DWORK=${CMAKE_CURRENT_BINARY_DIR}/cli_roundtrip
      -P ${PROJECT_SOURCE_DIR}/tests/cli_roundtrip.cmake)
  add_test(NAME cli_map_crypto
    COMMAND ${CMAKE_COMMAND}
      -DSENTINELA=$<TARGET_FILE:sentinela>
      -DHAS_CRYPTO=${SENTINELA_HAS_CRYPTO}
      -DINPUT=${PROJECT_SOURCE_DIR}/examples/conversa_whatsapp.txt
      -DWORK=${CMAKE_CURRENT_BINARY_DIR}/cli_map_crypto
      -P ${PROJECT_SOURCE_DIR}/tests/cli_map_crypto.cmake)
  if(SENTINELA_TRAIN_MODEL)
    add_test(NAME cli_ner
      COMMAND ${CMAKE_COMMAND}
        -DSENTINELA=$<TARGET_FILE:sentinela>
        -DMODEL=${SENTINELA_MODEL}
        -DINPUT=${PROJECT_SOURCE_DIR}/examples/conversa_whatsapp.txt
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/cli_ner
        -P ${PROJECT_SOURCE_DIR}/tests/cli_ner.cmake)
  endif()
endif()
