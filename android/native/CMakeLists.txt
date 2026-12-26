# libtailremote.so: the video connection (tailrtc) for "Share this screen" in the Android app.
# android/build.sh and android/build.ps1 build it once for each processor type.
cmake_minimum_required(VERSION 3.22)
project(tailremote_android C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

get_filename_component(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(TAILRTC_DIR "${REPO_ROOT}/tailrtc")

# Same version, checksum, settings and download folder as tailrtc/scripts/build_mbedtls_min.sh.
set(MBEDTLS_NAME "mbedtls-3.6.4")
set(MBEDTLS_ARCHIVE "${TAILRTC_DIR}/.deps/cache/${MBEDTLS_NAME}.tar.bz2")
file(DOWNLOAD
    "https://github.com/Mbed-TLS/mbedtls/releases/download/${MBEDTLS_NAME}/${MBEDTLS_NAME}.tar.bz2"
    "${MBEDTLS_ARCHIVE}"
    EXPECTED_HASH SHA256=ec35b18a6c593cf98c3e30db8b98ff93e8940a8c4e690e66b41dfc011d678110)
set(MBEDTLS_SOURCE "${CMAKE_BINARY_DIR}/src/${MBEDTLS_NAME}")
if(NOT EXISTS "${MBEDTLS_SOURCE}/library/ssl_tls.c")
    file(ARCHIVE_EXTRACT INPUT "${MBEDTLS_ARCHIVE}" DESTINATION "${CMAKE_BINARY_DIR}/src"
        PATTERNS "${MBEDTLS_NAME}/library/*" "${MBEDTLS_NAME}/include/*")
endif()

# The settings turn off most of Mbed TLS. The files left out here would compile to nothing.
file(GLOB MBEDTLS_FILES "${MBEDTLS_SOURCE}/library/*.c")
list(FILTER MBEDTLS_FILES EXCLUDE REGEX
    "/(psa_|ssl_tls13_|ssl_(cache|client|cookie|tls12_client)|x509write|x509_c(reate|rl|sr)|pkcs|lm|aria|camellia|chacha|poly1305|des|dhm|ripemd|rsa|sha3|sha512|md5|nist_kw|net_|debug|memory_|pem|pkwrite|padlock|hmac_drbg|ctr_drbg|entropy|version|threading|mps_|ecjpake|cmac|ccm|hkdf)[^/]*$")
add_library(mbedtls_min STATIC ${MBEDTLS_FILES})
target_include_directories(mbedtls_min
    PUBLIC "${MBEDTLS_SOURCE}/include"
    PRIVATE "${MBEDTLS_SOURCE}/library")
target_compile_definitions(mbedtls_min PUBLIC
    MBEDTLS_CONFIG_FILE="${TAILRTC_DIR}/third_party/mbedtls_tailrtc_config.h"
    TAILRTC_DTLS_SERVER_ONLY=1)
target_compile_options(mbedtls_min PRIVATE
    -Oz -ffunction-sections -fdata-sections -fvisibility=hidden -fno-unwind-tables -fno-asynchronous-unwind-tables)

# tailrtc looks for installed Mbed TLS libraries. Point it to the one above instead.
set(MBEDTLS_INCLUDE_DIR "${MBEDTLS_SOURCE}/include" CACHE INTERNAL "")
foreach(lib MBEDTLS_LIB MBEDTLS_SRV_LIB MBEDX509_LIB MBEDCRYPTO_LIB)
    set(${lib} mbedtls_min CACHE INTERNAL "")
endforeach()
set(TAILRTC_BUILD_TESTS OFF CACHE INTERNAL "")
set(TAILRTC_DTLS_SERVER_ONLY ON CACHE INTERNAL "")
add_subdirectory("${TAILRTC_DIR}" tailrtc)

add_library(tailremote SHARED tailremote_jni.c)
target_compile_options(tailremote PRIVATE -Wall -Wextra -Werror -Oz -fvisibility=hidden)
target_link_libraries(tailremote PRIVATE tailrtc log)
# Phones with 16 KB memory pages load only libraries that are aligned for them.
target_link_options(tailremote PRIVATE -s -Wl,--gc-sections -Wl,-z,max-page-size=16384)
