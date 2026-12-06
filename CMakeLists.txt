cmake_minimum_required(VERSION 3.20)

project(sentinela
  VERSION 0.1.0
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
  src/vault.cpp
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

add_executable(sentinela
  apps/sentinela/main.cpp
  apps/sentinela/cli_options.cpp
  apps/sentinela/commands.cpp
  apps/sentinela/file_io.cpp
  apps/sentinela/scan_report.cpp)
target_link_libraries(sentinela PRIVATE sentinela::core sentinela_warnings)

add_executable(sentinela-train
  tools/train/main.cpp
  tools/train/synthetic_corpus.cpp)
target_include_directories(sentinela-train PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_compile_definitions(sentinela-train PRIVATE SENTINELA_DATA_DIR="${PROJECT_SOURCE_DIR}/tools/train/data")
target_link_libraries(sentinela-train PRIVATE sentinela::core sentinela_warnings)

install(TARGETS sentinela sentinela-train RUNTIME DESTINATION bin)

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
    tests/test_ner.cpp)
  target_include_directories(sentinela_tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
  target_link_libraries(sentinela_tests PRIVATE sentinela::core sentinela_warnings)
  add_test(NAME unit COMMAND sentinela_tests)
  add_test(NAME cli_roundtrip
    COMMAND ${CMAKE_COMMAND}
      -DSENTINELA=$<TARGET_FILE:sentinela>
      -DINPUT=${PROJECT_SOURCE_DIR}/examples/conversa_whatsapp.txt
      -DWORK=${CMAKE_CURRENT_BINARY_DIR}/cli_roundtrip
      -P ${PROJECT_SOURCE_DIR}/tests/cli_roundtrip.cmake)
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
