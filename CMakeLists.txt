cmake_minimum_required(VERSION 3.20)

project(Slitherer
    VERSION 1.0.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(httplib CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(OpenSSL REQUIRED)

add_executable(Slitherer
    src/command_line_parser.cpp
    src/crawler_application.cpp
    src/analysis_application.cpp
    src/main.cpp
    src/exporter.cpp
    src/console_report_writer.cpp
    src/github_client.cpp
    src/repository_parser.cpp
    src/repository_source.cpp
    src/repository_store.cpp
    src/repository_analyzer.cpp
)

target_link_libraries(Slitherer PRIVATE
    httplib::httplib
    nlohmann_json::nlohmann_json
    OpenSSL::SSL
    OpenSSL::Crypto
)

target_compile_definitions(Slitherer PRIVATE CPPHTTPLIB_OPENSSL_SUPPORT)

enable_testing()

add_executable(SlithererTests
    tests/test_suite.cpp
    src/command_line_parser.cpp
    src/crawler_application.cpp
    src/analysis_application.cpp
    src/console_report_writer.cpp
    src/github_client.cpp
    src/repository_parser.cpp
    src/repository_source.cpp
    src/repository_store.cpp
    src/repository_analyzer.cpp
)

target_include_directories(SlithererTests PRIVATE src)
target_link_libraries(SlithererTests PRIVATE
    httplib::httplib
    nlohmann_json::nlohmann_json
    OpenSSL::SSL
    OpenSSL::Crypto
)
target_compile_definitions(SlithererTests PRIVATE CPPHTTPLIB_OPENSSL_SUPPORT)

if(MSVC)
    target_compile_options(Slitherer PRIVATE /EHsc)
    target_compile_options(SlithererTests PRIVATE /EHsc)
endif()

add_test(NAME SlithererTests COMMAND SlithererTests)
