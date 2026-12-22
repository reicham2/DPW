cmake_minimum_required(VERSION 3.20)
project(activities_backend CXX C)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(ENABLE_DEBUG_AUTH "Enable debug authentication and impersonation flows" OFF)

if (ENABLE_DEBUG_AUTH AND CMAKE_BUILD_TYPE STREQUAL "Release")
    message(FATAL_ERROR "ENABLE_DEBUG_AUTH is not allowed with Release builds")
endif()

find_package(OpenSSL REQUIRED)
find_package(ZLIB REQUIRED)
find_package(CURL REQUIRED)
find_package(Threads REQUIRED)

# Local cached deps
set(UWEBSOCKETS_DIR ${CMAKE_SOURCE_DIR}/deps/uWebSockets)
set(USOCKETS_DIR    ${CMAKE_SOURCE_DIR}/deps/uSockets)

# Find libpq
find_library(PQ_LIB pq REQUIRED)
find_path(PQ_INCLUDE libpq-fe.h PATH_SUFFIXES postgresql)

# Find libuv
find_library(UV_LIB uv REQUIRED)
find_path(UV_INCLUDE uv.h)

# uSockets sources (third-party) — compiled separately to suppress warnings
set(USOCKETS_SOURCES
    ${USOCKETS_DIR}/src/eventing/libuv.c
    ${USOCKETS_DIR}/src/crypto/openssl.c
    ${USOCKETS_DIR}/src/crypto/sni_tree.cpp
    ${USOCKETS_DIR}/src/bsd.c
    ${USOCKETS_DIR}/src/context.c
    ${USOCKETS_DIR}/src/loop.c
    ${USOCKETS_DIR}/src/socket.c
    ${USOCKETS_DIR}/src/udp.c
    ${USOCKETS_DIR}/src/quic.c
)
set_source_files_properties(${USOCKETS_SOURCES} PROPERTIES COMPILE_OPTIONS "-w")

# ── Modular source groups ────────────────────────────────────────────────────

set(CORE_SOURCES
    src/core/http.cpp
    src/core/request_helpers.cpp
)

set(INFRA_SOURCES
    src/infra/cron_scheduler.cpp
    src/infra/auth.cpp
    src/infra/audit.cpp
    src/infra/audit_actions.cpp
    src/infra/cache.cpp
    src/infra/app_config.cpp
    src/infra/ws_manager.cpp
    src/infra/graph.cpp
    src/infra/wp_client.cpp
    src/infra/web_push.cpp
    src/infra/notification_delivery.cpp
    src/infra/activity_reminders.cpp
    src/infra/midata_client.cpp
    src/infra/weather_client.cpp
    src/infra/activity_import_sync.cpp
    src/infra/camp_website_sync.cpp
)

set(DB_SOURCES
    src/db/db_connection.cpp
    src/db/db_activities.cpp
    src/db/db_program_images.cpp
    src/db/db_users.cpp
    src/db/db_notifications.cpp
    src/db/db_forms.cpp
    src/db/db_mail.cpp
    src/db/db_admin.cpp
    src/db/db_audit.cpp
    src/db/db_activity_import.cpp
    src/db/db_camps.cpp
)

set(UTILS_SOURCES
    src/utils/permissions.cpp
    src/utils/strings.cpp
    src/utils/templates.cpp
    src/utils/activity_helpers.cpp
    src/utils/program_images.cpp
    src/utils/activity_import.cpp
    src/utils/camp_validation.cpp
    src/utils/camp_website.cpp
    src/utils/features.cpp
)

set(HANDLER_SOURCES
    src/handlers/activities.cpp
    src/handlers/forms.cpp
    src/handlers/mail.cpp
    src/handlers/users.cpp
    src/handlers/notifications.cpp
    src/handlers/admin.cpp
    src/handlers/share_ideenkiste.cpp
    src/handlers/program_images.cpp
    src/handlers/setup_maintenance.cpp
    src/handlers/proofreading.cpp
    src/handlers/activity_import.cpp
    src/handlers/camps.cpp
)

add_executable(server
    src/main.cpp
    ${CORE_SOURCES}
    ${INFRA_SOURCES}
    ${DB_SOURCES}
    ${UTILS_SOURCES}
    ${HANDLER_SOURCES}
    ${USOCKETS_SOURCES}
)

target_include_directories(server PRIVATE
    src/
    deps/
    ${UWEBSOCKETS_DIR}/src
    ${USOCKETS_DIR}/src
    ${PQ_INCLUDE}
    ${UV_INCLUDE}
)

target_compile_definitions(server PRIVATE
    LIBUS_USE_LIBUV=1
    LIBUS_USE_OPENSSL=1
    UWS_HTTPRESPONSE_NO_WRITEMARK=0
)

if (ENABLE_DEBUG_AUTH)
    target_compile_definitions(server PRIVATE DPW_ENABLE_DEBUG_AUTH=1)
else()
    target_compile_definitions(server PRIVATE DPW_ENABLE_DEBUG_AUTH=0)
endif()

target_link_libraries(server PRIVATE
    ${PQ_LIB}
    ${UV_LIB}
    OpenSSL::SSL
    OpenSSL::Crypto
    ZLIB::ZLIB
    CURL::libcurl
    Threads::Threads
)

target_compile_options(server PRIVATE -O2 -Wall -Wextra -Wno-nonnull)

# Precompile heavy headers (json.hpp ~25k lines, uWS App.h)
target_precompile_headers(server PRIVATE
    "$<$<COMPILE_LANGUAGE:CXX>:${CMAKE_SOURCE_DIR}/deps/json.hpp>"
    "$<$<COMPILE_LANGUAGE:CXX>:${UWEBSOCKETS_DIR}/src/App.h>"
    "$<$<COMPILE_LANGUAGE:CXX>:<string$<ANGLE-R>>"
    "$<$<COMPILE_LANGUAGE:CXX>:<vector$<ANGLE-R>>"
    "$<$<COMPILE_LANGUAGE:CXX>:<optional$<ANGLE-R>>"
)

# ── Unit Tests ───────────────────────────────────────────────────────────────
option(BUILD_TESTS "Build unit tests" OFF)

if (BUILD_TESTS)
    enable_testing()

    add_executable(run_tests
        tests/test_harness.cpp
        tests/test_main.cpp
        tests/test_auth.cpp
        tests/test_audit.cpp
        tests/test_utils.cpp
        tests/test_models.cpp
        tests/test_program_images.cpp
        tests/test_integrations.cpp
        tests/test_stubs.cpp
        tests/test_cron_scheduler.cpp
        tests/test_activity_import.cpp
        tests/test_notification_delivery.cpp
        tests/test_camps.cpp
        src/infra/cron_scheduler.cpp
        src/utils/strings.cpp
        src/utils/permissions.cpp
        src/utils/templates.cpp
        src/utils/activity_helpers.cpp
        src/utils/program_images.cpp
        src/utils/activity_import.cpp
        src/utils/camp_validation.cpp
        src/utils/camp_website.cpp
        src/utils/features.cpp
        src/infra/auth.cpp
        src/infra/audit_actions.cpp
        src/infra/notification_delivery.cpp
        src/infra/midata_client.cpp
        src/infra/weather_client.cpp
    )

    target_include_directories(run_tests PRIVATE
        src/
        deps/
        ${UWEBSOCKETS_DIR}/src
        ${USOCKETS_DIR}/src
        ${PQ_INCLUDE}
        ${UV_INCLUDE}
    )

    # Same uWebSockets configuration as the server, so shared headers parse identically.
    target_compile_definitions(run_tests PRIVATE
        LIBUS_USE_LIBUV=1
        LIBUS_USE_OPENSSL=1
        UWS_HTTPRESPONSE_NO_WRITEMARK=0
    )

    target_link_libraries(run_tests PRIVATE
        OpenSSL::SSL OpenSSL::Crypto CURL::libcurl Threads::Threads
    )

    target_compile_options(run_tests PRIVATE -O2 -Wall -Wextra)

    add_test(NAME unit_tests COMMAND run_tests)
endif()
